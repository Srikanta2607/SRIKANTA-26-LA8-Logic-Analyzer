"""Generate three finite, synthetic LA-8 sigrok v2 sessions with a 24 MHz timebase."""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

RATE = 24_000_000
OUTPUT = Path(__file__).resolve().parent


def uart():
    # D2 = TX, UART idle/stop high. Round absolute bit edges to avoid rate drift.
    levels = [1] * 3
    for value in b"LA-8":
        levels.extend([0] + [(value >> bit) & 1 for bit in range(8)] + [1])
    levels.extend([1] * 3)
    samples = bytearray()
    for index, level in enumerate(levels):
        end = round((index + 1) * RATE / 115_200)
        samples.extend([level] * (end - len(samples)))
    return samples


def spi():
    # D2 = CLK, D3 = MOSI, D4 = MISO, D5 = active-low CS. Mode 0, MSB first.
    samples = bytearray([8] * 72)
    samples.extend([0] * 12)
    for command, response in zip((0x9F, 0, 0, 0), (0, 0xEF, 0x40, 0x15), strict=True):
        for bit in range(7, -1, -1):
            data = ((command >> bit) & 1) << 1 | ((response >> bit) & 1) << 2
            samples.extend([data] * 12)
            samples.extend([data | 1] * 12)
    samples.extend([samples[-1] & ~1] * 12)
    samples.extend([8] * 72)
    return samples


def i2c():
    # D2 = SCL, D3 = SDA. Levels model the two wired-AND lines seen by an analyzer.
    samples = bytearray()

    def hold(scl, sda, ticks=60):
        samples.extend([scl | sda << 1] * ticks)

    def bit(value):
        hold(0, value)
        hold(1, value, 120)
        hold(0, value)

    def octet(value, ack):
        for n in range(7, -1, -1):
            bit((value >> n) & 1)
        bit(0 if ack else 1)

    hold(1, 1, 480)
    hold(1, 0, 120)  # START
    hold(0, 0)
    octet(0xA0, True)  # address 0x50, write
    octet(0x10, True)  # register
    hold(0, 1)
    hold(1, 1, 120)
    hold(1, 0, 120)  # repeated START
    hold(0, 0)
    octet(0xA1, True)  # address 0x50, read
    octet(0xA5, False)  # one byte, master NACK
    hold(0, 0)
    hold(1, 0, 120)
    hold(1, 1, 480)  # STOP and bus free
    return samples


def session(path, samples):
    metadata = ("[global]\nsigrok version=0.6.0\n\n[device 1]\n"
                "capturefile=logic-1\ntotal probes=8\nsamplerate=24 MHz\ntotal analog=0\n"
                + "".join(f"probe{i+1}=D{i+2}\n" for i in range(8)) + "unitsize=1\n")
    with ZipFile(path, "w") as archive:
        for name, data in (("version", b"2"), ("metadata", metadata.encode()), ("logic-1-1", samples)):
            archive.writestr(ZipInfo(name, (2026, 12, 10, 0, 0, 0)), data, compress_type=ZIP_DEFLATED)


if __name__ == "__main__":
    for name, make in (("UART", uart), ("SPI", spi), ("I2C", i2c)):
        path = OUTPUT / f"LA-8_Synthetic_{name}_24MHz.sr"
        data = make()
        session(path, data)
        print(f"{path.name}  {len(data):,} samples  {len(data)*1e6/RATE:.3f} us")

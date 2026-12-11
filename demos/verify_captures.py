"""Replay local synthetic sessions with sigrok-cli and check decoder output."""
import hashlib
import os
from pathlib import Path
import subprocess

demo = Path(__file__).resolve().parent
cli = os.environ.get("SIGROK_CLI", "sigrok-cli")


def run(path, *args):
    return subprocess.check_output([cli, "-i", path, *args])


def decode(proto, decoder, rows, expected):
    path = demo / f"LA-8_Synthetic_{proto}_24MHz.sr"
    info = run(path, "--show").decode()
    assert "Samplerate: 24000000" in info and "Channels: 8" in info, info
    decoded = run(path, "-P", decoder, "-A", rows).decode().splitlines()
    annotations = [line.partition(": ")[2] for line in decoded]
    assert annotations == expected, (proto, annotations, expected)
    count = next(line for line in info.splitlines() if line.startswith("Logic sample count:"))
    print(f"{proto} | {count} | {rows} | {' / '.join(annotations)}")


original = demo / "LA-8_Synthetic_24MHz.sr"
info = run(original, "--show").decode()
print("Synthetic original (sigrok replay)")
print(info.strip())
assert all(f"- D{i}: logic" in info for i in range(2,10))
assert "Samplerate: 24000000" in info and "Logic sample count: 65536" in info
# A binary sigrok output without -o is sent to stdout.
data = run(original, "-O", "binary")
assert data == bytes((i ^ (i >> 8) ^ (i >> 13)) & 255 for i in range(65536))
print("PASS all 65,536 bytes match the Phase 6 fixture")
print("Original archive SHA-256", hashlib.sha256(original.read_bytes()).hexdigest())
for bit in range(8):
    transitions = sum(((a ^ b) >> bit) & 1 for a, b in zip(data, data[1:]))
    print(f"D{bit+2} | {transitions:,} transitions")
print("\nSynthetic protocol decodes")
decode("UART", "uart:tx=D2:format=ascii", "uart=tx-data", list("LA-8"))
decode("SPI", "spi:clk=D2:mosi=D3:miso=D4:cs=D5", "spi=mosi-transfer", ["9F 00 00 00"])
decode("SPI", "spi:clk=D2:mosi=D3:miso=D4:cs=D5", "spi=miso-transfer", ["00 EF 40 15"])
decode("I2C", "i2c:scl=D2:sda=D3", "i2c=addr-data", [
    "Start", "Write", "Address write: 50", "ACK", "Data write: 10", "ACK",
    "Start repeat", "Read", "Address read: 50", "ACK", "Data read: A5", "NACK", "Stop"])
print("PASS decoded UART, SPI and I2C match the designed messages")

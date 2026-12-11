"""Run the firmware protocol on the host with bounded transport credit and synthetic SRAM."""
import ctypes as c
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DEPTH = 65536


class Analyzer:
    def __init__(self, directory):
        so = Path(directory) / "fixture.so"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-fPIC", "-shared",
                        str(ROOT / "protocol.c"), str(ROOT / "tests/fixture.c"), "-o", str(so)], check=True)
        self.lib = c.CDLL(str(so))
        self.lib.fixture_read.restype = c.c_size_t
        for name in ("la8_rx_ready", "la8_poll_needed", "fixture_armed"):
            getattr(self.lib, name).restype = c.c_bool
        self.buffer = c.create_string_buffer(2 * DEPTH + 128)
        self.lib.la8_reset()

    def read(self):
        n = self.lib.fixture_read(self.buffer)
        return self.buffer[:n] if n else b""

    def input(self, data):
        for ch in data:
            self.lib.la8_input(ch)

    def command(self, cmd):
        self.input(cmd.encode() + b"\n")
        self.lib.la8_service()
        return self.read()

    def drain(self):
        result = bytearray()
        for _ in range(2 * DEPTH + 100):
            self.lib.la8_service()
            result.extend(self.read())
            if not self.lib.la8_poll_needed():
                return bytes(result)
        raise AssertionError("transport failed to finish")


def pattern(i):
    return (i ^ (i >> 8) ^ (i >> 13)) & 255


def run():
    with tempfile.TemporaryDirectory() as tmp:
        d = Analyzer(tmp)
        assert d.command("i") == b"SRPICO,A001D08,02"
        assert d.command("v") == b"LA8R1"
        for i in range(8):
            assert d.command(f"nD{i}") == f"GP{i+2}".encode()
        for bad in ("D18", "nD8", "D29", "R0", "R30000000", "R24000001", "L0",
                    "L65537", "L42949672961", "p1", "t402", "t210", "C", "L1x"):
            assert d.command(bad) == b"!", bad
        assert d.command("x"*30+"F") == b"!" and not d.lib.fixture_armed()
        for mode in range(4):
            assert d.command(f"t{mode}09") == b"*"
            assert d.command("t002") == b"!"
            assert d.command("F") == b"" and d.lib.fixture_armed()
            assert d.lib.fixture_mode() == mode and d.lib.fixture_pin() == 9
            for _ in range(8):
                d.lib.la8_service()
            assert not d.read()
            d.input(b"+")
            assert d.drain() == b"$0+" and not d.lib.fixture_armed()
        for count, mask in ((1,1),(3,15),(7,0x40),(129,0x80),(32769,0xff),(DEPTH,0xff)):
            d.lib.la8_reset()
            for i in range(8):
                assert d.command(f"D{int(bool(mask & 1<<i))}{i}") == b"*"
            assert d.command(f"L{count}") == b"*" and d.command("R24000000") == b"*"
            assert d.command("F") == b""
            d.lib.fixture_credit(0)
            d.lib.fixture_release(False)
            d.lib.la8_service()
            assert not d.read() and not d.lib.fixture_armed()
            d.lib.fixture_credit(17)
            stream = d.drain()
            expected = bytearray()
            for i in range(count):
                value = pattern(i) & mask
                if mask & 127:
                    expected.append(128 | (value & 127))
                if mask & 128:
                    expected.append(128 | (value >> 7))
            assert stream == expected + f"${len(expected)}+".encode()
        d.lib.la8_reset()
        assert not d.command("F")
        d.lib.fixture_release(True)
        assert d.drain() == b"!"
        d.input(b"*")
        assert not d.command("F")
        d.lib.fixture_release(False)
        d.lib.la8_service()
        d.input(b"*")
        assert d.drain() == b"" and not d.lib.fixture_armed()
        assert d.command("i") == b"SRPICO,A001D08,02"
        print("PASS identity, eight pin names, bounds, malformed input, four trigger modes, stop and re-arm.")
        print("PASS 1–65,536 samples, sparse masks and D4/7-bit encodings, zero/partial TX credit, overrun and reset.")


if __name__ == "__main__":
    run()

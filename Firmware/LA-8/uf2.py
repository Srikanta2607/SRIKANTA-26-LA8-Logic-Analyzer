"""Package a contiguous RP2040 XIP flash binary into standard 256-byte UF2 blocks."""
import struct
import sys
from pathlib import Path


def package(data):
    if not 256 <= len(data) <= 2 * 1024 * 1024:
        raise ValueError("binary outside LA-8 flash bounds")
    blocks = (len(data) + 255) // 256
    for i in range(blocks):
        payload = data[i*256:(i+1)*256].ljust(256, b'\0')
        yield struct.pack('<8I', 0x0A324655, 0x9E5D5157, 0x2000, 0x10000000 + 256*i,
                          256, i, blocks, 0xE48BFF56) + payload + bytes(220) + struct.pack('<I', 0x0AB16F30)


if __name__ == '__main__':
    Path(sys.argv[2]).write_bytes(b''.join(package(Path(sys.argv[1]).read_bytes())))

"""Independently inspect the ELF, boot ROM checksum, vectors and every UF2 block."""
from pathlib import Path
from struct import unpack_from
from subprocess import check_output
import argparse
import tempfile

args = argparse.ArgumentParser(description=__doc__)
args.add_argument("elf", type=Path)
args.add_argument("uf2", type=Path)
args.add_argument("objcopy", help="target objcopy executable")
opt = args.parse_args()
attrs = check_output(["readelf", "-A", opt.elf], text=True)
assert "v6S-M" in attrs and "Thumb-1" in attrs and "ARM_ISA_use: Yes" not in attrs, attrs
with tempfile.TemporaryDirectory() as tmp:
    raw = Path(tmp)/"reference.bin"
    check_output([opt.objcopy, "-O", "binary", opt.elf, raw])
    image = raw.read_bytes()
uf2 = opt.uf2.read_bytes()
count = (len(image) + 255) // 256
assert len(uf2) == count*512 and len(image) <= 2*1024*1024
for i in range(count):
    block = uf2[i*512:(i+1)*512]
    assert unpack_from("<8I", block) == (0x0A324655, 0x9E5D5157, 0x2000, 0x10000000+256*i,
                                         256, i, count, 0xE48BFF56)
    assert block[32:288] == image[i*256:(i+1)*256].ljust(256, b'\0')
    assert unpack_from("<I", block, 508)[0] == 0x0AB16F30
crc = 0xffffffff
for byte in image[:252]:
    crc ^= byte << 24
    for _ in range(8):
        crc = ((crc << 1) ^ (0x04c11db7 if crc >> 31 else 0)) & 0xffffffff
assert crc == unpack_from("<I", image, 252)[0]
sp, pc = unpack_from("<II", image, 256)
assert 0x20000000 < sp <= 0x20042000 and sp % 8 == 0
assert pc & 1 and 0x10000100 <= (pc & ~1) < 0x10000000 + len(image)
print(f"PASS ARMv6-M Thumb-1, {len(image):,}-byte flash image, {count} UF2 blocks match ELF, "
      f"boot2 CRC 0x{crc:08x}, initial SP 0x{sp:08x}, reset vector 0x{pc:08x}.")

"""Create an empty FAT16 volume with a small Ring 3 example. Never overwrite data."""
import struct
import sys
from pathlib import Path

disk = bytearray(8192 * 512)
struct.pack_into("<3s8sHBHBHHBHHHIIBBBI11s8s", disk, 0, b"\xeb\x3c\x90", b"NOVAOS  ",
                 512, 1, 1, 2, 256, 8192, 0xf8, 32, 32, 16, 0, 0, 0x80, 0,
                 0x29, 0x4e4f5641, b"NO NAME    ", b"FAT16   ")
disk[510:512] = b"\x55\xaa"
app = Path(sys.argv[2]).read_bytes()
assert len(app) <= 512
for sector in (1, 33):
    struct.pack_into("<HHH", disk, sector * 512, 0xfff8, 0xffff, 0xffff)
struct.pack_into("<11sB14xHI", disk, 65 * 512, b"HELLO   ELF", 0x21, 2, len(app))
disk[81 * 512:81 * 512 + len(app)] = app
if sys.argv[1] == "-":
    sys.stdout.buffer.write(disk)
else:
    with open(sys.argv[1], "xb") as out:
        out.write(disk)

"""Combine the boot sector, kernel and a fresh FAT16 partition in an 8 MiB HDD."""
import struct
import subprocess
import sys
from pathlib import Path

nasm, start, output = sys.argv[1:]
lba = int(start)
kernel = Path("build/kernel-v86.bin").read_bytes()
volume = Path("build/volume-v86.bin").read_bytes()
sectors = (len(kernel) + 511) // 512
subprocess.run([nasm, "-f", "bin", f"-DKERNEL_SECTORS={sectors}",
                "bootloader/boot.asm", "-o", "build/boot-v86.bin"], check=True)
boot = Path("build/boot-v86.bin").read_bytes()
disk = bytearray(8 * 1024 * 1024)
offset = lba * 512
if len(boot) != 512 or boot[446:] != bytes(64) + b"\x55\xaa":
    raise ValueError("Boot code overlaps MBR partition table or lacks signature")
if lba <= sectors or len(volume) != 8192 * 512 or offset + len(volume) > len(disk):
    raise ValueError("Invalid v86 disk layout")
disk[:512] = boot
disk[512:512 + len(kernel)] = kernel
disk[offset:offset + len(volume)] = volume
# BIOS starts the MBR directly. Partition 1 contains data only.
struct.pack_into("<B3sB3sII", disk, 446, 0, b"\xfe\xff\xff", 0x04,
                 b"\xfe\xff\xff", lba, len(volume) // 512)
struct.pack_into("<I", disk, offset + 28, lba)
Path(output).write_bytes(disk)

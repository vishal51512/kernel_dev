# NovaAI OS

NovaAI OS is an educational 32-bit x86 kernel written in C and NASM assembly.
It boots from a BIOS hard disk into a VGA text console. The included
`os.bin` is a raw disk image for QEMU.

## Build and run

On Debian or Ubuntu with an x86 host, install the build and test tools.

```sh
sudo apt-get update
sudo apt-get install build-essential gcc-multilib binutils nasm qemu-system-x86 python3
./build.sh
make run
```

To run the existing image without compiling, use the following command.

```sh
qemu-system-i386 -drive format=raw,file=os.bin -nic none -serial stdio -no-reboot
```

Type in the QEMU window. The serial terminal mirrors output only.
Use the default BIOS firmware and attach the image as a hard disk.
The bootloader requires extended BIOS disk reads and an E820 memory map.

## Console

The startup sequence prints `ABU` when the console task, worker task and
Ring 3 demo first run. The prompt appears after both the worker and the
user demo have resumed. Use lowercase keys, Backspace and Enter.

| Command | Result |
| --- | --- |
| `help` | List commands |
| `tasks` | Show dispatch counts, worker steps and user wait calls. Repeat to see progress. |
| `mem` | Show free heap bytes |
| `about` | Show CPU mode and timer frequency |
| `clear` | Clear the VGA console |

## Verify and debug

- `make test` boots the image headlessly, types commands through the emulated PS/2 keyboard, checks serial output, compares task counters and checks for a nonblank VGA display.
- `make debug` starts QEMU paused with a GDB server. In another terminal run `gdb build/kernel.elf`, then `target remote localhost:1234`, `break kernel_main` and `continue`.
- `make clean` removes generated objects and images. Run `make` to rebuild.
- `make -B` forces a rebuild when changing compilers or build flags.

The Makefile lists the active sources explicitly. Legacy files such as
`boot1.asm`, `kernelc.c`, `enter_user_mode.asm` and the standalone fault
handlers are outside the main build.

## Implementation

1. The build converts the linked ELF to a flat binary, rounds up to 512-byte sectors, embeds the sector count in the bootloader and pads the image. One extended BIOS read limits the kernel payload to 127 sectors.
2. The bootloader selects VGA mode 3, loads the kernel at physical address `0x10000`, collects up to 64 E820 records and enters protected mode. The entry stub clears BSS.
3. The kernel initializes COM1, descriptor tables, the PIC and a 100 Hz PIT. The IDT covers CPU vectors 0–31, timer, keyboard and `int 0x80`. Fatal exceptions report the vector, error code, instruction address, CS and flags. Page faults include CR2.
4. Paging identity maps the low 4 MiB except the null page and stack guards. A boot allocator reserves usable E820 pages above 1 MiB for task stacks and a 1 MiB heap. The heap splits and coalesces blocks and checks allocation boundaries at startup.
5. The timer saves registers, acknowledges the PIC and returns through the next task's interrupt frame. Two kernel tasks and one user task share the CPU. Only the user code page and user stack page are accessible to Ring 3. System call 0 writes a character from EBX and call 1 waits for an interrupt.

## Scope

This is a single-CPU demonstration with a fixed task list, one shared page
directory and a single user program. The heap assumes one caller at a time.
The keyboard supports basic US lowercase input. Faults halt the system.
There is no persistent filesystem, networking, GUI, UEFI boot path or
general-purpose process loader. Testing targets QEMU with SeaBIOS.

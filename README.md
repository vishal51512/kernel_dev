# NovaAI OS

NovaAI OS is a small educational i386 OS for QEMU and v86 with a BIOS bootloader, a preemptive kernel, a shell, a graphical desktop, a FAT16 data disk and an offline intent classifier. It runs in 32-bit protected mode. Use it with trusted programs and a disposable virtual machine.

![NovaAI OS desktop in QEMU showing system status, file creation, append and network configuration](docs/images/desktop.png)

## Run in v86

[Download NovaAI-v86.img (8 MiB)](https://github.com/vishal51512/kernel_dev/raw/refs/heads/main/NovaAI-v86.img) or run `make v86` to build it in `build/`.

Open [v86](https://copy.sh/v86/) and select `NovaAI-v86.img` as **Hard disk image (HDA)**. Use 64 MiB of RAM and 8 MiB of video memory. Leave the floppy and CD-ROM fields empty. Start the emulator, click its screen and type `desktop` at the `nova>` prompt.

The 8 MiB image contains the bootloader, kernel and a fresh FAT16 partition starting at sector 2048. It never imports your QEMU data disk. Files survive a guest reboot. Export the modified hard disk before closing or reloading the browser tab to keep your changes. Save exports outside `build/`.

![NovaAI OS running in v86 after a reboot, showing a saved file and the system monitor](docs/images/v86.png)

## Run in QEMU

On an x86 Debian or Ubuntu host, install the dependencies and run the OS.

```sh
sudo apt-get update
sudo apt-get install build-essential gcc-multilib binutils nasm qemu-system-x86 qemu-system-gui python3
make run
```

At the `nova>` prompt, type `help` or `desktop`. Use `make headless` for the serial console on a machine without a graphical display. Type `shutdown` to exit. Use `make debug` to start paused for GDB and load symbols from `build/kernel.elf`.

If you already have the [boot image](os.bin) and a generated `data.img`, run the following command from their directory.

```sh
qemu-system-i386 -smp 2 -vga std -nic user,model=rtl8139 \
  -drive file=os.bin,format=raw,index=0 \
  -drive file=data.img,format=raw,index=1 -serial stdio
```

Use the default PC machine with SeaBIOS. Keep the boot image on IDE master and the writable data volume on IDE slave. Running only `os.bin` starts the shell without file storage.

## Files and shell

`make` and `./build.sh` create `data.img` on first use. Rebuilding and `make clean` preserve this disk. Back it up with QEMU stopped. Never substitute a physical disk. To try a separate blank volume, run `python3 tools/volume.py scratch.img build/hello.elf` and use it as disk 1.

Try the following in the shell.

```text
mkdir projects
cd projects
touch hello.txt
write hello.txt "Hello"
append hello.txt " World"
cat hello.txt
edit hello.txt
ls
reboot
```

After reboot, use `cd projects` and `cat hello.txt`. The editor starts at the end of the text. Backspace erases, Enter saves, and Escape cancels. Use `cd ..` for the parent, `cd /` for the root, and `rm name` to remove a file or an empty folder.

The IDE driver uses ATA PIO. The 4 MiB FAT16 volume uses mirrored allocation tables and short 8.3 names. The root has 256 slots. Each subdirectory holds 14 user entries. Files can span up to 128 clusters (64 KiB). Use `append name text` to extend an existing text file. Replacements and appends need enough free space for a complete new copy. The old clusters are released after the new directory entry is saved. Use one path component at a time. There is no journal or crash recovery. The virtual filesystem also exposes read-only `/proc/mem`, `/proc/uptime` and `/proc/tasks` through `cat`.

Use Up and Down for the eight-entry history, or type `history`. Other commands include `date` for the CMOS clock, `clear`, `about`, `mem`, `monitor`, `tasks`, `calc 12*7`, `reboot` and `shutdown`. The shell accepts up to 71 characters per line.

## Processes and CPUs

The PIT ticks at 100 Hz. An interrupt frame and kernel stack are saved per task. The console, worker and built-in Ring 3 demo are permanent. Four additional slots support dynamic ELF applications with private page directories, a read-only code page and a writable stack. The scheduler uses weighted round robin. Weights range from one to five consecutive ticks.

```text
cd /
run hello.elf
run hello.elf
nice 3 4
ps
send 4 z
kill 3
checksum hello.elf
```

The example assumes the first free PIDs are 3 and 4. The demo waits for one mailbox character, prints it, then exits. Use `ps` to check active PIDs. The `int 0x80` interface uses EAX for the syscall and EBX for data. Calls 0 through 5 write a byte, wait for an interrupt, exit, receive a byte, get the PID and send a byte respectively. For send, encode the destination as `(pid << 8) | byte`.

The ELF loader accepts one static i386 RX segment at `0x400000`. See `apps/hello.asm`. The boot allocator uses E820 memory below 4 MiB, reserves stack guards and allocates a 1 MiB heap. User application exceptions end that process. Kernel faults halt with a serial register report.

On the two-vCPU QEMU profile, the bootstrap CPU runs the scheduler. The second CPU starts via a local APIC startup interrupt and handles FNV-1a checksum jobs. A single CPU handles these jobs locally when booted alone. General task migration and parallel scheduling are outside this implementation.

## Desktop

Type `desktop` with standard QEMU VGA. The OS uses an 800×600 double-buffered framebuffer and a PS/2 mouse. Drag the title bar. The taskbar and F1–F4 select one foreground window at a time.

| Key | Application | Controls |
| --- | --- | --- |
| F1 | Terminal | Same shell as text mode |
| F2 | Files | Click a folder or file. Backspace moves up. Up and Down change pages. |
| F3 | Notepad | Edit NOTES.TXT in the current directory or open another file through Files. Enter saves. |
| F4 | Calculator | Enter two nonnegative integers up to 9999 with +, -, * or /. Division truncates. |

| Files · F2 | Notepad · F3 | Calculator · F4 |
| :---: | :---: | :---: |
| [![Files showing folders, notes and HELLO.ELF](docs/images/files.png)](docs/images/files.png) | [![Notepad editing the project journal in NOTES.TXT](docs/images/notepad.png)](docs/images/notepad.png) | [![Calculator showing the result of 128 times 512](docs/images/calculator.png)](docs/images/calculator.png) |

Select a screenshot to view it at full size. All four screenshots were captured in QEMU.

Escape returns to the terminal. Save text before switching apps. The graphical and text shells share a working directory.

## Networking

`net` initializes the RTL8139 and obtains an IPv4 lease via DHCP. `ping` tests the gateway. Try `dns example.com` or `http 10.0.2.2 8000` for a local HTTP server. An optional DNS server and port can be given as `dns nova.test 10.0.2.2 5353`.

This polling stack implements ARP, ICMP echo, UDP for DHCP and DNS A records, and a small TCP client for HTTP/1.0 GET /. HTTP output is capped at 2048 bytes. It assumes in-order packets and lacks reliable retransmission, TLS, and general socket APIs. Public name resolution depends on the host and QEMU backend. Use local test services.

## Offline assistant

Try `ask how much memory is free`, `ask list my files`, `ask system status` or `ask network failure`. The build trains a small word-based intent classifier from examples in `tools/train.py`. Integer weights are compiled into the kernel. The six query actions are mem, tasks, ls, date, monitor and help. Three diagnostic intents give predefined advice about disk errors, networking and faults. Ambiguous requests may be declined. Unknown shell commands get edit-distance suggestions. The assistant does not use an LLM, contact a service, or inspect crash dumps.

## Verification

Run `make test`. An in-memory FAT16 test checks fragmented files, allocation failures, invalid chains and mirrored tables. The first QEMU test boots without a data disk and checks keyboard input, VGA, heap checks and sustained task progress. The second uses a temporary disk, two CPUs, a virtual NIC and local UDP and HTTP fixtures. It exercises reboot persistence, editing, process control, messaging, CPU offload, the assistant, networking, graphics, mouse movement and shutdown. Neither test writes to your persistent disk.

The BIOS bootloader reads at most 127 kernel sectors in one extended read. The Makefile lists the active sources. Legacy stand-alone boot and fault examples are excluded. The main test suite targets QEMU. The single-disk build was also checked with the v86 WebAssembly emulator for boot, keyboard input, storage across reboot and desktop rendering.

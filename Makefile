# Optional unpacked Debian tools for workspaces without a system installation.
TOOLS_ROOT ?= $(wildcard /workspace/.nova-tools/usr)
ifneq ($(TOOLS_ROOT),)
export PATH := $(PATH):$(TOOLS_ROOT)/bin
export LD_LIBRARY_PATH := $(TOOLS_ROOT)/lib/x86_64-linux-gnu$(if $(LD_LIBRARY_PATH),:$(LD_LIBRARY_PATH))
QEMU ?= $(TOOLS_ROOT)/bin/qemu-system-i386 -L $(TOOLS_ROOT)/share/seabios -L $(TOOLS_ROOT)/share/qemu
endif
NASM ?= nasm
QEMU ?= qemu-system-i386
CFLAGS := -Ibuild -m32 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables \
          -mgeneral-regs-only -mpreferred-stack-boundary=2 -Wall -Wextra -Werror -Os -g -MMD -MP
CFILES := assistant net gui smp disk fs kernel vga idt pic keyboard timer task scheduler tasks paging heap user gdt tss memory syscall fault
ASMFILES := kernel_entry ap isr task_switch gdt_flush isr_syscall
OBJECTS := $(addprefix build/,$(addsuffix .o,$(CFILES) $(ASMFILES)))
RUN := $(QEMU) -smp 2 -vga std -nic user,model=rtl8139 -drive file=data.img,format=raw,index=1 -drive format=raw,file=os.bin,index=0 -serial stdio
.PHONY: all clean run headless debug test
all: os.bin data.img

build:
	mkdir -p $@
build/%.o: kernel/%.c Makefile | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: kernel/%.asm Makefile | build
	$(NASM) -f elf32 -g -F dwarf $< -o $@
build/kernel.elf: $(OBJECTS) kernel/linker.ld
	$(LD) -m elf_i386 -z noexecstack -T kernel/linker.ld -o $@ $(OBJECTS)
build/kernel.bin: build/kernel.elf
	objcopy -O binary $< $@
os.bin: build/kernel.bin bootloader/boot.asm Makefile
	@set -e; sectors=$$(( ($$(stat -c%s $<) + 511) / 512 )); \
	$(NASM) -f bin -DKERNEL_SECTORS=$$sectors bootloader/boot.asm -o build/boot.bin; \
	cat build/boot.bin $< > build/os.tmp; \
	truncate -s $$(( (sectors + 1) * 512 )) build/os.tmp; \
	mv build/os.tmp $@; echo "Built $@ ($$sectors kernel sectors)"
run: all
	$(RUN)
headless: all
	$(RUN) -display none
debug: all
	$(RUN) -s -S
test: os.bin build/hello.elf build/storage-test
	python3 tools/volume.py - build/hello.elf | build/storage-test
	python3 tests/boot.py $(QEMU)
	python3 tests/system.py $(QEMU)
clean:
	$(RM) build/*.o build/*.d build/*.bin build/kernel.elf build/model.h build/hello.elf build/storage-test build/kernel-v86.elf build/NovaAI-v86.img os.bin
-include $(OBJECTS:.o=.d)

build/hello.elf: apps/hello.asm | build
	$(NASM) -f bin $< -o $@
data.img: | build/hello.elf
	python3 tools/volume.py $@ build/hello.elf

build/model.h: tools/train.py | build
	python3 $<
build/assistant.o: build/model.h

build/storage-test: tests/storage.c kernel/fs.c kernel/fs.h kernel/task.h Makefile | build
	$(CC) -ffreestanding -Wall -Wextra -Werror -Ikernel tests/storage.c kernel/fs.c -o $@

# One bootable IDE disk for v86. Always populate it from a fresh volume.
V86_LBA := 2048
V86_OBJECTS := $(subst build/disk.o,build/disk-v86.o,$(OBJECTS))
.PHONY: v86
v86: build/NovaAI-v86.img
build/disk-v86.o: kernel/disk.c Makefile | build
	$(CC) $(CFLAGS) -DNOVA_VOLUME_LBA=$(V86_LBA) -c $< -o $@
-include build/disk-v86.d
build/kernel-v86.elf: $(V86_OBJECTS) kernel/linker.ld
	$(LD) -m elf_i386 -z noexecstack -T kernel/linker.ld -o $@ $(V86_OBJECTS)
build/NovaAI-v86.img: build/kernel-v86.elf build/hello.elf bootloader/boot.asm tools/volume.py tools/v86.py Makefile
	objcopy -O binary $< build/kernel-v86.bin
	python3 tools/volume.py - build/hello.elf > build/volume-v86.bin
	python3 tools/v86.py $(NASM) $(V86_LBA) $@

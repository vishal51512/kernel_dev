# Optional unpacked Debian tools for workspaces without a system installation.
TOOLS_ROOT ?= $(wildcard /workspace/.nova-tools/usr)
ifneq ($(TOOLS_ROOT),)
export PATH := $(PATH):$(TOOLS_ROOT)/bin
export LD_LIBRARY_PATH := $(TOOLS_ROOT)/lib/x86_64-linux-gnu$(if $(LD_LIBRARY_PATH),:$(LD_LIBRARY_PATH))
QEMU ?= $(TOOLS_ROOT)/bin/qemu-system-i386 -L $(TOOLS_ROOT)/share/seabios -L $(TOOLS_ROOT)/share/qemu
endif
NASM ?= nasm
QEMU ?= qemu-system-i386
CFLAGS := -m32 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables \
          -mgeneral-regs-only -mpreferred-stack-boundary=2 -Wall -Wextra -Werror -O2 -g -MMD -MP
CFILES := kernel vga idt pic keyboard timer task scheduler tasks paging heap user gdt tss memory syscall fault
ASMFILES := kernel_entry isr task_switch gdt_flush isr_syscall
OBJECTS := $(addprefix build/,$(addsuffix .o,$(CFILES) $(ASMFILES)))
RUN := $(QEMU) -nic none -drive format=raw,file=os.bin -serial stdio -no-reboot
.PHONY: all clean run debug test
all: os.bin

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
run: os.bin
	$(RUN)
debug: os.bin
	$(RUN) -s -S
test: os.bin
	python3 tests/boot.py $(QEMU)
clean:
	$(RM) build/*.o build/*.d build/*.bin build/kernel.elf os.bin
-include $(OBJECTS:.o=.d)

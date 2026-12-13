ENTRY(_start)
SECTIONS {
    . = 0x10000;
    .text : { *(.entry) *(.text*) }
    .rodata : { *(.rodata*) }
    .user ALIGN(4096) : { *(.user) }
    ASSERT(SIZEOF(.user) <= 4096, "User demo exceeds one page")
    .data ALIGN(4096) : { *(.data*) }
    .bss ALIGN(4096) (NOLOAD) : {
        bss_start = .;
        *(.bss*) *(COMMON)
        bss_end = .;
    }
    ASSERT(. < 0x80000, "Kernel overlaps boot stack")
    /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
}

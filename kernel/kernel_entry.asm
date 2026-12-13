bits 32
section .entry progbits alloc exec nowrite
global _start
extern kernel_main, bss_start, bss_end
_start:
    cld
    xor eax, eax
    mov edi, bss_start
    mov ecx, bss_end
    sub ecx, edi
    rep stosb
    call kernel_main
.halt:
    cli
    hlt
    jmp .halt

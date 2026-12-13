; Copied to 0x7000. AP starts in real mode at vector 7.
bits 16
section .rodata
global ap_start,ap_end
extern ap_main
ap_start:
    cli
    xor ax,ax
    mov ds,ax
    lgdt [0x7000+descriptor-ap_start]
    mov eax,cr0
    or al,1
    mov cr0,eax
    jmp 8:(0x7000+protected-ap_start)
align 8
gdt: dq 0,0x00cf9a000000ffff,0x00cf92000000ffff
descriptor: dw 23
dd 0x7000+gdt-ap_start
bits 32
protected:
    mov ax,16
    mov ds,ax
    mov es,ax
    mov ss,ax
    mov esp,0x80000
    mov eax,ap_main
    jmp eax
ap_end:
section .text
global ap_wake
ap_wake:
    mov dword [0xfee000b0],0
    iretd

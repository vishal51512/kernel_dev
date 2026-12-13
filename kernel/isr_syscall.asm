bits 32
global isr_syscall
extern syscall_handler
isr_syscall:
    pushad
    cld
    push ds
    push es
    push fs
    push gs
    push ebx
    push eax
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    call syscall_handler
    add esp, 8
    pop gs
    pop fs
    pop es
    pop ds
    mov [esp+28], eax
    popad
    iretd

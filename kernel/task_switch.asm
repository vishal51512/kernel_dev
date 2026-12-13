bits 32
global isr_timer
extern timer_handler
isr_timer:
    pushad
    cld
    push esp
    call timer_handler
    mov esp, eax            ; Resume from the selected interrupt frame
    test byte [esp + 36], 3 ; saved CS
    mov ax, 0x10
    jz .segments
    mov ax, 0x23
.segments:
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    popad
    iretd

; Single-segment i386 ELF. Wait for a mailbox byte, echo it and exit.
bits 32
org 0x400000
db 0x7f, "ELF", 1, 1, 1
times 9 db 0
dw 2, 3
dd 1, entry, 52, 0, 0
dw 52, 32, 1, 0, 0, 0
dd 1, 0, $$, $$, end-$$, end-$$, 5, 4096
entry:
    mov eax, 1
    int 0x80
    mov eax, 3
    int 0x80
    test eax, eax
    jz entry
    mov ebx, eax
    xor eax, eax
    int 0x80
    mov eax, 2
    int 0x80
end:

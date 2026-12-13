bits 16
org 0x7c00
%if KERNEL_SECTORS < 1 || KERNEL_SECTORS > 127
    %error "Kernel must fit in one BIOS extended read"
%endif
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    cld
    sti
    mov [drive], dl
    mov ax, 3                  ; VGA text mode
    int 0x10
    ; Preserve the BIOS 8x16 font for the graphical terminal.
    mov ax,0x1130
    mov bh,6
    int 0x10
    mov si,bp
    push es
    pop ds
    xor ax,ax
    mov es,ax
    mov di,0x6000
    mov cx,2048
    rep movsw
    mov ds,ax
    mov dl, [drive]
    mov si, packet
    mov ah, 0x42               ; BIOS extended LBA read
    int 0x13
    jc disk_error

    ; Up to 64 legacy 20-byte E820 records below the boot sector.
    xor ebx, ebx
    mov di, 0x5004
    mov dword [0x5000], 0
.map:
    mov eax, 0xe820
    mov edx, 0x534d4150
    mov ecx, 20
    int 0x15
    jc .done
    cmp eax, 0x534d4150
    jne .done
    cmp ecx, 20
    jb .done
    inc dword [0x5000]
    add di, 20
    cmp dword [0x5000], 64
    jae .done
    test ebx, ebx
    jnz .map
.done:
    cli
    in al, 0x92                ; enable A20
    or al, 2
    and al, 0xfe
    out 0x92, al
    lgdt [gdtr]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:protected

disk_error:
    mov si, error_msg
    mov bx, 7
.print:
    lodsb
    test al, al
    jz .stop
    mov ah, 0x0e
    int 0x10
    jmp .print
.stop:
    cli
    hlt
    jmp .stop

align 4
packet:
    db 16, 0
    dw KERNEL_SECTORS
    dw 0, 0x1000               ; physical address 0x10000
    dq 1
drive db 0
error_msg db 'Disk read failed. Boot as a BIOS hard disk.', 0
align 8
gdt:
    dq 0, 0x00cf9a000000ffff, 0x00cf92000000ffff
gdtr:
    dw gdtr - gdt - 1
    dd gdt

bits 32
protected:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    jmp 0x10000
times 510-($-$$) db 0
dw 0xaa55

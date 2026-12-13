bits 32
global isr_keyboard, exception_table
extern keyboard_handler, fault_handler

global isr_mouse
extern mouse_handler
isr_mouse:
    pushad
    cld
    call mouse_handler
    popad
    iretd

isr_keyboard:
    pushad
    cld
    call keyboard_handler
    popad
    iretd

%assign vector 0
%rep 32
exception_%+vector:
    ; Normalize exceptions with and without CPU error codes.
    %if vector != 8 && (vector < 10 || vector > 14) && vector != 17 && vector != 21 && vector != 29 && vector != 30
        push dword 0
    %endif
    push dword vector
    jmp fault
%assign vector vector+1
%endrep
fault:
    cld
    call fault_handler
    ud2

section .rodata
exception_table:
%assign vector 0
%rep 32
    dd exception_%+vector
%assign vector vector+1
%endrep

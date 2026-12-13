#include "vga.h"
#include <stdint.h>

volatile uint32_t user_waits;

void syscall_handler(uint32_t eax, uint32_t ebx) {
    switch (eax) {
        case 0:  // sys_write
            vga_putchar((char)ebx);
            break;
        case 1:  // sleep until the next hardware interrupt
            user_waits++;
            __asm__ volatile ("sti; hlt; cli" ::: "memory");
            break;
        default:
            break;
    }
}


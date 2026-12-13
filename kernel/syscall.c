#include "task.h"
#include "vga.h"
#include <stdint.h>

volatile uint32_t user_waits;

unsigned syscall_handler(uint32_t eax, uint32_t ebx) {
    switch (eax) {
    case 0: // sys_write
        vga_putchar((char)ebx);
        break;
    case 1: // sleep until the next hardware interrupt
        user_waits++;
        __asm__ volatile("sti; hlt; cli" ::: "memory");
        break;
    case 2:
        if (current >= FIRST_APP) {
            tasks[current].active = 0;
            for (;;)
                __asm__ volatile("sti;hlt");
        }
        break;
    case 3: {
        unsigned b = tasks[current].mail;
        tasks[current].mail = 0;
        return b;
    }
    case 4:
        return current;
    case 5: {
        unsigned id = ebx >> 8;
        if (id < FIRST_APP || id >= TASK_COUNT || !tasks[id].active || tasks[id].mail)
            return 0;
        tasks[id].mail = ebx & 255;
        return 1;
    }
    default:
        break;
    }
    return eax;
}

#include "vga.h"
#include "task.h"

void fault_handler(uint32_t vector, uint32_t code, uint32_t ip, uint32_t cs, uint32_t flags) {
    uint32_t cr2;
    __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
    int app = (cs & 3) == 3 && current >= FIRST_APP && current < TASK_COUNT;
    vga_print(app ? "\nApplication stopped, vector=" : "\nPANIC vector=");
    print_hex(vector);
    vga_print(" error=");
    print_hex(code);
    vga_print(" eip=");
    print_hex(ip);
    vga_print(" cs=");
    print_hex(cs);
    vga_print(" flags=");
    print_hex(flags);
    if (vector == 14) {
        vga_print(" address=");
        print_hex(cr2);
    }
    if (app) {
        vga_putchar('\n');
        tasks[current].active = 0;
        for (;;)
            __asm__ volatile("sti; hlt");
    }
    for (;;)
        __asm__ volatile("cli; hlt");
}

#include "vga.h"

void fault_handler(uint32_t vector, uint32_t code, uint32_t ip, uint32_t cs, uint32_t flags) {
    uint32_t cr2;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
    vga_print("\nPANIC vector="); print_hex(vector);
    vga_print(" error="); print_hex(code);
    vga_print(" eip="); print_hex(ip);
    vga_print(" cs="); print_hex(cs);
    vga_print(" flags="); print_hex(flags);
    if (vector == 14) {
        vga_print(" address="); print_hex(cr2);
    }
    for (;;) __asm__ volatile ("cli; hlt");
}

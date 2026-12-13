#ifndef VGA_H
#define VGA_H
#include <stdint.h>
void serial_init(void);
void print_hex(uint32_t value);

void vga_clear();
void vga_print(const char* str);
void vga_putchar(char c);
#endif

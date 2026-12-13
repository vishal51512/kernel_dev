#include "gui.h"
#include "vga.h"
#include "port.h"

#define COM1 0x3f8
void serial_init(void) {
    outb(COM1 + 1, 0);
    outb(COM1 + 3, 0x80);
    outb(COM1, 1);
    outb(COM1 + 1, 0);
    outb(COM1 + 3, 3);
    outb(COM1 + 2, 0xc7);
    outb(COM1 + 4, 0x0b);
}

static void serial_put(char c) {
    for (int i = 0; i < 10000; i++) {
        if (inb(COM1 + 5) & 0x20) {
            outb(COM1, c);
            return;
        }
    }
}

void print_hex(uint32_t value) {
    vga_print("0x");
    for (int i = 28; i >= 0; i -= 4)
        vga_putchar("0123456789ABCDEF"[(value >> i) & 15]);
}

#define VGA_ADDRESS 0xB8000
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

static unsigned short vga[2000];
static unsigned char color = 0x0F; /* white on black */
static int cursor_x = 0;
static int cursor_y = 0;
static void refresh(void) { terminal_changed(vga, cursor_x, cursor_y); }

static unsigned short vga_entry(char c) { return (unsigned short)c | (unsigned short)color << 8; }

/* Scroll the screen up one line. */
static void vga_scroll() {
    /* Move every row up by one. */
    for (int row = 1; row < VGA_HEIGHT; row++)
        for (int col = 0; col < VGA_WIDTH; col++)
            vga[(row - 1) * VGA_WIDTH + col] = vga[row * VGA_WIDTH + col];

    /* Clear the last row. */
    for (int col = 0; col < VGA_WIDTH; col++)
        vga[(VGA_HEIGHT - 1) * VGA_WIDTH + col] = vga_entry(' ');

    cursor_y = VGA_HEIGHT - 1;
}

void vga_clear() {
    for (int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        vga[i] = vga_entry(' ');
    cursor_x = 0;
    cursor_y = 0;
    refresh();
}

void vga_putchar(char c) {
    if (c == '\n')
        serial_put('\r');
    serial_put(c);
    if (c == '\b') {
        if (cursor_x == 0 && cursor_y > 0) {
            cursor_y--;
            cursor_x = VGA_WIDTH;
        }
        if (cursor_x > 0) {
            cursor_x--;
            vga[cursor_y * VGA_WIDTH + cursor_x] = vga_entry(' ');
            serial_put(' ');
            serial_put('\b');
        }
        refresh();
        return;
    }
    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
    } else {
        vga[cursor_y * VGA_WIDTH + cursor_x] = vga_entry(c);
        cursor_x++;
        if (cursor_x >= VGA_WIDTH) {
            cursor_x = 0;
            cursor_y++;
        }
    }

    if (cursor_y >= VGA_HEIGHT)
        vga_scroll();
    refresh();
}

void vga_print(const char *str) {
    for (int i = 0; str[i] != '\0'; i++)
        vga_putchar(str[i]);
}

#include "task.h"
#include "keyboard.h"
#include "heap.h"
#include "vga.h"

extern volatile uint32_t user_waits;
static volatile uint32_t worker_steps;

void worker_task(void) {
    vga_putchar('B');
    for (;;) {
        worker_steps++;
        __asm__ volatile ("hlt");
    }
}

static int equal(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static void decimal(uint32_t n) {
    if (n >= 10) decimal(n / 10);
    vga_putchar('0' + n % 10);
}

static void command(const char *line) {
    if (equal(line, "help")) {
        vga_print("help   tasks   mem   clear   about\n");
    } else if (equal(line, "tasks")) {
        vga_print("Dispatches: A="); decimal(tasks[CONSOLE].runs);
        vga_print(" B="); decimal(tasks[WORKER].runs);
        vga_print(" U="); decimal(tasks[USER].runs);
        vga_print("\nWorker steps="); decimal(worker_steps);
        vga_print(" User waits="); decimal(user_waits);
        vga_putchar('\n');
    } else if (equal(line, "mem")) {
        vga_print("Free heap bytes: "); decimal(heap_available());
        vga_putchar('\n');
    } else if (equal(line, "clear")) {
        vga_clear();
    } else if (equal(line, "about")) {
        vga_print("NovaAI OS | x86 protected mode | 100 Hz timer | Ring 3 demo\n");
    } else if (*line) {
        vga_print("Unknown command. Type help.\n");
    }
}

void console_task(void) {
    vga_putchar('A');
    while (worker_steps < 2 || user_waits < 2)
        __asm__ volatile ("hlt");
    vga_print("\nReady. Type help for commands.\nnova> ");
    char line[64];
    unsigned length = 0;
    for (;;) {
        char c = keyboard_read();
        if (!c) {
            __asm__ volatile ("hlt");
        } else if (c == '\n') {
            line[length] = 0;
            vga_putchar(c);
            command(line);
            length = 0;
            vga_print("nova> ");
        } else if (c == '\b') {
            if (length) {
                length--;
                vga_putchar(c);
            }
        } else if (length < sizeof line - 1) {
            line[length++] = c;
            vga_putchar(c);
        }
    }
}

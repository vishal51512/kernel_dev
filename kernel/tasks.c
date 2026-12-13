#include "gui.h"
#include "fs.h"
#include "port.h"
#include "shell.h"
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
        __asm__ volatile("hlt");
    }
}

int equal(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

void decimal(uint32_t n) {
    if (n >= 10)
        decimal(n / 10);
    vga_putchar('0' + n % 10);
}

static void basic(const char *line) {
    if (equal(line, "help")) {
        vga_print("help   tasks   mem   clear   about   date   history   reboot   shutdown\nls  cd "
                  " mkdir  touch  write  append  cat  edit  rm  desktop  calc\nrun  ps  send  kill  nice  "
                  "net  ping  dns  http  ask  monitor  checksum\n");
    } else if (equal(line, "tasks")) {
        vga_print("Dispatches: A=");
        decimal(tasks[CONSOLE].runs);
        vga_print(" B=");
        decimal(tasks[WORKER].runs);
        vga_print(" U=");
        decimal(tasks[USER].runs);
        vga_print("\nWorker steps=");
        decimal(worker_steps);
        vga_print(" User waits=");
        decimal(user_waits);
        vga_putchar('\n');
    } else if (equal(line, "mem")) {
        vga_print("Free heap bytes: ");
        decimal(heap_available());
        vga_putchar('\n');
    } else if (equal(line, "clear")) {
        vga_clear();
    } else if (equal(line, "about")) {
        vga_print("NovaAI OS | x86 protected mode | 100 Hz timer | Ring 3 demo\n");
    } else if (*line) {
        vga_print("Unknown command. Type help.\n");
        suggest(line);
    }
}

char *word(char **s) {
    while (**s == ' ')
        (*s)++;
    char *p = *s;
    while (**s && **s != ' ')
        (*s)++;
    if (**s)
        *(*s)++ = 0;
    while (**s == ' ')
        (*s)++;
    return p;
}
unsigned number(const char *s) {
    unsigned n = 0;
    if (!*s)
        return ~0u;
    while (*s) {
        if (*s < '0' || *s > '9' || n > 100000000)
            return ~0u;
        n = n * 10 + *s++ - '0';
    }
    return n;
}
static void show(const char *s) {
    vga_print(s);
    vga_putchar('\n');
}
static unsigned rtc(unsigned reg) {
    outb(0x70, reg);
    return inb(0x71);
}
void clock_print(void) {
    unsigned regs[] = {9, 8, 7, 4, 2, 0};
    while (rtc(10) & 128) {
    }
    int binary = rtc(11) & 4;
    vga_print("20");
    for (int i = 0; i < 6; i++) {
        unsigned n = rtc(regs[i]);
        if (!binary)
            n = n / 16 * 10 + n % 16;
        vga_putchar('0' + n / 10);
        vga_putchar('0' + n % 10);
        vga_putchar("-- ::\n"[i]);
    }
}
static char history[8][72];
static unsigned count;
static char text[FILE_LIMIT + 1];
void edit(const char *name) {
    int n = file_read(name, text, sizeof text);
    if (n < 0)
        n = 0;
    text[n] = 0;
    show("Enter saves, Esc cancels. Backspace erases.");
    vga_print(text);
    for (;;) {
        char c = keyboard_read();
        if (!c) {
            __asm__ volatile("hlt");
            continue;
        }
        if (c == 27) {
            show("\nCancelled");
            return;
        }
        if (c == '\n') {
            text[n] = 0;
            show(file_write(name, text, 0) ? "\nSaved" : "\nSave failed");
            return;
        }
        if (c == '\b' && n) {
            n--;
            vga_putchar(c);
        }
        if (c >= 32 && n < FILE_LIMIT) {
            text[n++] = c;
            vga_putchar(c);
        }
    }
}
void command(char *line) {
    char *op = word(&line);
    if (equal(op, "ask")) {
        ask(line);
        return;
    }
    if (equal(op, "monitor")) {
        monitor();
        return;
    }
    char *name = word(&line);
    int ok = 1;
    if (equal(op, "ls"))
        list(show);
    else if (equal(op, "mkdir"))
        ok = file_write(name, 0, 1);
    else if (equal(op, "touch"))
        ok = file_write(name, 0, 0);
    else if (equal(op, "write") || equal(op, "append")) {
        if (*line == '"') {
            char *end = ++line;
            while (*end)
                end++;
            if (end == line || end[-1] != '"') {
                show("Missing closing quote");
                return;
            }
            end[-1] = 0;
        }
        if (equal(op, "append")) {
            int n = file_read(name, text, sizeof text);
            unsigned len = 0;
            while (line[len])
                len++;
            if (n < 0 || len > FILE_LIMIT - (unsigned)n) {
                show("Append failed. Check file and 64 KiB limit.");
                return;
            }
            copy(text + n, line, len + 1);
            line = text;
        }
        ok = file_write(name, line, 0);
    } else if (equal(op, "rm"))
        ok = file_remove(name);
    else if (equal(op, "cd"))
        ok = change_dir(name);
    else if (equal(op, "checksum"))
        checksum(name);
    else if (equal(op, "desktop"))
        desktop();
    else if (equal(op, "calc")) {
        char out[16];
        show(calculate(name, out) ? out : "Use calc 12+3");
    } else if (equal(op, "edit"))
        edit(name);
    else if (equal(op, "cat")) {
        ok = file_read(name, text, sizeof text) >= 0;
        if (ok)
            show(text);
    } else if (equal(op, "date"))
        clock_print();
    else if (equal(op, "reboot"))
        outb(0x64, 0xfe);
    else if (equal(op, "shutdown"))
        outw(0x604, 0x2000);
    else if (equal(op, "history")) {
        for (unsigned i = count > 8 ? count - 8 : 0; i < count; i++)
            show(history[i % 8]);
    } else if (!network(op, name, line) && !process_command(op, name, line))
        basic(op);
    if (!ok)
        show("Operation failed. Check volume, name and arguments.");
}
void console_task(void) {
    vga_putchar('A');
    while (worker_steps < 2 || user_waits < 2)
        __asm__ volatile("hlt");
    show(mount() ? "\nFAT16 mounted" : "\nNo data volume");
    vga_print("Ready. Type help for commands.\nnova> ");
    char line[72];
    unsigned length = 0, pos = count;
    for (;;) {
        char c = keyboard_read();
        if (!c) {
            __asm__ volatile("hlt");
            continue;
        }
        if (gui_key(c))
            continue;
        if (c == 1 || c == 2) {
            if (c == 1 && pos && count - pos < 8)
                pos--;
            if (c == 2 && pos < count)
                pos++;
            while (length) {
                vga_putchar('\b');
                length--;
            }
            if (pos < count) {
                char *s = history[pos % 8];
                while (*s)
                    vga_putchar(line[length++] = *s++);
            }
        } else if (c == '\n') {
            line[length] = 0;
            if (length)
                copy(history[count++ % 8], line, length + 1);
            vga_putchar(c);
            command(line);
            length = 0;
            pos = count;
            vga_print("nova> ");
        } else if (c == '\b' && length) {
            length--;
            vga_putchar(c);
        } else if (c >= 32 && length < sizeof line - 1)
            vga_putchar(line[length++] = c);
    }
}

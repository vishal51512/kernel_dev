#include "gui.h"
#include "keyboard.h"
#include "port.h"

static const char keymap[] = "\0\0"
                             "1234567890-=\b"
                             "\0qwertyuiop[]\n"
                             "\0asdfghjkl;'`"
                             "\0\\zxcvbnm,./\0"
                             "*\0 ";

// Single IRQ producer and single console consumer.
static volatile char queue[128];
static volatile unsigned head, tail;

void keyboard_handler(void) {
    unsigned code = inb(0x60);
    static int shift;
    if ((code & 127) == 42 || (code & 127) == 54)
        shift = !(code & 128);
    unsigned next = (head + 1) % sizeof queue;
    char c = code >= 59 && code <= 62 ? (int)code - 56
             : code == 72             ? 1
             : code == 80             ? 2
             : code == 1              ? 27
             : code < sizeof keymap   ? keymap[code]
                                      : 0;
    if (shift && c >= 97 && c <= 122)
        c -= 32;
    else if (shift && c == 39)
        c = 34;
    else if (shift && c == 56)
        c = 42;
    else if (shift && c == 61)
        c = 43;
    else if (shift && c == 45)
        c = 95;
    if (c && next != tail) {
        queue[head] = c;
        head = next;
    }
    outb(0x20, 0x20);
}

char keyboard_read(void) {
    desktop_poll();
    if (tail == head) {
        if (!(inb(0x3fd) & 1))
            return 0;
        char c = inb(0x3f8);
        if (c == 127) return 8;
        return c == 13 ? 10 : c;
    }
    char c = queue[tail];
    tail = (tail + 1) % sizeof queue;
    return c;
}

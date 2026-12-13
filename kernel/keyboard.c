#include "keyboard.h"
#include "port.h"

static const char keymap[] =
    "\0\0" "1234567890-=\b"
    "\0qwertyuiop[]\n"
    "\0asdfghjkl;'`"
    "\0\\zxcvbnm,./\0"
    "*\0 ";

// Single IRQ producer and single console consumer.
static volatile char queue[128];
static volatile unsigned head, tail;

void keyboard_handler(void) {
    unsigned code = inb(0x60);
    unsigned next = (head + 1) % sizeof queue;
    if (code < sizeof keymap && keymap[code] && next != tail) {
        queue[head] = keymap[code];
        head = next;
    }
    outb(0x20, 0x20);
}

char keyboard_read(void) {
    if (tail == head) return 0;
    char c = queue[tail];
    tail = (tail + 1) % sizeof queue;
    return c;
}

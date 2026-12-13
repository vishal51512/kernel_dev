#include "timer.h"
#include "port.h"
#include "vga.h"
#include "scheduler.h"

volatile unsigned ticks;
frame_t *timer_handler(frame_t *frame) {
    ticks++;
    outb(0x20, 0x20);
    return scheduler_tick(frame);
}

void timer_init(unsigned int freq) {
    unsigned int divisor = 1193182 / freq;

    outb(0x43, 0x36);           /* command byte */
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}


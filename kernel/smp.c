#include "fs.h"
#include "port.h"
#include "paging.h"
#include "vga.h"
#include "shell.h"
extern char ap_start[], ap_end[];
static volatile unsigned *const lapic = (void *)0xfee00000;
static struct __attribute__((packed)) {
    unsigned short limit;
    uint32_t base;
} local_idt;
static volatile unsigned online, pending, result;
static char input[FILE_LIMIT + 1];
static unsigned length;
static unsigned hash(void) {
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < length; i++)
        h = (h ^ (unsigned char)input[i]) * 16777619u;
    return h;
}
void ap_main(void) {
    __asm__ volatile("lidt %0" ::"m"(local_idt));
    lapic[0xf0 / 4] = 0x1ff;
    online = 1;
    for (;;) {
        __asm__ volatile("cli" ::: "memory");
        if (pending) {
            result = hash();
            pending = 0;
        }
        __asm__ volatile("sti;hlt" ::: "memory");
    }
}
static void ipi(unsigned cmd) {
    lapic[0x310 / 4] = 1u << 24;
    lapic[0x300 / 4] = cmd;
    for (int i = 0; i < 100000 && (lapic[0x300 / 4] & 4096); i++)
        __asm__ volatile("pause");
}
void smp_init(void) {
    outb(0x70, 0x5f);
    if (!inb(0x71))
        return;
    map_device(0xfee00000);
    __asm__ volatile("sidt %0" : "=m"(local_idt));
    copy((void *)0x7000, ap_start, ap_end - ap_start);
    ipi(0xc500);
    for (int i = 0; i < 20000; i++)
        outb(0x80, 0);
    ipi(0x607);
    for (int i = 0; i < 1000000 && !online; i++)
        __asm__ volatile("pause");
    if (online)
        vga_print("CPU 1 online (checksum worker)\n");
}
void checksum(const char *file) {
    if (pending) {
        vga_print("CPU busy\n");
        return;
    }
    int n = file_read(file, input, sizeof input);
    if (n < 0) {
        vga_print("File unavailable\n");
        return;
    }
    length = n;
    if (online) {
        __asm__ volatile("" ::: "memory");
        pending = 1;
        ipi(0xf0);
        unsigned start = ticks;
        while (pending && ticks - start < 100)
            __asm__ volatile("hlt");
        if (pending) {
            vga_print("CPU timeout\n");
            return;
        }
        vga_print("CPU 1 FNV-1a ");
        print_hex(result);
    } else {
        vga_print("CPU 0 FNV-1a ");
        print_hex(hash());
    }
    vga_putchar('\n');
}

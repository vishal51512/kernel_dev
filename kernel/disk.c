#include "port.h"
#include "fs.h"

// QEMU uses a separate IDE slave. The v86 image embeds the volume on the master.
static int ready(int data) {
    for (unsigned i = 0; i < 1000000; i++) {
        unsigned s = inb(0x1f7);
        if (s & 128)
            continue;
        if (!s || (s & 0x21))
            return 0;
        if (!data || (s & 8))
            return 1;
    }
    return 0;
}
int sector(unsigned lba, void *buf, int write) {
    if (lba >= 8192)
        return 0;
#ifdef NOVA_VOLUME_LBA
    lba += NOVA_VOLUME_LBA;
    outb(0x1f6, 0xe0);
#else
    outb(0x1f6, 0xf0);
#endif
    for (int i = 0; i < 4; i++)
        inb(0x3f6);
    if (!ready(0))
        return 0;
    outb(0x1f2, 1);
    outb(0x1f3, lba);
    outb(0x1f4, lba >> 8);
    outb(0x1f5, 0);
    outb(0x1f7, write ? 0x30 : 0x20);
    if (!ready(1))
        return 0;
    uint16_t *p = buf;
    for (int i = 0; i < 256; i++) {
        if (write)
            outw(0x1f0, p[i]);
        else
            p[i] = inw(0x1f0);
    }
    if (!ready(0))
        return 0;
    if (write)
        outb(0x1f7, 0xe7);
    return ready(0);
}

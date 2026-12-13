#pragma once
#include "port.h"
static inline unsigned pci_read(unsigned slot, unsigned reg) {
    outl(0xcf8, 0x80000000 | (slot << 11) | reg);
    return inl(0xcfc);
}
static inline unsigned pci_find(unsigned id) {
    for (unsigned i = 1; i < 32; i++)
        if (pci_read(i, 0) == id)
            return i;
    return 0;
}

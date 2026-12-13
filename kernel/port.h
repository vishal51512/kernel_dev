#ifndef PORT_H
#define PORT_H

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outb(unsigned short port, unsigned char data) {
    __asm__ volatile("outb %0, %1" : : "a"(data), "Nd"(port));
}

static inline unsigned short inw(unsigned short p) {
    unsigned short v;
    __asm__ volatile("inw %1,%0" : "=a"(v) : "Nd"(p));
    return v;
}
static inline void outw(unsigned short p, unsigned short v) {
    __asm__ volatile("outw %0,%1" ::"a"(v), "Nd"(p));
}
static inline unsigned inl(unsigned short p) {
    unsigned v;
    __asm__ volatile("inl %1,%0" : "=a"(v) : "Nd"(p));
    return v;
}
static inline void outl(unsigned short p, unsigned v) {
    __asm__ volatile("outl %0,%1" ::"a"(v), "Nd"(p) : "memory");
}
#endif

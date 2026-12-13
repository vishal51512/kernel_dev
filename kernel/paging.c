#include "paging.h"
#include "task.h"
#include "vga.h"
#include "memory.h"

enum { PRESENT = 1, WRITE = 2, USER_ACCESS = 4, PAGE_COUNT = 1024 };
static uint32_t directory[1024] __attribute__((aligned(PAGE_SIZE)));
static uint32_t pages[PAGE_COUNT] __attribute__((aligned(PAGE_SIZE)));
static unsigned char available[PAGE_COUNT];

struct region {
    uint64_t start, length;
    uint32_t type;
} __attribute__((packed));

static void discover_ram(void) {
    const struct region *map = (const struct region *)0x5004;
    uint32_t count = *(const uint32_t *)0x5000;
    // Reserve low memory for BIOS data, devices, kernel and bootstrap stack.
    for (unsigned i = 0x100000 / PAGE_SIZE; i < PAGE_COUNT; i++) {
        uint32_t base = i * PAGE_SIZE;
        for (uint32_t j = 0; j < count; j++) {
            uint64_t start = map[j].start, end = start + map[j].length;
            if (start >= base + PAGE_SIZE || end <= base)
                continue;
            if (map[j].type != 1) {
                available[i] = 0;
                break;
            }
            if (start <= base && end >= base + PAGE_SIZE)
                available[i] = 1;
        }
    }
}

// Boot-only contiguous allocator. These reservations last for the entire boot.
void *reserve_pages(unsigned count) {
    unsigned run = 0;
    for (unsigned i = 0; i < PAGE_COUNT; i++) {
        run = available[i] ? run + 1 : 0;
        if (run && run == count) {
            unsigned first = i + 1 - count;
            memset(available + first, 0, count);
            void *base = (void *)(first * PAGE_SIZE);
            memset(base, 0, count * PAGE_SIZE);
            return base;
        }
    }
    vga_print("PANIC insufficient contiguous E820 RAM below 4 MiB\n");
    for (;;)
        __asm__ volatile("cli; hlt");
}

void guard_page(void *base) {
    pages[(uintptr_t)base / PAGE_SIZE] = 0;
    __asm__ volatile("invlpg (%0)" ::"r"(base) : "memory");
}

void paging_init(void) {
    discover_ram();
    // Identity map the low 4 MiB except page zero. Expose just two user pages.
    for (unsigned i = 1; i < PAGE_COUNT; i++)
        pages[i] = i * PAGE_SIZE | PRESENT | WRITE;
    unsigned code = (uintptr_t)user_start / PAGE_SIZE;
    pages[code] = code * PAGE_SIZE | PRESENT | USER_ACCESS;
    pages[(uintptr_t)user_stack / PAGE_SIZE] |= USER_ACCESS;
    directory[0] = (uint32_t)pages | PRESENT | WRITE | USER_ACCESS;
    __asm__ volatile("mov %0, %%cr3" ::"r"(directory) : "memory");
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80010000; // Enable paging and supervisor write protection
    __asm__ volatile("mov %0, %%cr0" ::"r"(cr0) : "memory");
}

uint32_t kernel_directory(void) { return (uintptr_t)directory; }
void map_device(uint32_t base) {
    unsigned index = base >> 22;
    if (index < 2 || directory[index])
        return;
    uint32_t *pt = reserve_pages(1);
    for (unsigned i = 0; i < 1024; i++)
        pt[i] = (index << 22) | (i << 12) | 19;
    directory[index] = (uintptr_t)pt | 3;
}
// Private code at 4 MiB and a stack below 8 MiB. Kernel aliases are supervisor only.
uint32_t space_init(void **code, void **stack) {
    uint32_t *dir = reserve_pages(1), *pt = reserve_pages(1);
    for (int i = 0; i < 1024; i++)
        dir[i] = directory[i];
    dir[0] &= ~USER_ACCESS;
    dir[1] = (uintptr_t)pt | 7;
    *code = reserve_pages(1);
    *stack = reserve_pages(1);
    pt[0] = (uintptr_t)*code | 5;
    pt[1023] = (uintptr_t)*stack | 7;
    return (uintptr_t)dir;
}

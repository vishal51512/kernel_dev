#include "gui.h"
#include "shell.h"
#include "vga.h"
#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "task.h"
#include "paging.h"
#include "heap.h"
#include "tss.h"
#include "gdt.h"

static void check_heap(void) {
    size_t capacity = heap_available();
    void *a = kmalloc(17), *b = kmalloc(128);
    int ok = a && b && a != b && !((uintptr_t)a & 7) &&
             !kmalloc(0) && !kmalloc(UINT32_MAX) && !kmalloc(capacity);
    kfree(a);
    kfree(b);
    void *whole = kmalloc(capacity);
    if (!ok || whole != a || kmalloc(1)) {
        vga_print("PANIC heap check failed\n");
        for (;;) __asm__ volatile ("hlt");
    }
    kfree(whole);
}

void kernel_main(void) {
    serial_init();
    vga_clear();
    vga_print("NovaAI OS  /  i386\n");
    gdt_init();
    tss_init();
    idt_init();
    pic_remap();
    timer_init(100);
    paging_init();
    smp_init();
    graphics_init();
    task_init();
    heap_init();
    check_heap();
    vga_print("Paging and heap checks passed\nStarting tasks: ");
    for (;;) __asm__ volatile ("sti; hlt");
}

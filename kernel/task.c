#include "fs.h"
#include "shell.h"
#include "vga.h"
#include "memory.h"
#include "task.h"
#include "paging.h"
#include "tss.h"

task_t tasks[TASK_COUNT];
unsigned char user_stack[4096] __attribute__((aligned(4096)));

static void *code[TASK_COUNT], *stack_page[TASK_COUNT];
void task_init(void) {
    void (*entries[])(void) = {console_task, worker_task, user_start};
    for (int i = 0; i < TASK_COUNT; i++) {
        unsigned char *stack = reserve_pages(3);
        guard_page(stack);
        unsigned char *top = stack + 3 * PAGE_SIZE;
        tasks[i].top = (uintptr_t)top;
        tasks[i].weight = 1;
        if (i >= FIRST_APP) {
            tasks[i].cr3 = space_init(&code[i], &stack_page[i]);
            continue;
        }
        tasks[i].cr3 = kernel_directory();
        tasks[i].active = 1;
        frame_t *frame = (frame_t *)(top - sizeof(frame_t));
        *frame = (frame_t){.eip = (uint32_t)entries[i],
                           .cs = i == USER ? 0x1b : 0x08,
                           .flags = 0x202,
                           .user_esp = (uint32_t)(user_stack + sizeof user_stack),
                           .user_ss = 0x23};
        tasks[i].frame = frame;
    }
}

typedef struct __attribute__((packed)) {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version, entry, phoff, shoff, flags;
    uint16_t size, phsize, count, shsize, sections, names;
} Elf;
typedef struct {
    uint32_t type, offset, va, pa, size, mem, flags, align;
} Segment;

// Accept the static, single RX segment i386 ABI used by apps/hello.asm.
static int spawn(const char *file) {
    char buf[513];
    int n = file_read(file, buf, sizeof buf);
    if (n < (int)(sizeof(Elf) + sizeof(Segment)))
        return 0;
    Elf e;
    copy(&e, buf, sizeof e);
    if (e.ident[0] != 127 || e.ident[1] != 'E' || e.ident[2] != 'L' || e.ident[3] != 'F' ||
        e.ident[4] != 1 || e.ident[5] != 1 || e.type != 2 || e.machine != 3 || e.count != 1 ||
        e.phsize != sizeof(Segment) || e.phoff > n - sizeof(Segment))
        return 0;
    Segment p;
    copy(&p, buf + e.phoff, sizeof p);
    if (p.type != 1 || p.va != 0x400000 || p.flags != 5 || p.mem > 4096 || p.size > p.mem ||
        p.offset > (unsigned)n || p.size > (unsigned)n - p.offset || e.entry - p.va >= p.size)
        return 0;
    for (unsigned i = FIRST_APP; i < TASK_COUNT; i++) {
        task_t *t = &tasks[i];
        if (t->active)
            continue;
        memset(code[i], 0, 4096);
        memset(stack_page[i], 0, 4096);
        copy(code[i], buf + p.offset, p.size);
        t->frame = (frame_t *)(t->top - sizeof(frame_t));
        *t->frame = (frame_t){
            .eip = e.entry, .cs = 27, .flags = 0x202, .user_esp = 0x800000, .user_ss = 35};
        t->runs = t->mail = 0;
        t->weight = 1;
        __asm__ volatile("" ::: "memory");
        t->active = 1;
        return i;
    }
    return 0;
}
int process_command(const char *op, const char *arg, const char *value) {
    if (equal(op, "run")) {
        int pid = spawn(arg);
        if (pid) {
            vga_print("Started PID ");
            decimal(pid);
            vga_putchar('\n');
        } else
            vga_print("ELF unavailable, invalid or no free slots\n");
    } else if (equal(op, "ps")) {
        vga_print("PID  weight  dispatches\n");
        for (unsigned i = 0; i < TASK_COUNT; i++)
            if (tasks[i].active) {
                decimal(i);
                vga_print("    ");
                decimal(tasks[i].weight);
                vga_print("       ");
                decimal(tasks[i].runs);
                vga_putchar('\n');
            }
    } else {
        if (!equal(op, "kill") && !equal(op, "nice") && !equal(op, "send"))
            return 0;
        unsigned id = number(arg), weight = number(value);
        if (id < FIRST_APP || id >= TASK_COUNT || !tasks[id].active)
            vga_print("No such application\n");
        else if (equal(op, "kill"))
            tasks[id].active = 0;
        else if (equal(op, "nice") && weight >= 1 && weight <= 5)
            tasks[id].weight = weight;
        else if (equal(op, "send") && *value && !value[1] && !tasks[id].mail)
            tasks[id].mail = *value;
        else
            vga_print("Use weight 1-5 or one mailbox character\n");
    }
    return 1;
}

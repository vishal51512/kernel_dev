#include "task.h"
#include "paging.h"
#include "tss.h"

task_t tasks[TASK_COUNT];
unsigned char user_stack[4096] __attribute__((aligned(4096)));

void task_init(void) {
    void (*entries[])(void) = {console_task, worker_task, user_start};
    for (int i = 0; i < TASK_COUNT; i++) {
        unsigned char *stack = reserve_pages(3);
        guard_page(stack);
        unsigned char *top = stack + 3 * PAGE_SIZE;
        if (i == USER) tss_set_stack((uintptr_t)top);
        frame_t *frame = (frame_t *)(top - sizeof(frame_t));
        *frame = (frame_t){
            .eip = (uint32_t)entries[i],
            .cs = i == USER ? 0x1b : 0x08,
            .flags = 0x202,
            .user_esp = (uint32_t)(user_stack + sizeof user_stack),
            .user_ss = 0x23
        };
        tasks[i].frame = frame;
    }
}

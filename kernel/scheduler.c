#include "scheduler.h"
#include "tss.h"

unsigned current = TASK_COUNT;
frame_t *scheduler_tick(frame_t *frame) {
    static unsigned remaining;
    if (current < TASK_COUNT)
        tasks[current].frame = frame;
    if (current == TASK_COUNT || !remaining || !tasks[current].active) {
        if (current == TASK_COUNT)
            current = TASK_COUNT - 1;
        do
            current = (current + 1) % TASK_COUNT;
        while (!tasks[current].active);
        remaining = tasks[current].weight;
    }
    remaining--;
    task_t *t = &tasks[current];
    t->runs++;
    tss_set_stack(t->top);
    __asm__ volatile("mov %0,%%cr3" ::"r"(t->cr3) : "memory");
    return t->frame;
}

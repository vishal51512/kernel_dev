#include "scheduler.h"

frame_t *scheduler_tick(frame_t *frame) {
    // Discard the bootstrap context on the first tick.
    static unsigned current = TASK_COUNT;
    if (current < TASK_COUNT)
        tasks[current].frame = frame;
    current = (current == TASK_COUNT) ? CONSOLE : (current + 1) % TASK_COUNT;
    tasks[current].runs++;
    return tasks[current].frame;
}

#ifndef TASK_H
#define TASK_H
#include <stdint.h>

// Stack order after PUSHAD in the timer interrupt.
typedef struct {
    uint32_t edi, esi, ebp, saved_esp, ebx, edx, ecx, eax;
    uint32_t eip, cs, flags;
    // CPU adds these only on a privilege change.
    uint32_t user_esp, user_ss;
} frame_t;

enum { CONSOLE, WORKER, USER, FIRST_APP, TASK_COUNT = 7 };
typedef struct {
    frame_t *frame;
    volatile uint32_t runs;
    uint32_t top, cr3;
    volatile unsigned active, weight, mail;
} task_t;
extern task_t tasks[TASK_COUNT];
extern unsigned char user_stack[4096];
extern unsigned current;
int process_command(const char *op, const char *arg, const char *value);
void task_init(void);
void console_task(void);
void worker_task(void);
void user_start(void);
#endif

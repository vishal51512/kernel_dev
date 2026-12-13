#include "shell.h"
#include "vga.h"
#include "fs.h"
#include "heap.h"
#include "task.h"
#include "model.h"

void monitor(void) {
    unsigned live = 0;
    for (int i = 0; i < TASK_COUNT; i++)
        live += tasks[i].active;
    vga_print("Uptime seconds: ");
    decimal(ticks / 100);
    vga_print("  Live tasks: ");
    decimal(live);
    vga_print("  Free heap: ");
    decimal(heap_available());
    vga_putchar('\n');
}
void ask(char *text) {
    int scores[CLASSES] = {0};
    for (char *p = text; *p; p++) {
        if (*p >= 'A' && *p <= 'Z')
            *p += 32;
        if (*p < 'a' || *p > 'z')
            *p = ' ';
    }
    while (*text) {
        char *token = word(&text);
        for (unsigned i = 0; i < sizeof model / sizeof model[0]; i++)
            if (equal(token, model[i].token)) {
                for (int j = 0; j < CLASSES; j++)
                    scores[j] += model[i].weight[j];
            }
    }
    int best = 0, second = 0;
    for (int i = 1; i < CLASSES; i++) {
        if (scores[i] > scores[best]) {
            second = scores[best];
            best = i;
        } else if (scores[i] > second)
            second = scores[i];
    }
    if (scores[best] - second < 6) {
        vga_print("Unsure. Ask about files, memory, tasks or system status.\n");
        return;
    }
    const char *intent = intents[best];
    if (equal(intent, "disk"))
        vga_print("Check ls and cd /. Use 8.3 names and files up to 64 KiB. Check data.img.\n");
    else if (equal(intent, "link"))
        vga_print("Run net then ping. If the gateway replies, check DNS separately.\n");
    else if (equal(intent, "fault"))
        vga_print("Check the serial log. Vector 14 reports CR2. Resolve EIP with addr2line -e "
                  "build/kernel.elf.\n");
    else {
        // Only the six read-only intents above can be executed.
        char action[16];
        int i = 0;
        do
            action[i] = intent[i];
        while (intent[i++]);
        vga_print("Nova > ");
        vga_print(action);
        vga_putchar('\n');
        command(action);
    }
}
static int distance(const char *a, const char *b) {
    int row[16], m = 0;
    do
        row[m] = m;
    while (b[m++]);
    for (int i = 0; a[i]; i++) {
        int last = row[0]++;
        for (int j = 1; j < m; j++) {
            int d = last + (a[i] != b[j - 1]);
            last = row[j];
            if (d > last + 1)
                d = last + 1;
            if (d > row[j - 1] + 1)
                d = row[j - 1] + 1;
            row[j] = d;
        }
    }
    return row[m - 1];
}
void suggest(const char *s) {
    const char *choices[] = {"help",    "tasks", "mem",   "clear", "about",   "date",    "history",
                             "ls",      "cd",    "mkdir", "touch", "write", "append",   "cat",     "edit",
                             "desktop", "calc",  "run",   "ps",    "send",    "nice",    "net",
                             "ping",    "dns",   "http",  "ask",   "monitor", "checksum"};
    int min = 3;
    const char *best = 0;
    for (unsigned i = 0; i < sizeof choices / sizeof choices[0]; i++) {
        int d = distance(s, choices[i]);
        if (d < min) {
            best = choices[i];
            min = d;
        }
    }
    if (best) {
        vga_print("Did you mean ");
        vga_print(best);
        vga_print("?\n");
    }
}

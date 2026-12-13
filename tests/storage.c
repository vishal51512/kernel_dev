// Run the kernel VFS against an isolated block device with injected write failures.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fs.h"
#include "task.h"

task_t tasks[TASK_COUNT];
volatile unsigned ticks;
size_t heap_available(void) { return 0; }
int equal(const char *a, const char *b) { return !strcmp(a, b); }

static unsigned char disk[8192 * 512];
static unsigned fail_lba;
int sector(unsigned lba, void *buf, int write) {
    assert(lba < 8192);
    if (write && lba == fail_lba) {
        fail_lba = 0;
        return 0;
    }
    if (write)
        memcpy(disk + lba * 512, buf, 512);
    else
        memcpy(buf, disk + lba * 512, 512);
    return 1;
}
static void set_link(unsigned id, unsigned next) {
    for (unsigned i = 1; i <= 33; i += 32) {
        disk[512 * i + id * 2] = next;
        disk[512 * i + id * 2 + 1] = next >> 8;
    }
}
static void mirrors(void) {
    assert(!memcmp(disk + 512, disk + 33 * 512, 32 * 512));
}

int main(void) {
    assert(fread(disk, 1, sizeof disk, stdin) == sizeof disk);
    assert(mount());
    static char data[FILE_LIMIT + 2], out[FILE_LIMIT + 1];
    for (int i = 0; i <= FILE_LIMIT; i++)
        data[i] = 'A' + i % 23;
    // Leave only odd clusters free, crossing the first FAT sector boundary.
    for (int i = 4; i < 8113; i += 2)
        set_link(i, 0xffff);
    int lengths[] = {0, 511, 512, 513, 1024, FILE_LIMIT};
    for (unsigned i = 0; i < sizeof lengths / sizeof lengths[0]; i++) {
        int n = lengths[i];
        char saved = data[n];
        data[n] = 0;
        assert(file_write("big.txt", data, 0));
        assert(file_read("big.txt", out, n) == -1);
        assert(file_read("big.txt", out, n + 1) == n);
        assert(!memcmp(data, out, n + 1));
        mirrors();
        assert(file_remove("big.txt"));
        data[n] = saved;
    }
    for (int i = 3; i < 8113; i += 2)
        assert(!disk[512 + 2 * i] && !disk[513 + 2 * i]);
    assert(!file_write("big.txt", data, 0));
    assert(file_write("old.txt", "keep", 0));
    data[1025] = 0;
    unsigned failures[] = {86, 33, 65}; // second data block, FAT mirror, directory
    for (unsigned i = 0; i < sizeof failures / sizeof failures[0]; i++) {
        fail_lba = failures[i];
        assert(!file_write("old.txt", data, 0) && !fail_lba);
        assert(file_read("old.txt", out, sizeof out) == 4 && !strcmp(out, "keep"));
        mirrors();
    }
    for (int i = 5; i < 8113; i++)
        set_link(i, 0xffff);
    assert(!file_write("old.txt", data, 0));
    assert(file_read("old.txt", out, sizeof out) == 4 && !strcmp(out, "keep"));
    set_link(3, 3);
    assert(file_read("old.txt", out, sizeof out) == -1);
    assert(!file_remove("old.txt"));
    set_link(3, 0xfff7);
    assert(!file_write("old.txt", "replace", 0));
    mirrors();
    puts("PASS: fragmented FAT16, bounds, failed writes, full disk and invalid chains");
    return 0;
    return 0;
}

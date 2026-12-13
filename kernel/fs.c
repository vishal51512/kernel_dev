#include "fs.h"
#include "memory.h"
#include "heap.h"
#include "task.h"
#include "shell.h"

// Fixed geometry shared with tools/volume.py. One cluster per object.
typedef struct __attribute__((packed)) {
    char name[11];
    uint8_t attr, reserved[14];
    uint16_t cluster;
    uint32_t size;
} Entry;
static Entry entries[16];
static uint16_t fat[256], cwd;
static unsigned table, slot;
static int mounted;
void copy(void *dst, const void *src, unsigned n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n--)
        *d++ = *s++;
}
static int same(const char *a, const char *b, int n) {
    while (n--)
        if (*a++ != *b++)
            return 0;
    return 1;
}
int mount(void) {
    static const char header[] = "NOVAOS  \0\2\1\1\0\2\0\1\0\40\370\40\0";
    char buf[512];
    return mounted = sector(0, buf, 0) && same(buf + 3, header, sizeof(header) - 1) &&
                     same(buf + 54, "FAT16   ", 8);
}
static int valid(unsigned c) { return c >= 2 && c < 8113; }
static int format(const char *s, char *name) {
    memset(name, ' ', 11);
    int i = 0;
    if (!*s || *s == '.')
        return 0;
    for (; *s; s++) {
        char c = *s;
        if (c == '.' && i <= 8 && s[1] && s[1] != '.') {
            i = 8;
            continue;
        }
        if (i == 11 || (i == 8 && s[-1] != '.'))
            return 0;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (!(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') && c != '-' && c != '_')
            return 0;
        name[i++] = c;
    }
    return 1;
}
static int scan(const char *key, void (*show)(const char *)) {
    if (!mounted)
        return -1;
    unsigned free_table = 0, free_index = 0;
    for (unsigned i = 0; i < (cwd ? 1 : 16); i++) {
        table = cwd ? 79u + cwd : 65 + i;
        if (!sector(table, entries, 0))
            return -1;
        for (slot = 0; slot < 16; slot++) {
            Entry *e = entries + slot;
            if (!e->name[0] || (uint8_t)e->name[0] == 0xe5) {
                if (!free_table) {
                    free_table = table;
                    free_index = slot;
                }
                continue;
            }
            if (e->attr & 8)
                continue;
            if (key && same(e->name, key, 11))
                return 1;
            if (show && e->name[0] != '.') {
                char str[15];
                unsigned n = 0;
                for (int j = 0; j < 11; j++)
                    if (e->name[j] != ' ') {
                        if (j == 8)
                            str[n++] = '.';
                        str[n++] = e->name[j];
                    }
                if (e->attr & 16)
                    str[n++] = '/';
                str[n] = 0;
                show(str);
            }
        }
    }
    table = free_table;
    slot = free_index;
    return table && sector(table, entries, 0) ? 0 : -1;
}
void list(void (*show)(const char *)) { scan(0, show); }
static int lookup(const char *s, char *key) { return format(s, key) ? scan(key, 0) : -1; }
int change_dir(const char *s) {
    char key[11];
    if (equal(s, "/")) {
        cwd = 0;
        return mounted;
    }
    if (equal(s, "..")) {
        if (!cwd)
            return mounted;
        copy(key, "..         ", 11);
        if (scan(key, 0) != 1)
            return 0;
    } else if (lookup(s, key) != 1)
        return 0;
    Entry e = entries[slot];
    if (!(e.attr & 16) || (e.cluster && !valid(e.cluster)))
        return 0;
    cwd = e.cluster;
    return 1;
}
static int fat_read(const char *s, char *out) {
    char key[11];
    if (lookup(s, key) != 1)
        return -1;
    Entry e = entries[slot];
    if ((e.attr & 16) || !valid(e.cluster) || e.size > 512 || !sector(79 + e.cluster, out, 0))
        return -1;
    out[e.size] = 0;
    return e.size;
}
static int mark(unsigned c, unsigned value) {
    unsigned lba = 1 + c / 256;
    if (!sector(lba, fat, 0))
        return 0;
    fat[c % 256] = value;
    return sector(lba, fat, 1) && sector(lba + 32, fat, 1);
}
static int allocate(void) {
    for (unsigned i = 0; i < 32; i++) {
        if (!sector(1 + i, fat, 0))
            return 0;
        for (unsigned j = 0; j < 256; j++) {
            unsigned c = 256 * i + j;
            if (valid(c) && !fat[j])
                return mark(c, 0xffff) ? c : 0;
        }
    }
    return 0;
}
// NULL data means touch. Publish the new entry before releasing old storage.
static int fat_write(const char *s, const char *data, int dir) {
    char key[11];
    int found = lookup(s, key);
    if (found < 0)
        return 0;
    Entry *e = entries + slot;
    if (found && (dir || (e->attr & 17) || !valid(e->cluster)))
        return 0;
    if (found && !data)
        return 1;
    unsigned old = found ? e->cluster : 0, n = 0;
    if (data)
        while (data[n])
            if (++n > 512)
                return 0;
    unsigned c = allocate();
    if (!c)
        return 0;
    Entry buf[16] = {0};
    if (dir) {
        copy(buf[0].name, ".          ", 11);
        buf[0].cluster = c;
        copy(buf[1].name, "..         ", 11);
        buf[1].cluster = cwd;
        buf[0].attr = buf[1].attr = 16;
    } else if (n)
        copy(buf, data, n);
    if (!sector(79 + c, buf, 1)) {
        mark(c, 0);
        return 0;
    }
    *e = (Entry){.cluster = c, .size = n, .attr = dir ? 16 : 32};
    copy(e->name, key, 11);
    return sector(table, entries, 1) && (!old || mark(old, 0));
}
static int fat_remove(const char *s) {
    char key[11];
    if (lookup(s, key) != 1)
        return 0;
    Entry *e = entries + slot;
    if ((e->attr & 1) || !valid(e->cluster))
        return 0;
    if (e->attr & 16) {
        Entry buf[16];
        if (!sector(79 + e->cluster, buf, 0))
            return 0;
        for (int i = 2; i < 16; i++)
            if (buf[i].name[0] && (uint8_t)buf[i].name[0] != 0xe5)
                return 0;
    }
    e->name[0] = (char)0xe5;
    return sector(table, entries, 1) && mark(e->cluster, 0);
}

// VFS paths are either absolute virtual paths or a short FAT name in cwd.
static int proc_read(const char *name, char *out) {
    unsigned value = 0;
    if (equal(name, "mem"))
        value = heap_available();
    else if (equal(name, "uptime"))
        value = ticks / 100;
    else if (equal(name, "tasks")) {
        for (int i = 0; i < TASK_COUNT; i++)
            value += tasks[i].active;
    } else
        return -1;
    char reverse[10];
    int n = 0;
    do {
        reverse[n++] = '0' + value % 10;
        value /= 10;
    } while (value);
    for (int i = 0; i < n; i++)
        out[i] = reverse[n - i - 1];
    out[n] = 0;
    return n;
}
typedef struct {
    const char *prefix;
    int (*read)(const char *, char *);
    int (*write)(const char *, const char *, int);
    int (*remove)(const char *);
} Volume;
static const Volume volumes[] = {{"/proc/", proc_read, 0, 0},
                                 {"", fat_read, fat_write, fat_remove}};
static const Volume *resolve_path(const char **name) {
    for (unsigned i = 0;; i++) {
        const char *p = volumes[i].prefix, *s = *name;
        while (*p && *p == *s) {
            p++;
            s++;
        }
        if (!*p) {
            *name = s;
            return volumes + i;
        }
    }
}
int file_read(const char *name, char *out) {
    const Volume *v = resolve_path(&name);
    return v->read(name, out);
}
int file_write(const char *name, const char *data, int dir) {
    const Volume *v = resolve_path(&name);
    return v->write && v->write(name, data, dir);
}
int file_remove(const char *name) {
    const Volume *v = resolve_path(&name);
    return v->remove && v->remove(name);
}

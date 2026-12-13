#pragma once
#include <stdint.h>
int sector(unsigned lba, void *buf, int write);
int mount(void);
#define FILE_LIMIT 65536
int file_read(const char *name, char *out, unsigned capacity);
int file_write(const char *name, const char *data, int dir);
int file_remove(const char *name);
int change_dir(const char *name);
void list(void (*show)(const char *));
int equal(const char *a, const char *b);
void decimal(uint32_t n);
void copy(void *dst, const void *src, unsigned n);

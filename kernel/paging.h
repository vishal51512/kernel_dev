#ifndef PAGING_H
#define PAGING_H
#include <stdint.h>
#define PAGE_SIZE 4096u
void paging_init(void);
void *reserve_pages(unsigned count);
void guard_page(void *base);
#endif

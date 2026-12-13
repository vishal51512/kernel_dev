#ifndef PAGING_H
#define PAGING_H
#include <stdint.h>
#define PAGE_SIZE 4096u
uint32_t space_init(void **code, void **stack);
uint32_t kernel_directory(void);
void map_device(uint32_t base);
void paging_init(void);
void *reserve_pages(unsigned count);
void guard_page(void *base);
#endif

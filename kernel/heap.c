#include "heap.h"

#include "paging.h"
#define HEAP_SIZE 0x100000u
typedef struct block {
    size_t size;
    struct block *next;
} block_t;
static block_t *free_list;

void heap_init(void) {
    free_list = reserve_pages(HEAP_SIZE / PAGE_SIZE);
    *free_list = (block_t){HEAP_SIZE - sizeof(block_t), NULL};
}

void *kmalloc(size_t size) {
    if (!size || size > HEAP_SIZE - sizeof(block_t)) return NULL;
    size = (size + 7) & ~7u;
    for (block_t **link = &free_list; *link; link = &(*link)->next) {
        block_t *b = *link;
        if (b->size < size) continue;
        if (b->size >= size + sizeof(block_t) + 8) {
            block_t *rest = (block_t *)((uintptr_t)(b + 1) + size);
            *rest = (block_t){b->size - size - sizeof(block_t), b->next};
            *link = rest;
            b->size = size;
        } else {
            *link = b->next;
        }
        return b + 1;
    }
    return NULL;
}

static void merge_next(block_t *b) {
    if (b->next && (uintptr_t)(b + 1) + b->size == (uintptr_t)b->next) {
        b->size += sizeof(block_t) + b->next->size;
        b->next = b->next->next;
    }
}

// Caller must own the allocation. Only the console task uses the heap after boot.
void kfree(void *ptr) {
    if (!ptr) return;
    block_t *b = (block_t *)ptr - 1;
    block_t **link = &free_list, *prev = NULL;
    while (*link && (uintptr_t)*link < (uintptr_t)b) {
        prev = *link;
        link = &prev->next;
    }
    b->next = *link;
    *link = b;
    merge_next(b);
    if (prev) merge_next(prev);
}

size_t heap_available(void) {
    size_t bytes = 0;
    for (block_t *b = free_list; b; b = b->next) bytes += b->size;
    return bytes;
}

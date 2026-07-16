/*
 * kernel/heap.c — a tiny free-list allocator: malloc() and free().
 *
 * The heap is one fixed array. It starts as a single big free block; malloc()
 * carves pieces off (first-fit, splitting when there's room to spare), and
 * free() returns a piece and coalesces it with physically adjacent free
 * neighbours so the space can serve larger requests later. The free list is
 * shared state, so malloc/free do their work inside a critical section (the
 * irq_save/irq_restore from Chapter 13).
 */
#include "heap.h"
#include "sync.h"
#include <stdint.h>

#define HEAP_SIZE 4096u

typedef struct block {
    size_t        size;   /* payload bytes in this block (not counting the header) */
    struct block *next;   /* next block in the free list */
} block_t;

#define HDR sizeof(block_t)

static uint8_t  heap[HEAP_SIZE] __attribute__((aligned(16)));
static block_t *free_list;

void heap_init(void)
{
    free_list = (block_t *)heap;
    free_list->size = HEAP_SIZE - HDR;   /* one block spanning the whole heap */
    free_list->next = NULL;
}

void *malloc(size_t n)
{
    n = (n + 15u) & ~(size_t)15u;                    /* round up to keep alignment */
    uint32_t f = irq_save();

    block_t *prev = NULL, *b = free_list;
    while (b) {
        if (b->size >= n) {                          /* first block that fits */
            if (b->size >= n + HDR + 16u) {          /* room to split off a new free block */
                block_t *rest = (block_t *)((uint8_t *)b + HDR + n);
                rest->size = b->size - n - HDR;
                rest->next = b->next;
                b->size = n;
                if (prev) prev->next = rest; else free_list = rest;
            } else {                                  /* just take the whole block */
                if (prev) prev->next = b->next; else free_list = b->next;
            }
            irq_restore(f);
            return (uint8_t *)b + HDR;
        }
        prev = b;
        b = b->next;
    }

    irq_restore(f);
    return NULL;                                       /* out of memory */
}

void free(void *p)
{
    if (!p) return;
    block_t *b = (block_t *)((uint8_t *)p - HDR);
    uint32_t f = irq_save();

    /* insert b into the free list, keeping it sorted by address */
    block_t *prev = NULL, *c = free_list;
    while (c && c < b) { prev = c; c = c->next; }
    b->next = c;
    if (prev) prev->next = b; else free_list = b;

    /* merge with the next block if it sits right after b */
    if (b->next && (uint8_t *)b + HDR + b->size == (uint8_t *)b->next) {
        b->size += HDR + b->next->size;
        b->next = b->next->next;
    }
    /* merge with the previous block if b sits right after it */
    if (prev && (uint8_t *)prev + HDR + prev->size == (uint8_t *)b) {
        prev->size += HDR + b->size;
        prev->next = b->next;
    }

    irq_restore(f);
}

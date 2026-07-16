#ifndef EMBER_HEAP_H
#define EMBER_HEAP_H
#include <stddef.h>

void  heap_init(void);          /* set up the heap as one big free block */
void *malloc(size_t n);         /* hand out n bytes (or NULL if none left) */
void  free(void *p);            /* give a block back, coalescing neighbours */

#endif /* EMBER_HEAP_H */

#ifndef EMBER_SYNC_H
#define EMBER_SYNC_H
#include <stdint.h>

/* --- critical section: briefly turn interrupts off --- */
uint32_t irq_save(void);           /* disable interrupts, return the previous state */
void     irq_restore(uint32_t f);  /* restore the previous interrupt state          */

/* --- counting semaphore --- */
struct sem { volatile int count; };
void sem_init(struct sem *s, int initial);
void sem_wait(struct sem *s);      /* wait until count > 0, then take one */
void sem_post(struct sem *s);      /* give one back, wake a waiter        */

/* --- mutex (a binary semaphore) --- */
struct mutex { struct sem s; };
void mutex_init(struct mutex *m);
void mutex_lock(struct mutex *m);
void mutex_unlock(struct mutex *m);

/* --- bounded message queue (ring buffer of uint32_t) --- */
#define QUEUE_CAP 8
struct queue {
    uint32_t     buf[QUEUE_CAP];
    int          head, tail;
    struct sem   items;   /* number of filled slots */
    struct sem   space;   /* number of empty slots  */
    struct mutex lock;
};
void     queue_init(struct queue *q);
void     queue_send(struct queue *q, uint32_t v);
uint32_t queue_recv(struct queue *q);

#endif /* EMBER_SYNC_H */

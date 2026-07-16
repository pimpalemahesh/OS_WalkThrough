/*
 * kernel/sync.c — synchronization primitives.
 *
 * Everything here rests on one idea: a critical section (interrupts off) makes a
 * short sequence of steps atomic — nothing can run in the middle of it. On top
 * of that we build a counting semaphore that *blocks* a thread when it must
 * wait, a mutex (a binary semaphore), and a bounded queue for producer/consumer
 * hand-off.
 *
 * Why blocking is race-free: sem_wait checks the count and, if it must sleep,
 * blocks — all with interrupts off. Because sem_post also runs with interrupts
 * off, a post can never slip in between "I saw count == 0" and "I went to sleep."
 * (And a thread that sleeps inside a critical section resumes inside it, because
 * schedule() is always entered with interrupts off.)
 */
#include "sync.h"
#include "thread.h"
#include "riscv.h"

#define MIE (1u << 3)   /* mstatus.MIE — the global interrupt-enable bit */

uint32_t irq_save(void)
{
    uint32_t prev = READ_CSR(mstatus) & MIE;   /* remember whether they were on */
    CLEAR_CSR(mstatus, MIE);                    /* turn them off                 */
    return prev;
}

void irq_restore(uint32_t f)
{
    if (f)
        SET_CSR(mstatus, MIE);                  /* only turn back on if they were */
}

void sem_init(struct sem *s, int initial)
{
    s->count = initial;
}

void sem_wait(struct sem *s)
{
    uint32_t f = irq_save();
    while (s->count == 0)
        thread_block(s);      /* sleep until sem_post(s) wakes us, then re-check */
    s->count--;
    irq_restore(f);
}

void sem_post(struct sem *s)
{
    uint32_t f = irq_save();
    s->count++;
    thread_wake_one(s);       /* a waiter (if any) becomes runnable */
    irq_restore(f);
}

void mutex_init(struct mutex *m)   { sem_init(&m->s, 1); }
void mutex_lock(struct mutex *m)   { sem_wait(&m->s); }
void mutex_unlock(struct mutex *m) { sem_post(&m->s); }

void queue_init(struct queue *q)
{
    q->head = q->tail = 0;
    sem_init(&q->items, 0);          /* starts empty: 0 filled slots     */
    sem_init(&q->space, QUEUE_CAP);  /* starts with QUEUE_CAP free slots */
    mutex_init(&q->lock);
}

void queue_send(struct queue *q, uint32_t v)
{
    sem_wait(&q->space);             /* wait for an empty slot */
    mutex_lock(&q->lock);
    q->buf[q->tail] = v;
    q->tail = (q->tail + 1) % QUEUE_CAP;
    mutex_unlock(&q->lock);
    sem_post(&q->items);             /* announce a filled slot */
}

uint32_t queue_recv(struct queue *q)
{
    sem_wait(&q->items);             /* wait for a filled slot */
    mutex_lock(&q->lock);
    uint32_t v = q->buf[q->head];
    q->head = (q->head + 1) % QUEUE_CAP;
    mutex_unlock(&q->lock);
    sem_post(&q->space);             /* announce an empty slot */
    return v;
}

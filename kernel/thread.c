/*
 * kernel/thread.c — preemptive threads + round-robin scheduler, now with
 * blocking. A thread is READY (runnable) or BLOCKED (waiting on something). The
 * scheduler only ever runs READY threads; the synchronization primitives in
 * sync.c put a thread to sleep and wake it via thread_block()/thread_wake_one().
 */
#include "thread.h"
#include "riscv.h"
#include <stdint.h>

/* Callee-saved registers handed from one thread to the next.
 * The byte offsets here MUST match arch/riscv32/switch.S. */
struct context {
    uint32_t ra;    /*  0 */
    uint32_t sp;    /*  4 */
    uint32_t s0;    /*  8 */
    uint32_t s1;    /* 12 */
    uint32_t s2;    /* 16 */
    uint32_t s3;    /* 20 */
    uint32_t s4;    /* 24 */
    uint32_t s5;    /* 28 */
    uint32_t s6;    /* 32 */
    uint32_t s7;    /* 36 */
    uint32_t s8;    /* 40 */
    uint32_t s9;    /* 44 */
    uint32_t s10;   /* 48 */
    uint32_t s11;   /* 52 */
};

extern void context_switch(struct context *old, struct context *new);
extern void thread_trampoline(void);   /* first-run entry: enables interrupts, jumps to s0 */

#define MAX_THREADS 4
#define STACK_BYTES 2048

enum { READY, BLOCKED };

struct thread {
    struct context ctx;
    int   state;        /* READY or BLOCKED                       */
    void *blocked_on;   /* which sync object we're waiting on      */
};

static struct thread  threads[MAX_THREADS];
static uint8_t        stacks[MAX_THREADS][STACK_BYTES] __attribute__((aligned(16)));
static int            n_threads;
static int            current;
static struct context main_ctx;   /* the boot flow is parked here; never resumed */

void thread_create(void (*entry)(void))
{
    if (n_threads >= MAX_THREADS)
        return;
    struct thread *t = &threads[n_threads];

    uint32_t top = (uint32_t)&stacks[n_threads][STACK_BYTES];
    top &= ~15u;                       /* keep sp 16-byte aligned (RISC-V ABI) */

    t->ctx.ra = (uint32_t)thread_trampoline;
    t->ctx.s0 = (uint32_t)entry;
    t->ctx.sp = top;
    t->state = READY;
    t->blocked_on = 0;

    n_threads++;
}

/* Switch to the next READY thread, round-robin. Always called with interrupts
 * OFF — either inside the timer trap, or from a critical section. */
void schedule(void)
{
    int prev = current;
    for (;;) {
        int n = prev;
        for (int i = 0; i < n_threads; i++) {
            n = (n + 1) % n_threads;
            if (threads[n].state == READY) {
                if (n != prev) {
                    current = n;
                    context_switch(&threads[prev].ctx, &threads[current].ctx);
                }
                return;
            }
        }
        /* Nothing runnable (everyone is blocked): wait for an interrupt, re-scan. */
        __asm__ volatile("wfi");
    }
}

/* Mark the current thread BLOCKED on `chan` and give up the CPU. Returns once a
 * thread_wake_one(chan) has made us READY again and we're rescheduled. */
void thread_block(void *chan)
{
    threads[current].blocked_on = chan;
    threads[current].state = BLOCKED;
    schedule();
}

/* Make one thread that is blocked on `chan` runnable again. */
void thread_wake_one(void *chan)
{
    for (int i = 0; i < n_threads; i++) {
        if (threads[i].state == BLOCKED && threads[i].blocked_on == chan) {
            threads[i].state = READY;
            threads[i].blocked_on = 0;
            return;
        }
    }
}

/* Voluntarily give up the CPU. Turn interrupts off so the switch can't be cut
 * in half by a tick, then back on once this thread is running again. */
void yield(void)
{
    CLEAR_CSR(mstatus, 1u << 3);
    schedule();
    SET_CSR(mstatus, 1u << 3);
}

/* Leave the boot flow and start running thread 0. Never returns. */
void scheduler_start(void)
{
    current = 0;
    context_switch(&main_ctx, &threads[0].ctx);
}

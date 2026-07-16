#ifndef EMBER_THREAD_H
#define EMBER_THREAD_H

/* Create a cooperative thread that will run entry() on its own stack. */
void thread_create(void (*entry)(void));

/* Start the scheduler: begin running the first created thread. Never returns. */
void scheduler_start(void);

/* Voluntarily hand the CPU to the next thread (round-robin). */
void yield(void);

/* Switch to the next thread; called by the timer interrupt to preempt. */
void schedule(void);

/* Block the current thread on a wait channel until woken (used by sync.c). */
void thread_block(void *chan);

/* Make one thread that is blocked on `chan` runnable again. */
void thread_wake_one(void *chan);

#endif /* EMBER_THREAD_H */

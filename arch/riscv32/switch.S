/*
 * arch/riscv32/switch.S — cooperative context switch.
 *
 *   void context_switch(struct context *old, struct context *new);
 *       a0 = old : save the CURRENT callee-saved registers here
 *       a1 = new : restore the NEXT thread's registers from here
 *
 * A cooperative switch happens inside an ordinary C call (yield()), so the
 * compiler has already preserved the caller-saved registers across the call.
 * We only need to save/restore the callee-saved set: ra, sp, and s0-s11.
 * The byte offsets below MUST match `struct context` in kernel/thread.c.
 */
    .section .text
    .balign 4
    .global context_switch
    .type   context_switch, @function
context_switch:
    /* save the current context into *old (a0) */
    sw   ra,   0(a0)
    sw   sp,   4(a0)
    sw   s0,   8(a0)
    sw   s1,  12(a0)
    sw   s2,  16(a0)
    sw   s3,  20(a0)
    sw   s4,  24(a0)
    sw   s5,  28(a0)
    sw   s6,  32(a0)
    sw   s7,  36(a0)
    sw   s8,  40(a0)
    sw   s9,  44(a0)
    sw   s10, 48(a0)
    sw   s11, 52(a0)

    /* restore the next context from *new (a1) */
    lw   ra,   0(a1)
    lw   sp,   4(a1)
    lw   s0,   8(a1)
    lw   s1,  12(a1)
    lw   s2,  16(a1)
    lw   s3,  20(a1)
    lw   s4,  24(a1)
    lw   s5,  28(a1)
    lw   s6,  32(a1)
    lw   s7,  36(a1)
    lw   s8,  40(a1)
    lw   s9,  44(a1)
    lw   s10, 48(a1)
    lw   s11, 52(a1)

    ret                       /* jump to the restored ra (the next thread) */
    .size context_switch, . - context_switch

/*
 * thread_trampoline — the first-run entry point for a new thread.
 *
 * context_switch restored s0 = the thread's entry function and sp = its stack.
 * A new thread must start with interrupts ENABLED so the timer can preempt it,
 * but context_switch always runs with interrupts off — so we flip them on here,
 * then jump to the real entry. (Threads resumed after a preemption don't come
 * through here: their mret restores interrupts for them.)
 */
    .global thread_trampoline
    .type   thread_trampoline, @function
thread_trampoline:
    csrw  mepc, s0           /* mret target = the thread's entry (stashed in s0) */
    li    t0, 0x1880         /* mstatus: MPP=M (0x1800) + MPIE=1 (0x80) */
    csrs  mstatus, t0        /* so mret enters M-mode with interrupts enabled */
    mret                     /* "return" into entry; also completes the timer
                               interrupt that triggered this switch */
    .size thread_trampoline, . - thread_trampoline

/*
 * arch/riscv32/trap.S — interrupt vector table + the common trap entry.
 *
 * IMPORTANT ESP32-C3 quirk: the core forces mtvec into *vectored* mode and
 * rounds the base down to a 256-byte boundary. In vectored mode the CPU jumps
 * to (base + 4*cause) on an interrupt (and base+0 on an exception). So mtvec
 * must point at a 256-byte-aligned TABLE of jumps, not directly at a handler.
 * Every entry just jumps to our one common handler, which sorts out what
 * happened by reading mcause.
 */

    .section .text.vectors, "ax"
    .balign 0x100                 /* 256-byte aligned: required for mtvec base */
    .global _vector_table
_vector_table:
    .option push
    .option norvc                 /* each entry must be exactly 4 bytes (no compression) */
    .rept 32                      /* causes 0..31 -> all go to the common handler */
    j    trap_entry
    .endr
    .option pop
    .size _vector_table, . - _vector_table

/*
 * Common trap entry. An interrupt is asynchronous, so before calling C we save
 * every register the C handler might clobber (caller-saved: ra, t0-t6, a0-a7),
 * call the handler, restore them, and `mret` back to exactly where we were.
 */
    .section .text
    .balign 4
    .global trap_entry
    .type trap_entry, @function
trap_entry:
    addi sp, sp, -80
    sw   ra,  0(sp)
    sw   t0,  4(sp)
    sw   t1,  8(sp)
    sw   t2, 12(sp)
    sw   t3, 16(sp)
    sw   t4, 20(sp)
    sw   t5, 24(sp)
    sw   t6, 28(sp)
    sw   a0, 32(sp)
    sw   a1, 36(sp)
    sw   a2, 40(sp)
    sw   a3, 44(sp)
    sw   a4, 48(sp)
    sw   a5, 52(sp)
    sw   a6, 56(sp)
    sw   a7, 60(sp)
    csrr t0, mepc            /* also save mepc + mstatus: with preemption several */
    sw   t0, 64(sp)          /* traps are in flight at once, each thread needs its */
    csrr t0, mstatus         /* own resume address and interrupt state             */
    sw   t0, 68(sp)

    call trap_handler

    lw   t0, 64(sp)          /* restore THIS thread's mepc + mstatus before mret */
    csrw mepc, t0
    lw   t0, 68(sp)
    csrw mstatus, t0
    lw   ra,  0(sp)
    lw   t0,  4(sp)
    lw   t1,  8(sp)
    lw   t2, 12(sp)
    lw   t3, 16(sp)
    lw   t4, 20(sp)
    lw   t5, 24(sp)
    lw   t6, 28(sp)
    lw   a0, 32(sp)
    lw   a1, 36(sp)
    lw   a2, 40(sp)
    lw   a3, 44(sp)
    lw   a4, 48(sp)
    lw   a5, 52(sp)
    lw   a6, 56(sp)
    lw   a7, 60(sp)
    addi sp, sp, 80

    mret
    .size trap_entry, . - trap_entry

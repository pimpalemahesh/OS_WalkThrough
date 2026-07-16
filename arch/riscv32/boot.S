/*
 * arch/riscv32/boot.S — Ember's very first instructions on the ESP32-C3.
 *
 * The silicon mask-ROM has already loaded this image's segments into RAM and
 * jumped to our entry symbol `_start`. There is NO C environment yet: no stack,
 * no zeroed globals. Our job here is to build that environment by hand, then
 * call into C (kernel_main). This is the boundary between "raw machine" and
 * "a program" — everything a C compiler silently assumes, we set up right here.
 */

    .section .text.boot, "ax"
    .global _start
    .type _start, @function
_start:
    /* Mask interrupts until the kernel is ready (clear MIE bit in mstatus). */
    csrci   mstatus, 0x8

    /* Set up the global pointer (gp). The linker uses gp-relative addressing
     * for small globals ("linker relaxation"); gp must point at __global_pointer$.
     * We disable relaxation for just these two instructions so the assembler
     * doesn't rewrite them to depend on a gp that isn't set up yet. */
    .option push
    .option norelax
    la      gp, __global_pointer$
    .option pop

    /* Stack pointer -> top of the stack region (defined by the linker script).
     * The stack grows downward from here. */
    la      sp, _stack_top

    /* Zero the .bss section [_bss_start, _bss_end). The C standard promises that
     * uninitialized globals/statics start at 0 — nobody does that for us. */
    la      a0, _bss_start
    la      a1, _bss_end
1:  bgeu    a0, a1, 2f
    sw      zero, 0(a0)
    addi    a0, a0, 4
    j       1b
2:

    /* Copy .data from its load address (_data_lma) to its run address
     * [_data_start, _data_end). For a RAM-resident image the ROM already placed
     * .data correctly, so this is usually a no-op — but doing it makes the boot
     * code correct for any layout, and it's the same step a flash/XIP build needs. */
    la      a0, _data_lma
    la      a1, _data_start
    la      a2, _data_end
3:  bgeu    a1, a2, 4f
    lw      t0, 0(a0)
    sw      t0, 0(a1)
    addi    a0, a0, 4
    addi    a1, a1, 4
    j       3b
4:

    /* Enter C. kernel_main() should never return; if it does, spin forever
     * rather than execute whatever garbage follows in memory. */
    call    kernel_main
5:  j       5b
    .size _start, . - _start

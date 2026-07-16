/*
 * kernel/trap.c — the C side of trap handling.
 *
 * trap_entry (in trap.S) saves registers and calls trap_handler() below.
 * We decide what happened by reading the `mcause` CSR:
 *   - top bit set  -> an interrupt  (for us, only the timer) -> handle it
 *   - top bit clear -> an exception (a bug: bad access, illegal instruction) -> panic
 */
#include "esp32c3.h"
#include "riscv.h"
#include "uart.h"
#include "trap.h"
#include "timer.h"
#include "thread.h"

extern void _vector_table(void);   /* the 256-byte-aligned jump table in trap.S */

/* Install the trap vector. The ESP32-C3 forces vectored mode, so mtvec must
 * point at our table (low bit = 1 selects vectored). Every table entry jumps to
 * trap_entry, which calls trap_handler below. */
void trap_init(void)
{
    WRITE_CSR(mtvec, (uint32_t)_vector_table | 1u);
}

/* Allow machine-mode interrupts globally (mstatus.MIE = bit 3). */
void interrupts_enable(void)
{
    SET_CSR(mstatus, 1u << 3);
}

/* Something went wrong: print what we can and stop. */
static void panic(uint32_t mcause, uint32_t mepc)
{
    uart_puts("\n*** PANIC: unexpected exception ***\n");
    kprintf("  mcause = 0x%x   (what went wrong)\n", mcause);
    kprintf("  mepc   = 0x%x   (the instruction that caused it)\n", mepc);
    for (;;) {
        __asm__ volatile("wfi");
    }
}

void trap_handler(void)
{
    uint32_t mcause = READ_CSR(mcause);

    if (mcause & 0x80000000u) {        /* top bit set => interrupt */
        timer_on_interrupt();          /* our only source: tick, and clear it */
        schedule();                    /* preempt: hand the CPU to the next thread */
    } else {                           /* top bit clear => exception */
        panic(mcause, READ_CSR(mepc));
    }
}

/*
 * drivers/timer.c — a periodic timer interrupt using the ESP32-C3 SYSTIMER.
 *
 * SYSTIMER has a 16 MHz counter and comparators. We set comparator 0 to a
 * periodic alarm, route its interrupt through the interrupt matrix to a CPU
 * interrupt line, and enable that line. From then on the CPU is interrupted
 * `hz` times a second — no busy-waiting.
 */
#include "esp32c3.h"
#include "timer.h"

#define CPU_INT_LINE 5u    /* which of the 31 CPU interrupt lines we use for the timer */

static volatile uint32_t g_ticks;   /* incremented by the interrupt; read by the kernel */

uint32_t timer_ticks(void)
{
    return g_ticks;
}

/* Called from the trap handler each time the alarm fires. */
void timer_on_interrupt(void)
{
    g_ticks++;
    /* Clear the SYSTIMER alarm flag, or it would re-fire immediately. */
    mmio_write(SYSTIMER_INT_CLR_REG, SYSTIMER_TARGET0_INT);
}

void timer_init(unsigned int hz)
{
    uint32_t period = SYSTIMER_TICKS_PER_SEC / hz;   /* counter ticks between alarms */

    /* 1. Ungate the SYSTIMER clock and take it out of reset. */
    mmio_write(SYSTEM_PERIP_CLK_EN0_REG,
               mmio_read(SYSTEM_PERIP_CLK_EN0_REG) | SYSTEM_SYSTIMER_CLK_EN);
    mmio_write(SYSTEM_PERIP_RST_EN0_REG,
               mmio_read(SYSTEM_PERIP_RST_EN0_REG) & ~SYSTEM_SYSTIMER_CLK_EN);

    /* 2. Start the counter (unit 0). */
    mmio_write(SYSTIMER_CONF_REG, mmio_read(SYSTIMER_CONF_REG) | SYSTIMER_UNIT0_WORK_EN);

    /* 3. Comparator 0: periodic alarm every `period` ticks, then latch it in. */
    mmio_write(SYSTIMER_TARGET0_CONF_REG,
               SYSTIMER_TARGET0_PERIOD_MODE | (period & SYSTIMER_TARGET0_PERIOD_MASK));
    mmio_write(SYSTIMER_COMP0_LOAD_REG, SYSTIMER_COMP0_LOAD);

    /* 4. Enable comparator 0 and clear any stale flag, then enable its interrupt. */
    mmio_write(SYSTIMER_CONF_REG, mmio_read(SYSTIMER_CONF_REG) | SYSTIMER_TARGET0_WORK_EN);
    mmio_write(SYSTIMER_INT_CLR_REG, SYSTIMER_TARGET0_INT);
    mmio_write(SYSTIMER_INT_ENA_REG, mmio_read(SYSTIMER_INT_ENA_REG) | SYSTIMER_TARGET0_INT);

    /* 5. Route SYSTIMER target0 -> our CPU interrupt line, level-triggered, and enable it. */
    mmio_write(INTC_SYSTIMER_T0_MAP_REG, CPU_INT_LINE);
    mmio_write(INTC_CPU_INT_TYPE_REG,
               mmio_read(INTC_CPU_INT_TYPE_REG) & ~(1u << CPU_INT_LINE));  /* level */
    mmio_write(INTC_CPU_INT_PRI_REG(CPU_INT_LINE), 1u);                    /* any priority > threshold */
    mmio_write(INTC_CPU_INT_THRESH_REG, 0u);                              /* accept priority > 0 */
    mmio_write(INTC_CPU_INT_ENABLE_REG,
               mmio_read(INTC_CPU_INT_ENABLE_REG) | (1u << CPU_INT_LINE));
}

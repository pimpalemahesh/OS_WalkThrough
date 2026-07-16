/*
 * kernel/main.c — Ember kernel entry point (heap allocator demo).
 *
 * A focused test of malloc()/free(): allocate a few blocks, free one and show
 * the space gets reused, then free everything and show the allocator coalesces
 * it back into one big block. The allocator lives in kernel/heap.c.
 */
#include "esp32c3.h"
#include "uart.h"
#include "heap.h"

/* Turn off every watchdog the ROM bootloader armed. */
static void watchdogs_disable(void)
{
    mmio_write(RTC_WDTWPROTECT_REG, RTC_WDT_WKEY);
    mmio_write(RTC_WDTCONFIG0_REG, 0u);
    mmio_write(RTC_WDTWPROTECT_REG, 0u);

    mmio_write(RTC_SWD_WPROTECT_REG, RTC_SWD_WKEY);
    mmio_write(RTC_SWD_CONF_REG, mmio_read(RTC_SWD_CONF_REG) | RTC_SWD_AUTO_FEED_EN);
    mmio_write(RTC_SWD_WPROTECT_REG, 0u);

    mmio_write(TIMG0_WDTWPROTECT_REG, TIMG_WDT_WKEY);
    mmio_write(TIMG0_WDTCONFIG0_REG, 0u);
    mmio_write(TIMG0_WDTWPROTECT_REG, 0u);
}

void kernel_main(void)
{
    watchdogs_disable();

    uart_puts("\n\n=== Ember OS — heap allocator ===\n");
    heap_init();

    char *a = malloc(64);
    char *b = malloc(64);
    char *c = malloc(64);
    kprintf("a=%x  b=%x  c=%x  (three distinct blocks)\n",
            (uint32_t)a, (uint32_t)b, (uint32_t)c);

    free(b);
    char *d = malloc(64);
    kprintf("free(b), malloc -> d=%x  %s\n", (uint32_t)d,
            d == b ? "(reused b's block!)" : "(new block)");

    free(a); free(c); free(d);
    char *big = malloc(1000);
    kprintf("free all, malloc(1000)=%x  %s\n", (uint32_t)big,
            big == a ? "(coalesced back to the start!)" : "(elsewhere)");

    uart_puts("done.\n");
    for (;;)
        __asm__ volatile("wfi");
}

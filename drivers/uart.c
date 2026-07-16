/*
 * drivers/uart.c — UART0 console driver for Ember.
 *
 * UART0 is already configured by the ROM (115200 baud) and routed to the
 * USB-serial bridge, so we just push bytes into its transmit FIFO. Everything
 * is built on uart_putc(); uart_puts() and kprintf() sit on top.
 */
#include "esp32c3.h"
#include "uart.h"
#include <stdarg.h>

/* Send one byte: wait until the transmit FIFO has room, then push it in. */
void uart_putc(char c)
{
    while (((mmio_read(UART_STATUS_REG) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT_M)
           >= UART_TX_FIFO_SIZE)
        ; /* TX FIFO full — wait for the hardware to drain a byte */
    mmio_write(UART_FIFO_REG, (uint32_t)(unsigned char)c);
}

/* Send a string. Terminals expect carriage-return + line-feed, so expand '\n'. */
void uart_puts(const char *s)
{
    for (; *s; s++) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s);
    }
}

/* Print an unsigned integer in base 10 or 16. */
static void uart_putu(unsigned int value, unsigned int base)
{
    char digits[11];
    int i = 0;
    do {                                   /* peel off digits, least-significant first */
        unsigned int d = value % base;
        digits[i++] = (char)(d < 10 ? '0' + d : 'a' + (d - 10));
        value /= base;
    } while (value);
    while (i > 0)                          /* ...then emit them in the right order */
        uart_putc(digits[--i]);
}

/* A tiny printf: understands %c %s %d %u %x and %%. */
void kprintf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            if (*fmt == '\n')
                uart_putc('\r');
            uart_putc(*fmt);
            continue;
        }
        fmt++;                             /* skip the '%' */
        switch (*fmt) {
        case 'c': uart_putc((char)va_arg(ap, int));        break;
        case 's': uart_puts(va_arg(ap, const char *));     break;
        case 'u': uart_putu(va_arg(ap, unsigned int), 10); break;
        case 'x': uart_putu(va_arg(ap, unsigned int), 16); break;
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0) { uart_putc('-'); uart_putu((unsigned int)(-v), 10); }
            else       {                 uart_putu((unsigned int) v,  10); }
            break;
        }
        case '%': uart_putc('%');                          break;
        default:  uart_putc('%'); uart_putc(*fmt);         break;
        }
    }
    va_end(ap);
}

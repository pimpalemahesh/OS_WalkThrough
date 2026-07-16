#ifndef EMBER_UART_H
#define EMBER_UART_H
/*
 * UART0 console driver — public interface.
 *
 * The kernel includes this to print over the serial port without knowing any
 * UART register details. Implementation lives in drivers/uart.c.
 */

void uart_putc(char c);            /* send one byte                              */
void uart_puts(const char *s);     /* send a string ('\n' becomes CR+LF)         */
void kprintf(const char *fmt, ...); /* tiny printf: %c %s %d %u %x %%             */

#endif /* EMBER_UART_H */

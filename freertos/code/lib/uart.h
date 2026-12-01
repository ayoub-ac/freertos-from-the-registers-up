/* uart.h - USART2 console on PA2 (TX) and PA3 (RX), 115200 8N1. */
#ifndef UART_H
#define UART_H

void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
int  uart_getc_nonblock(void);  /* -1 when nothing has arrived */

#endif

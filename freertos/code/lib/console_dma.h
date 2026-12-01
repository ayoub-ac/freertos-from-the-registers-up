/* console_dma.h - USART2 output by DMA for tasks (Chapter 12). Call
 * console_dma_init() after uart_init(), before the scheduler starts;
 * the write and print functions only from tasks. */
#ifndef CONSOLE_DMA_H
#define CONSOLE_DMA_H

#include <stddef.h>

void console_dma_init(void);
int  console_write(const char *buf, size_t len);
int  console_print(const char *fmt, ...)
     __attribute__((format(printf, 1, 2)));

#endif

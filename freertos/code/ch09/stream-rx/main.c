/*
 * stream-rx - Chapter 7's console, rebuilt on buffers. The USART2
 * ISR writes bytes into a stream buffer; the reader task wakes when
 * 8 bytes are waiting or 20 ms pass, not once per byte. Each complete
 * line goes to a command task as one message in a message buffer.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "stream_buffer.h"
#include "message_buffer.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static StreamBufferHandle_t rx_stream;
static MessageBufferHandle_t commands;

void USART2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (USART2->ISR & USART_ISR_ORE)
        USART2->ICR = USART_ICR_ORECF;
    if (USART2->ISR & USART_ISR_RXNE) {
        uint8_t c = (uint8_t)USART2->RDR;
        xStreamBufferSendFromISR(rx_stream, &c, 1, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

static void reader_task(void *param)
{
    (void)param;
    char line[48];
    size_t len = 0;
    uint32_t wakeups = 0, bytes = 0;
    for (;;) {
        uint8_t buf[16];
        size_t n = xStreamBufferReceive(rx_stream, buf, sizeof buf,
                                        pdMS_TO_TICKS(20));
        if (n == 0)
            continue;                   /* timeout, nothing new */
        wakeups++;
        bytes += n;
        for (size_t i = 0; i < n; i++) {
            if (buf[i] != '\r' && len < sizeof line) {
                line[len++] = (char)buf[i];
                continue;
            }
            print("reader: %lu bytes in %lu wakeups\n",
                  (unsigned long)bytes, (unsigned long)wakeups);
            xMessageBufferSend(commands, line, len, portMAX_DELAY);
            len = 0;
        }
    }
}

static void command_task(void *param)
{
    (void)param;
    for (;;) {
        char cmd[49];
        size_t n = xMessageBufferReceive(commands, cmd,
                                         sizeof cmd - 1,
                                         portMAX_DELAY);
        cmd[n] = '\0';
        print("command: \"%s\" (%u bytes, one message)\n", cmd,
              (unsigned)n);
    }
}

int main(void)
{
    clock_init();
    uart_init();
    rx_stream = xStreamBufferCreate(64, 8);     /* trigger: 8 bytes */
    commands = xMessageBufferCreate(128);
    configASSERT(rx_stream && commands);
    USART2->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART2_IRQn, 6);
    NVIC_EnableIRQ(USART2_IRQn);
    print("stream-rx: type a line\n");
    xTaskCreate(reader_task, "reader", 256, NULL, 3, NULL);
    xTaskCreate(command_task, "command", 256, NULL, 2, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

/*
 * uart-rx - USART2 receives by interrupt. The ISR moves each byte to
 * a queue; a task collects bytes into lines and answers each line.
 * The console task sleeps while nothing arrives: no more polling.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static QueueHandle_t rx_q;
static volatile uint32_t rx_lost;

void USART2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    uint32_t isr = USART2->ISR;
    if (isr & USART_ISR_ORE) {
        USART2->ICR = USART_ICR_ORECF;      /* a byte was lost */
        rx_lost++;
    }
    if (isr & USART_ISR_RXNE) {
        uint8_t c = (uint8_t)USART2->RDR;   /* clears RXNE */
        if (xQueueSendFromISR(rx_q, &c, &woken) != pdPASS)
            rx_lost++;
    }
    portYIELD_FROM_ISR(woken);
}

static void console_task(void *param)
{
    (void)param;
    char line[64];
    unsigned len = 0;
    for (;;) {
        uint8_t c;
        xQueueReceive(rx_q, &c, portMAX_DELAY);
        if (c == '\r' || c == '\n') {
            if (len == 0)
                continue;
            line[len] = '\0';
            print("got \"%s\" (%u chars, %lu lost)\n", line, len,
                  (unsigned long)rx_lost);
            len = 0;
        } else if (len < sizeof line - 1) {
            line[len++] = (char)c;
        }
    }
}

int main(void)
{
    clock_init();
    uart_init();
    rx_q = xQueueCreate(32, 1);
    configASSERT(rx_q);
    USART2->CR1 |= USART_CR1_RXNEIE;        /* interrupt on receive */
    NVIC_SetPriority(USART2_IRQn, 6);
    NVIC_EnableIRQ(USART2_IRQn);
    print("uart-rx: type a line\n");
    xTaskCreate(console_task, "console", 256, NULL, 2, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

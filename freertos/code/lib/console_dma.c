/*
 * console_dma.c - USART2 transmit by DMA, safe to call from any task
 * (Chapter 12). One task at a time owns the driver (a mutex); while
 * the DMA moves the bytes, that task sleeps, and the transfer-
 * complete interrupt wakes it with a task notification.
 *   USART2_TX: request 27 (RM0440 Table 93), routed by DMAMUX
 *   channel 1 to DMA1 channel 2 (RM0440 §13.3.2).
 */
#include <stdarg.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stm32g4xx.h"
#include "console_dma.h"
#include "print.h"

#define TX_TIMEOUT pdMS_TO_TICKS(100)
#define DMAREQ_USART2_TX 27u

static SemaphoreHandle_t lock;
static TaskHandle_t waiting;        /* the task to wake, or NULL */
static char line[128];              /* owned by the lock holder */

void DMA1_Channel2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (DMA1->ISR & DMA_ISR_TCIF2) {
        DMA1->IFCR = DMA_IFCR_CTCIF2;
        if (waiting)
            vTaskNotifyGiveFromISR(waiting, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

void console_dma_init(void)             /* after uart_init() */
{
    lock = xSemaphoreCreateMutex();
    configASSERT(lock);
    RCC->AHB1ENR |= RCC_AHB1ENR_DMAMUX1EN | RCC_AHB1ENR_DMA1EN;
    (void)RCC->AHB1ENR;
    DMAMUX1_Channel1->CCR = DMAREQ_USART2_TX;  /* -> DMA1 ch 2 */
    DMA1_Channel2->CCR = 0;
    DMA1_Channel2->CPAR = (uint32_t)(uintptr_t)&USART2->TDR;
    DMA1_Channel2->CCR = DMA_CCR_MINC           /* memory ++ */
                       | DMA_CCR_DIR            /* mem -> periph */
                       | DMA_CCR_TCIE;
    USART2->CR3 |= USART_CR3_DMAT;
    NVIC_SetPriority(DMA1_Channel2_IRQn, 6);
    NVIC_EnableIRQ(DMA1_Channel2_IRQn);
}

/* Send len bytes and return when the DMA has handed the last one to
 * the USART: 0 on success, -1 if the transfer did not finish. */
static int send(const char *buf, size_t len)
{
    waiting = xTaskGetCurrentTaskHandle();
    ulTaskNotifyTake(pdTRUE, 0);            /* drop a stale wake-up */
    DMA1->IFCR = DMA_IFCR_CGIF2;            /* all channel 2 flags */
    DMA1_Channel2->CMAR = (uint32_t)(uintptr_t)buf;
    DMA1_Channel2->CNDTR = (uint32_t)len;
    DMA1_Channel2->CCR |= DMA_CCR_EN;
    uint32_t done = ulTaskNotifyTake(pdTRUE, TX_TIMEOUT);
    waiting = NULL;
    DMA1_Channel2->CCR &= ~DMA_CCR_EN;      /* CNDTR writable again */
    return done ? 0 : -1;
}

int console_write(const char *buf, size_t len)
{
    if (xSemaphoreTake(lock, TX_TIMEOUT) != pdTRUE)
        return -1;
    int r = send(buf, len);
    xSemaphoreGive(lock);
    return r;
}

int console_print(const char *fmt, ...)
{
    if (xSemaphoreTake(lock, TX_TIMEOUT) != pdTRUE)
        return -1;
    va_list ap;
    va_start(ap, fmt);
    int n = format(line, sizeof line - 1, fmt, ap);
    va_end(ap);
    if (n > 0 && line[n - 1] == '\n') {     /* \n -> \r\n */
        line[n - 1] = '\r';
        line[n++] = '\n';
    }
    int r = send(line, (size_t)n);
    xSemaphoreGive(lock);
    return r;
}

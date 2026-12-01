/*
 * console_dma.c - USART2 transmit by DMA, safe to call from any task
 * (Chapter 12). One task at a time owns the driver (a mutex); while
 * the DMA moves the bytes, that task sleeps, and the transfer-
 * complete interrupt wakes it with a task notification.
 *   USART2_TX: DMA1 stream 6, channel 4 (RM0090 Table 43).
 */
#include <stdarg.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stm32f4xx.h"
#include "console_dma.h"
#include "print.h"

#define TX_TIMEOUT pdMS_TO_TICKS(100)

static SemaphoreHandle_t lock;
static TaskHandle_t waiting;        /* the task to wake, or NULL */
static char line[128];              /* owned by the lock holder */

void DMA1_Stream6_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (DMA1->HISR & DMA_HISR_TCIF6) {
        DMA1->HIFCR = DMA_HIFCR_CTCIF6;
        if (waiting)
            vTaskNotifyGiveFromISR(waiting, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

void console_dma_init(void)             /* after uart_init() */
{
    lock = xSemaphoreCreateMutex();
    configASSERT(lock);
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;
    (void)RCC->AHB1ENR;
    DMA1_Stream6->CR = 0;
    while (DMA1_Stream6->CR & DMA_SxCR_EN) {
    }
    DMA1_Stream6->PAR = (uint32_t)(uintptr_t)&USART2->DR;
    DMA1_Stream6->CR = (4u << DMA_SxCR_CHSEL_Pos) /* channel 4 */
                     | DMA_SxCR_MINC              /* memory ++ */
                     | DMA_SxCR_DIR_0             /* mem -> periph */
                     | DMA_SxCR_TCIE;
    USART2->CR3 |= USART_CR3_DMAT;
    NVIC_SetPriority(DMA1_Stream6_IRQn, 6);
    NVIC_EnableIRQ(DMA1_Stream6_IRQn);
}

/* Send len bytes and return when the DMA has handed the last one to
 * the USART: 0 on success, -1 if the transfer did not finish. */
static int send(const char *buf, size_t len)
{
    waiting = xTaskGetCurrentTaskHandle();
    ulTaskNotifyTake(pdTRUE, 0);            /* drop a stale wake-up */
    DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6
                | DMA_HIFCR_CTEIF6 | DMA_HIFCR_CDMEIF6
                | DMA_HIFCR_CFEIF6;
    DMA1_Stream6->M0AR = (uint32_t)(uintptr_t)buf;
    DMA1_Stream6->NDTR = (uint32_t)len;
    DMA1_Stream6->CR |= DMA_SxCR_EN;
    uint32_t done = ulTaskNotifyTake(pdTRUE, TX_TIMEOUT);
    waiting = NULL;
    if (!done) {
        DMA1_Stream6->CR &= ~DMA_SxCR_EN;   /* give up cleanly */
        return -1;
    }
    return 0;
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

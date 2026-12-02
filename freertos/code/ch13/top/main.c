/*
 * top - a task table on demand. Type 't' and the console task prints
 * every task: state, priority, free stack and share of the CPU since
 * the last table, measured with run-time statistics (TIM2, 1 MHz).
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define MAX_TASKS 8

static QueueHandle_t rx_q;

/* Called by vTaskStartScheduler() before the first task runs. */
void runtime_timer_init(void)
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
    (void)RCC->APB1ENR1;
    TIM2->PSC = TIMCLK_HZ / 1000000 - 1;   /* 1 MHz */
    TIM2->ARR = 0xFFFFFFFFu;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_CEN;
}

void USART2_IRQHandler(void)        /* as in Chapter 7 */
{
    BaseType_t woken = pdFALSE;
    if (USART2->ISR & USART_ISR_ORE)
        USART2->ICR = USART_ICR_ORECF;
    if (USART2->ISR & USART_ISR_RXNE) {
        uint8_t c = (uint8_t)USART2->RDR;
        xQueueSendFromISR(rx_q, &c, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

static void busy_task(void *param)  /* 3 ms of work every 10 ms */
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        TickType_t start = xTaskGetTickCount();
        while (xTaskGetTickCount() - start < pdMS_TO_TICKS(3)) {
        }
        xTaskDelayUntil(&last, pdMS_TO_TICKS(10));
    }
}

static void blink_task(void *param)
{
    (void)param;
    for (;;) {
        GPIOA->ODR ^= GPIO_ODR_OD5;
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

static const char state_char[] = { 'X', 'R', 'B', 'S', 'D', '?' };

static void show_tasks(void)
{
    static TaskStatus_t now[MAX_TASKS];
    static uint32_t before[MAX_TASKS + 1];  /* indexed by number */
    static uint32_t total_before;
    uint32_t total;
    UBaseType_t n = uxTaskGetSystemState(now, MAX_TASKS, &total);
    uint32_t span = total - total_before;
    print("%-8s st pri  free  cpu%%\n", "task");
    for (UBaseType_t i = 0; i < n; i++) {
        UBaseType_t id = now[i].xTaskNumber;
        uint32_t used = now[i].ulRunTimeCounter
                      - (id <= MAX_TASKS ? before[id] : 0);
        if (id <= MAX_TASKS)
            before[id] = now[i].ulRunTimeCounter;
        print("%-8s %c  %2lu  %4lu  %3lu\n", now[i].pcTaskName,
              state_char[now[i].eCurrentState],
              (unsigned long)now[i].uxCurrentPriority,
              (unsigned long)now[i].usStackHighWaterMark,
              (unsigned long)(span ? (100ull * used + span / 2) / span
                                   : 0));
    }
    total_before = total;
}

static void console_task(void *param)
{
    (void)param;
    for (;;) {
        uint8_t c;
        xQueueReceive(rx_q, &c, portMAX_DELAY);
        if (c == 't')
            show_tasks();
    }
}

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    /* PA5 (LD2) as output: MODER5 = 01 (reset value 11, analog). */
    GPIOA->MODER = (GPIOA->MODER & ~(3u << 10)) | (1u << 10);
    rx_q = xQueueCreate(16, 1);
    configASSERT(rx_q);
    USART2->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART2_IRQn, 6);
    NVIC_EnableIRQ(USART2_IRQn);
    print("top: type t\n");
    xTaskCreate(busy_task, "busy", 256, NULL, 1, NULL);
    xTaskCreate(blink_task, "blink", 256, NULL, 2, NULL);
    xTaskCreate(console_task, "console", 256, NULL, 3, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

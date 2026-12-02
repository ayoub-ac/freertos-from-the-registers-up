/*
 * notify - three lighter tools than a queue:
 *   1. TIM2 interrupts every 10 ms and gives a task notification; the
 *      task counts them like a counting semaphore.
 *   2. Three stage tasks set bits in an event group; a supervisor
 *      waits until all three are set.
 *   3. The same three tasks meet at xEventGroupSync() each cycle.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"
#include "semphr.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define STAGE_BIT(n)  (1u << (n))
#define ALL_STAGES    (STAGE_BIT(0) | STAGE_BIT(1) | STAGE_BIT(2))
#define SYNC_BIT(n)   (1u << (8 + (n)))
#define ALL_SYNC      (SYNC_BIT(0) | SYNC_BIT(1) | SYNC_BIT(2))

static TaskHandle_t counter;
static EventGroupHandle_t events;
static SemaphoreHandle_t console;       /* one stage line at a time */

void TIM2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    TIM2->SR = ~TIM_SR_UIF;             /* write 0 to clear UIF */
    vTaskNotifyGiveFromISR(counter, &woken);
    portYIELD_FROM_ISR(woken);
}

static void tim2_init(void)             /* update event every 10 ms */
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
    (void)RCC->APB1ENR1;
    TIM2->PSC = TIMCLK_HZ / 10000 - 1;  /* 170 MHz / 17000 = 10 kHz */
    TIM2->ARR = 100 - 1;                /* 100 counts = 10 ms */
    TIM2->EGR = TIM_EGR_UG;             /* load PSC now */
    while (!(TIM2->SR & TIM_SR_UIF)) {  /* until UG has set UIF */
    }
    TIM2->SR = 0;
    TIM2->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM2_IRQn, 6);
    NVIC_EnableIRQ(TIM2_IRQn);
    TIM2->CR1 = TIM_CR1_CEN;
}

static void counter_task(void *param)
{
    (void)param;
    uint32_t total = 0;
    tim2_init();
    for (;;) {
        /* pdFALSE: take one, like a counting semaphore. */
        if (ulTaskNotifyTake(pdFALSE, pdMS_TO_TICKS(50)) == 0) {
            print("counter: no interrupt for 50 ms\n");
            continue;
        }
        if (++total % 25 == 0)
            print("%4lu counter: %lu timer interrupts\n",
                  (unsigned long)xTaskGetTickCount(),
                  (unsigned long)total);
    }
}

static void stage_task(void *param)
{
    uint32_t n = (uint32_t)(uintptr_t)param;
    TickType_t last = xTaskGetTickCount();
    for (int cycle = 1; cycle <= 2; cycle++) {
        /* Stage n needs (n + 1) * 20 ms in each cycle. */
        xTaskDelayUntil(&last, pdMS_TO_TICKS((n + 1) * 20));
        xEventGroupSetBits(events, STAGE_BIT(n));
        EventBits_t b = xEventGroupSync(events, SYNC_BIT(n),
                                        ALL_SYNC, portMAX_DELAY);
        xSemaphoreTake(console, portMAX_DELAY);  /* Chapter 8 */
        print("%4lu stage %lu passed the sync (bits %03lx)\n",
              (unsigned long)xTaskGetTickCount(), (unsigned long)n,
              (unsigned long)(b & ALL_SYNC));
        xSemaphoreGive(console);
        last = xTaskGetTickCount();
    }
    vTaskSuspend(NULL);
}

static void supervisor_task(void *param)
{
    (void)param;
    for (int cycle = 1; cycle <= 2; cycle++) {
        EventBits_t b = xEventGroupWaitBits(events, ALL_STAGES,
                                            pdTRUE,   /* clear */
                                            pdTRUE,   /* all */
                                            pdMS_TO_TICKS(500));
        print("%4lu supervisor: cycle %d, stage bits %lx\n",
              (unsigned long)xTaskGetTickCount(), cycle,
              (unsigned long)(b & ALL_STAGES));
    }
    vTaskSuspend(NULL);
}

int main(void)
{
    clock_init();
    uart_init();
    print("notify\n");
    events = xEventGroupCreate();
    configASSERT(events);
    console = xSemaphoreCreateMutex();
    configASSERT(console);
    xTaskCreate(counter_task, "counter", 256, NULL, 3, &counter);
    xTaskCreate(supervisor_task, "super", 256, NULL, 2, NULL);
    for (uintptr_t n = 0; n < 3; n++)
        xTaskCreate(stage_task, "stage", 256, (void *)n, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

/*
 * drift - two tasks want to run every 100 ms and each works for 3 ms
 * when it wakes. "delay" sleeps with vTaskDelay(), "until" with
 * xTaskDelayUntil(). After ten periods, compare where they are.
 */
#include "FreeRTOS.h"
#include "task.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define PERIOD pdMS_TO_TICKS(100)

static void work_3_ms(void)     /* stands in for real work */
{
    TickType_t start = xTaskGetTickCount();
    while (xTaskGetTickCount() - start < pdMS_TO_TICKS(3)) {
    }
}

static void delay_task(void *param)
{
    (void)param;
    for (int i = 1; i <= 10; i++) {
        work_3_ms();
        vTaskDelay(PERIOD);                 /* 100 ms from now */
        print("delay %2d woke at %4lu\n", i,
              (unsigned long)xTaskGetTickCount());
    }
    vTaskDelete(NULL);
}

static void until_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (int i = 1; i <= 10; i++) {
        work_3_ms();
        xTaskDelayUntil(&last, PERIOD);     /* 100 ms from last */
        print("until %2d woke at %4lu\n", i,
              (unsigned long)xTaskGetTickCount());
    }
    vTaskDelete(NULL);
}

int main(void)
{
    clock_init();
    uart_init();
    print("drift\n");
    xTaskCreate(until_task, "until", 256, NULL, 2, NULL);
    xTaskCreate(delay_task, "delay", 256, NULL, 2, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

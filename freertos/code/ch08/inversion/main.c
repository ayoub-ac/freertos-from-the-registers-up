/*
 * inversion - priority inversion, then the cure. Each round:
 *   T+0   low  (priority 1) takes the lock and works for 30 ms
 *   T+5   high (priority 3) wants the lock and must wait
 *   T+10  mid  (priority 2) wakes and works for 100 ms
 * Round 1 guards the resource with a binary semaphore, round 2 with
 * a mutex. "Work" is CPU time, calibrated against the tick.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static SemaphoreHandle_t lock[2];
static const char *const kind[2] = { "semaphore", "mutex" };
static volatile uint32_t loops_per_ms;

static void spin(uint32_t loops)
{
    for (volatile uint32_t i = 0; i < loops; i++) {
    }
}

static void work(uint32_t ms)           /* burn CPU time, not ticks */
{
    spin(ms * loops_per_ms);
}

static void calibrate(void)             /* how many loops in 1 ms? */
{
    TickType_t t = xTaskGetTickCount();
    while (xTaskGetTickCount() == t) {
    }
    t = xTaskGetTickCount();
    uint32_t chunks = 0;
    while (xTaskGetTickCount() == t) {
        spin(100);
        chunks++;
    }
    loops_per_ms = chunks * 100;
}

static TickType_t start_of(int round)
{
    return pdMS_TO_TICKS(100 + 300 * round);
}

static void low_task(void *param)
{
    (void)param;
    for (int r = 0; r < 2; r++) {
        TickType_t at = 0;
        xTaskDelayUntil(&at, start_of(r));
        xSemaphoreTake(lock[r], portMAX_DELAY);
        work(30);
        UBaseType_t prio = uxTaskPriorityGet(NULL);
        xSemaphoreGive(lock[r]);
        print("%4lu low done, ran at priority %lu\n",
              (unsigned long)xTaskGetTickCount(),
              (unsigned long)prio);
    }
    vTaskSuspend(NULL);
}

static void mid_task(void *param)
{
    (void)param;
    for (int r = 0; r < 2; r++) {
        TickType_t at = 0;
        xTaskDelayUntil(&at, start_of(r) + pdMS_TO_TICKS(10));
        work(100);
        print("%4lu mid done\n", (unsigned long)xTaskGetTickCount());
    }
    vTaskSuspend(NULL);
}

static void high_task(void *param)
{
    (void)param;
    calibrate();
    print("calibrated: %lu loops per ms\n",
          (unsigned long)loops_per_ms);
    for (int r = 0; r < 2; r++) {
        TickType_t at = 0;
        xTaskDelayUntil(&at, start_of(r) + pdMS_TO_TICKS(5));
        TickType_t asked = xTaskGetTickCount();
        xSemaphoreTake(lock[r], portMAX_DELAY);
        TickType_t got = xTaskGetTickCount();
        xSemaphoreGive(lock[r]);
        print("%4lu high waited %lu ms for the %s\n",
              (unsigned long)got, (unsigned long)(got - asked),
              kind[r]);
    }
    vTaskSuspend(NULL);
}

int main(void)
{
    clock_init();
    uart_init();
    print("inversion\n");
    lock[0] = xSemaphoreCreateBinary();
    xSemaphoreGive(lock[0]);            /* binary starts empty */
    lock[1] = xSemaphoreCreateMutex();  /* a mutex starts free */
    configASSERT(lock[0] && lock[1]);

    xTaskCreate(low_task, "low", 256, NULL, 1, NULL);
    xTaskCreate(mid_task, "mid", 256, NULL, 2, NULL);
    xTaskCreate(high_task, "high", 256, NULL, 3, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

/*
 * lost-update - two tasks of equal priority each add 1 to a shared
 * counter 200000 times. Without protection, a tick can switch tasks
 * between the read and the write, and an update is lost. The same
 * run with a mutex, then with a critical section, loses nothing.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define ADDS 200000u

enum method { NONE, MUTEX, CRITICAL, SUSPEND };
static const char *const names[] = {
    "nothing", "a mutex", "a critical section",
    "suspending the scheduler"
};

static volatile uint32_t counter;
static volatile enum method method;
static SemaphoreHandle_t mutex, done;

static void add_one(void)
{
    uint32_t v = counter;           /* read */
    v = v + 1;                      /* modify */
    counter = v;                    /* write */
}

static void adder_task(void *param)
{
    (void)param;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   /* wait for go */
        for (uint32_t i = 0; i < ADDS; i++) {
            switch (method) {
            case NONE:
                add_one();
                break;
            case MUTEX:
                xSemaphoreTake(mutex, portMAX_DELAY);
                add_one();
                xSemaphoreGive(mutex);
                break;
            case CRITICAL:
                taskENTER_CRITICAL();
                add_one();
                taskEXIT_CRITICAL();
                break;
            case SUSPEND:
                vTaskSuspendAll();
                add_one();
                xTaskResumeAll();
                break;
            }
        }
        xSemaphoreGive(done);
    }
}

static void control_task(void *param)
{
    TaskHandle_t *adders = param;
    for (enum method m = NONE; m <= SUSPEND; m++) {
        counter = 0;
        method = m;
        TickType_t start = xTaskGetTickCount();
        xTaskNotifyGive(adders[0]);
        xTaskNotifyGive(adders[1]);
        xSemaphoreTake(done, portMAX_DELAY);
        xSemaphoreTake(done, portMAX_DELAY);
        print("with %s: %lu of %lu, %lu lost, %lu ms\n", names[m],
              (unsigned long)counter, (unsigned long)(2 * ADDS),
              (unsigned long)(2 * ADDS - counter),
              (unsigned long)(xTaskGetTickCount() - start));
    }
    vTaskSuspend(NULL);
}

int main(void)
{
    static TaskHandle_t adders[2];
    clock_init();
    uart_init();
    print("lost-update\n");
    mutex = xSemaphoreCreateMutex();
    done = xSemaphoreCreateCounting(2, 0);
    configASSERT(mutex && done);
    xTaskCreate(adder_task, "add1", 256, NULL, 1, &adders[0]);
    xTaskCreate(adder_task, "add2", 256, NULL, 1, &adders[1]);
    xTaskCreate(control_task, "control", 256, adders, 2, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

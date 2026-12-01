/*
 * dma-console - three tasks print through the DMA console at the
 * same time. The driver's mutex keeps every line whole; while the
 * DMA sends a line, its task sleeps. After a second the report task
 * prints how many lines each task wrote and the driver's errors.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "clock.h"
#include "uart.h"
#include "console_dma.h"

struct writer {
    const char *name;
    TickType_t period;
    uint32_t lines, errors;
};

static struct writer writers[3] = {
    { "alpha", pdMS_TO_TICKS(100), 0, 0 },
    { "bravo", pdMS_TO_TICKS(150), 0, 0 },
    { "charlie", pdMS_TO_TICKS(250), 0, 0 },
};

static void writer_task(void *param)
{
    struct writer *w = param;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, w->period);
        if (console_print("%5lu %-7s line %2lu of a longer message\n",
                          (unsigned long)xTaskGetTickCount(), w->name,
                          (unsigned long)w->lines + 1) == 0)
            w->lines++;
        else
            w->errors++;
    }
}

static void report_task(void *param)
{
    (void)param;
    vTaskDelay(pdMS_TO_TICKS(1010));
    for (int i = 0; i < 3; i++)
        console_print("%-7s wrote %lu lines, %lu errors\n",
                      writers[i].name,
                      (unsigned long)writers[i].lines,
                      (unsigned long)writers[i].errors);
    vTaskSuspend(NULL);
}

int main(void)
{
    clock_init();
    uart_init();
    console_dma_init();
    uart_puts("dma-console\n");
    for (int i = 0; i < 3; i++)
        xTaskCreate(writer_task, writers[i].name, 256, &writers[i],
                    2, NULL);
    xTaskCreate(report_task, "report", 256, NULL, 3, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

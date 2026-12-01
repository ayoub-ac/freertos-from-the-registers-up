/*
 * pipeline - three tasks joined by two queues:
 *   sensor --raw_q--> filter --avg_q--> logger
 * The sensor makes a reading every 20 ms. 'p' pauses the filter for
 * 300 ms so raw_q fills up; 'l' peeks the latest reading, which the
 * sensor keeps in a one-item mailbox.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

struct reading {
    uint32_t seq;
    TickType_t tick;
    int32_t value;
};

static QueueHandle_t raw_q, avg_q, latest;
static volatile int pause_filter;

static void sensor_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    uint32_t dropped = 0;
    for (uint32_t seq = 1;; seq++) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(20));
        struct reading r = { seq, xTaskGetTickCount(),
                             200 + (int32_t)((seq * 37) % 23) };
        xQueueOverwrite(latest, &r);            /* never blocks */
        if (xQueueSend(raw_q, &r, 0) != pdPASS) /* no waiting */
            print("sensor: queue full, dropped %lu (total %lu)\n",
                  (unsigned long)seq, (unsigned long)++dropped);
    }
}

static void filter_task(void *param)
{
    (void)param;
    int32_t window[4] = { 0 };
    for (uint32_t n = 0;; n++) {
        struct reading r;
        xQueueReceive(raw_q, &r, portMAX_DELAY);
        window[n % 4] = r.value;
        r.value = (window[0] + window[1] + window[2] + window[3]) / 4;
        if (n >= 3)                         /* window is full */
            xQueueSend(avg_q, &r, portMAX_DELAY);
        if (pause_filter) {
            pause_filter = 0;
            print("filter: pausing, raw_q holds %lu\n",
                  (unsigned long)uxQueueMessagesWaiting(raw_q));
            vTaskDelay(pdMS_TO_TICKS(300));
            print("filter: back, raw_q holds %lu\n",
                  (unsigned long)uxQueueMessagesWaiting(raw_q));
        }
    }
}

static void logger_task(void *param)
{
    (void)param;
    for (;;) {
        struct reading r;
        if (xQueueReceive(avg_q, &r, pdMS_TO_TICKS(100)) == pdPASS)
            print("%5lu seq %3lu avg %ld\n", (unsigned long)r.tick,
                  (unsigned long)r.seq, (long)r.value);
        else
            print("logger: nothing for 100 ms\n");
    }
}

static void console_task(void *param)
{
    (void)param;
    for (;;) {
        int c = uart_getc_nonblock();
        if (c == 'p') {
            pause_filter = 1;
        } else if (c == 'l') {
            struct reading r;
            xQueuePeek(latest, &r, 0);
            print("latest: seq %lu value %ld\n",
                  (unsigned long)r.seq, (long)r.value);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

int main(void)
{
    clock_init();
    uart_init();
    print("pipeline\n");
    raw_q = xQueueCreate(8, sizeof(struct reading));
    avg_q = xQueueCreate(4, sizeof(struct reading));
    latest = xQueueCreate(1, sizeof(struct reading));
    configASSERT(raw_q && avg_q && latest);

    xTaskCreate(sensor_task, "sensor", 256, NULL, 3, NULL);
    xTaskCreate(filter_task, "filter", 256, NULL, 2, NULL);
    xTaskCreate(logger_task, "logger", 256, NULL, 1, NULL);
    xTaskCreate(console_task, "console", 256, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

/*
 * heap - what the kernel takes from heap_4, and what fragmentation
 * looks like. A report task prints the heap after each step:
 * creating a queue and a task, then six 1 KB blocks, freeing every
 * other one, then the rest (heap_4 merges neighbours back together).
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static size_t before_start;

static void show(const char *step)
{
    HeapStats_t s;
    vPortGetHeapStats(&s);
    print("%-22s free %5u  largest %5u  blocks %u\n", step,
          (unsigned)s.xAvailableHeapSpaceInBytes,
          (unsigned)s.xSizeOfLargestFreeBlockInBytes,
          (unsigned)s.xNumberOfFreeBlocks);
}

static void idle_forever(void *param)
{
    (void)param;
    for (;;)
        vTaskDelay(portMAX_DELAY);
}

static void report_task(void *param)
{
    (void)param;
    print("heap size %u, free before the scheduler %u\n",
          (unsigned)configTOTAL_HEAP_SIZE, (unsigned)before_start);
    show("scheduler running");

    size_t f0 = xPortGetFreeHeapSize();
    QueueHandle_t q = xQueueCreate(10, 16);
    size_t f1 = xPortGetFreeHeapSize();
    xTaskCreate(idle_forever, "spare", 256, NULL, 1, NULL);
    size_t f2 = xPortGetFreeHeapSize();
    print("queue of 10 x 16 bytes cost %u bytes\n",
          (unsigned)(f0 - f1));
    print("task with 256-word stack cost %u bytes\n",
          (unsigned)(f1 - f2));
    (void)q;

    void *block[6];
    for (int i = 0; i < 6; i++)
        block[i] = pvPortMalloc(1024);
    show("six 1 KB blocks");
    for (int i = 0; i < 6; i += 2)
        vPortFree(block[i]);
    show("freed 0, 2, 4");
    for (int i = 1; i < 6; i += 2)
        vPortFree(block[i]);
    show("freed 1, 3, 5");
    print("lowest free ever %u\n",
          (unsigned)xPortGetMinimumEverFreeHeapSize());
    vTaskSuspend(NULL);
}

int main(void)
{
    clock_init();
    uart_init();
    print("heap\n");
    xTaskCreate(report_task, "report", 256, NULL, 2, NULL);
    before_start = xPortGetFreeHeapSize();
    vTaskStartScheduler();
    for (;;) {
    }
}

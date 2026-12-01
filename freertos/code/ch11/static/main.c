/*
 * static - a FreeRTOS program with no heap at all. Every task, the
 * queue, the idle task and the timer service task live in memory the
 * program declares, so the linker knows the whole RAM budget and
 * nothing can fail to allocate at run time.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define STACK_WORDS 256
#define QUEUE_LEN   4

static StaticTask_t producer_tcb, consumer_tcb;
static StackType_t producer_stack[STACK_WORDS];
static StackType_t consumer_stack[STACK_WORDS];
static StaticQueue_t queue_struct;
static uint8_t queue_storage[QUEUE_LEN * sizeof(uint32_t)];
static QueueHandle_t numbers;

/* The kernel asks for its own two tasks' memory through these. */
void vApplicationGetIdleTaskMemory(StaticTask_t **tcb,
                                   StackType_t **stack,
                                   configSTACK_DEPTH_TYPE *words)
{
    static StaticTask_t idle_tcb;
    static StackType_t idle_stack[configMINIMAL_STACK_SIZE];
    *tcb = &idle_tcb;
    *stack = idle_stack;
    *words = configMINIMAL_STACK_SIZE;
}

void vApplicationGetTimerTaskMemory(StaticTask_t **tcb,
                                    StackType_t **stack,
                                    configSTACK_DEPTH_TYPE *words)
{
    static StaticTask_t timer_tcb;
    static StackType_t timer_stack[configTIMER_TASK_STACK_DEPTH];
    *tcb = &timer_tcb;
    *stack = timer_stack;
    *words = configTIMER_TASK_STACK_DEPTH;
}

static void producer_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (uint32_t n = 1; n <= 5; n++) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(100));
        xQueueSend(numbers, &n, portMAX_DELAY);
    }
    vTaskSuspend(NULL);
}

static void consumer_task(void *param)
{
    (void)param;
    for (;;) {
        uint32_t n;
        xQueueReceive(numbers, &n, portMAX_DELAY);
        print("%4lu got %lu\n", (unsigned long)xTaskGetTickCount(),
              (unsigned long)n);
    }
}

int main(void)
{
    clock_init();
    uart_init();
    print("static: TCB at %08lx, stack at %08lx\n",
          (unsigned long)(uintptr_t)&producer_tcb,
          (unsigned long)(uintptr_t)producer_stack);
    numbers = xQueueCreateStatic(QUEUE_LEN, sizeof(uint32_t),
                                 queue_storage, &queue_struct);
    xTaskCreateStatic(producer_task, "producer", STACK_WORDS, NULL,
                      2, producer_stack, &producer_tcb);
    xTaskCreateStatic(consumer_task, "consumer", STACK_WORDS, NULL,
                      1, consumer_stack, &consumer_tcb);
    vTaskStartScheduler();
    for (;;) {
    }
}

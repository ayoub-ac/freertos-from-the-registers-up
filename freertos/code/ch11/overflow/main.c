/*
 * overflow - a task with a 256-word (1 KB) stack calls a recursive
 * function two levels deeper every 50 ms; each level puts about 72
 * bytes on the stack. The high-water mark shrinks until the kernel's
 * check (configCHECK_FOR_STACK_OVERFLOW 2) catches the overflow at a
 * context switch. A 256-byte block allocated just before the task
 * sits below its stack; the hook counts how much of it was hit.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "clock.h"
#include "uart.h"
#include "print.h"
#include "rtos_hooks.h"

#define GUARD_SIZE 256

static uint8_t *guard;

/* noinline and the read after the call keep GCC from turning the
 * recursion into a loop: every level really gets its own frame. */
__attribute__((noinline))
static uint32_t descend(uint32_t depth)
{
    volatile uint8_t frame[64];         /* 64 bytes, all written */
    for (unsigned i = 0; i < sizeof frame; i++)
        frame[i] = (uint8_t)depth;
    uint32_t below = depth ? descend(depth - 1) : 0;
    return below + frame[depth % 64];
}

static void deep_task(void *param)
{
    (void)param;
    for (uint32_t depth = 2;; depth += 2) {
        descend(depth);
        print("depth %2lu: %3lu words never used\n",
              (unsigned long)depth,
              (unsigned long)uxTaskGetStackHighWaterMark(NULL));
        vTaskDelay(pdMS_TO_TICKS(50));  /* a context switch: check */
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    unsigned hit = 0;
    for (unsigned i = 0; i < GUARD_SIZE; i++)
        hit += guard[i] != 0x5a;
    print("STACK OVERFLOW in %s: %u bytes of the block below "
          "were overwritten\n", name, hit);
    rtos_halt();
}

int main(void)
{
    clock_init();
    uart_init();
    print("overflow\n");
    guard = pvPortMalloc(GUARD_SIZE);   /* the neighbour below */
    configASSERT(guard);
    for (unsigned i = 0; i < GUARD_SIZE; i++)
        guard[i] = 0x5a;
    xTaskCreate(deep_task, "deep", 256, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

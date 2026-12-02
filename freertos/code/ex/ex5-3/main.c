/*
 * switch-trace - watch the scheduler work. Three busy tasks share
 * priority 1 (C uses the FPU), H at priority 2 wakes every 5 ms, and
 * a trace hook records every task switch. After 30 ms the report task
 * prints the switches and the registers the port saved for A and C.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define MAX_SWITCHES 48

static struct { const char *name; unsigned long tick; }
    switches[MAX_SWITCHES];
static volatile unsigned n_switches;

/* Called by the kernel with the scheduler locked: record, no more. */
void trace_switch_in(const char *name, unsigned long tick)
{
    if (n_switches < MAX_SWITCHES) {
        switches[n_switches].name = name;
        switches[n_switches].tick = tick;
        n_switches++;
    }
}

static TaskHandle_t a, b, c, h;

static void busy_task(void *param)          /* tasks A and B */
{
    volatile uint32_t *count = param;
    for (;;)
        (*count)++;
}

static void float_task(void *param)         /* task C */
{
    volatile float *x = param;
    for (;;)
        *x = *x * 0.5f + 1.0f;
}

static void periodic_task(void *param)      /* task H */
{
    (void)param;
    for (;;)
        vTaskDelay(pdMS_TO_TICKS(5));
}

/* The registers the port saved when the task last stopped running:
 * r4-r11 and EXC_RETURN by PendSV (port.c), then s16-s31 if the task
 * used the FPU, then the frame the CPU stacked: r0-r3, r12, lr, pc,
 * xPSR (PM0214 §2.3.7). The TCB's first member points at r4. */
static void show_saved(const char *name, TaskHandle_t t,
                       void (*code)(void *))
{
    const uint32_t *sp = *(uint32_t *const *)t;
    uint32_t exc_return = sp[8];
    const uint32_t *frame = sp + 9 + ((exc_return & 0x10u) ? 0 : 16);
    print("%s: saved at %08lx, EXC_RETURN %08lx (%s frame)\n", name,
          (unsigned long)(uintptr_t)sp, (unsigned long)exc_return,
          (exc_return & 0x10u) ? "basic" : "FPU");
    print("%s: pc %08lx, task code at %08lx, xPSR %08lx\n", name,
          (unsigned long)frame[6], (unsigned long)(uintptr_t)code,
          (unsigned long)frame[7]);
    print("%s: r0 %08lx\n", name, (unsigned long)frame[0]);
}

static void report_task(void *param)
{
    (void)param;
    vTaskDelay(pdMS_TO_TICKS(30));
    vTaskSuspend(a);
    vTaskSuspend(b);
    vTaskSuspend(c);
    vTaskSuspend(h);
    unsigned n = n_switches;
    for (unsigned i = 0; i < n; i++)
        print("%2lu %s\n", switches[i].tick, switches[i].name);
    show_saved("A", a, busy_task);
    show_saved("C", c, float_task);
    vTaskSuspend(NULL);
}

static uint32_t count_a, count_b;
static float x_c = 1.0f;

int main(void)
{
    clock_init();
    uart_init();
    print("switch-trace\n");
    xTaskCreate(busy_task, "A", 128, &count_a, 1, &a);
    xTaskCreate(busy_task, "B", 128, &count_b, 1, &b);
    xTaskCreate(float_task, "C", 128, &x_c, 1, &c);
    xTaskCreate(periodic_task, "H", 128, NULL, 2, &h);
    xTaskCreate(report_task, "report", 256, NULL, 3, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

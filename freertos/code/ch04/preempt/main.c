/*
 * preempt - Chapter 1's superloop rebuilt as two tasks. The LED
 * task has the highest priority, so the half-second checksum no
 * longer delays it. 'c' runs the checksum, 's' prints each task's
 * stack high-water mark.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define PASSES 260                  /* as in Chapter 1 */

static TaskHandle_t led_handle, console_handle;

static uint32_t checksum(void)      /* as in Chapter 1 */
{
    uint32_t sum = 0;
    for (int pass = 0; pass < PASSES; pass++) {
        const uint32_t *p = (const uint32_t *)0x08000000u;
        for (uint32_t i = 0; i < 128 * 1024 / 4; i++)
            sum += p[i] ^ (uint32_t)pass;
    }
    return sum;
}

static void led_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(250));
        TickType_t late = xTaskGetTickCount() - last;
        GPIOA->ODR ^= GPIO_ODR_OD5;
        if (late > 0)
            print("LED late by %lu ms\n", (unsigned long)late);
    }
}

static void show_stack(const char *name, TaskHandle_t t)
{
    print("  %-8s %3lu words never used\n", name,
          (unsigned long)uxTaskGetStackHighWaterMark(t));
}

static void console_task(void *param)
{
    (void)param;
    for (;;) {
        int c = uart_getc_nonblock();
        if (c == 'c') {
            TickType_t start = xTaskGetTickCount();
            uint32_t sum = checksum();
            print("%lu checksum %08lx took %lu ms\n",
                  (unsigned long)xTaskGetTickCount(),
                  (unsigned long)sum,
                  (unsigned long)(xTaskGetTickCount() - start));
        } else if (c == 's') {
            print("stack high-water marks:\n");
            show_stack("led", led_handle);
            show_stack("console", console_handle);
            show_stack("IDLE", xTaskGetIdleTaskHandle());
        }
        vTaskDelay(pdMS_TO_TICKS(10));      /* poll 100 times a s */
    }
}

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    /* PA5 (LD2) as output: MODER5 = 01 (reset value 11, analog). */
    GPIOA->MODER = (GPIOA->MODER & ~(3u << 10)) | (1u << 10);
    print("preempt: type c for a checksum, s for stacks\n");

    xTaskCreate(led_task, "led", 256, NULL, 3, &led_handle);
    xTaskCreate(console_task, "console", 256, NULL, 1,
                &console_handle);
    vTaskStartScheduler();
    for (;;) {
    }
}

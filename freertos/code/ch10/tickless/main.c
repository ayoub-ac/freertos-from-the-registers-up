/*
 * tickless - one task wakes every 200 ms; the rest of the time the
 * CPU has nothing to do. Built with configUSE_TICKLESS_IDLE 1 (see
 * this folder's FreeRTOSConfig.h), the kernel stops the 1 ms tick
 * while it sleeps. The program counts SysTick interrupts and sleeps
 * to show the difference.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

volatile uint32_t systick_irqs, sleeps, slept_ticks;

void xPortSysTickHandler(void);

void SysTick_Handler(void)          /* count, then the port's work */
{
    systick_irqs++;
    xPortSysTickHandler();
}

static void blink_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (int i = 1;; i++) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(200));
        GPIOA->ODR ^= GPIO_ODR_OD5;
        if (i % 5 == 0) {
            print("%4lu ms: %lu SysTick interrupts, %lu sleeps, "
                  "%lu ticks asleep\n",
                  (unsigned long)xTaskGetTickCount(),
                  (unsigned long)systick_irqs, (unsigned long)sleeps,
                  (unsigned long)slept_ticks);
            systick_irqs = sleeps = slept_ticks = 0;
        }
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
    print("tickless\n");
    xTaskCreate(blink_task, "blink", 256, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

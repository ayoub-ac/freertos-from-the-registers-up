/*
 * timers - software timers instead of tasks:
 *   "blink"     auto-reload, 500 ms: toggles the blue LED
 *   "backlight" one-shot, 2 s: B1 turns the orange LED on and
 *               restarts this timer; when it expires, the LED goes
 *               off
 * The button ISR restarts the timer and defers its message to the
 * timer service task with xTimerPendFunctionCallFromISR().
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static TimerHandle_t blink, backlight;

static void blink_cb(TimerHandle_t t)
{
    (void)t;
    GPIOD->ODR ^= GPIO_ODR_OD15;
}

static void backlight_cb(TimerHandle_t t)
{
    (void)t;
    GPIOD->BSRR = GPIO_BSRR_BR13;           /* orange off */
    print("%4lu backlight off\n", (unsigned long)xTaskGetTickCount());
}

/* Runs in the timer service task, not in the ISR. */
static void report_press(void *unused, uint32_t tick)
{
    (void)unused;
    print("%4lu button: backlight on for 2 s\n", (unsigned long)tick);
}

void EXTI0_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    EXTI->PR = EXTI_PR_PR0;
    GPIOD->BSRR = GPIO_BSRR_BS13;           /* orange on */
    xTimerResetFromISR(backlight, &woken);
    xTimerPendFunctionCallFromISR(report_press, NULL,
                                  xTaskGetTickCountFromISR(), &woken);
    portYIELD_FROM_ISR(woken);
}

static void button_init(void)               /* as in Chapter 7 */
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    GPIOA->MODER &= ~GPIO_MODER_MODER0;
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI0;
    EXTI->RTSR |= EXTI_RTSR_TR0;
    EXTI->IMR |= EXTI_IMR_MR0;
    NVIC_SetPriority(EXTI0_IRQn, 6);
    NVIC_EnableIRQ(EXTI0_IRQn);
}

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    (void)RCC->AHB1ENR;
    GPIOD->MODER |= (1u << 26) | (1u << 30);    /* PD13, PD15 out */
    print("timers: press B1\n");

    blink = xTimerCreate("blink", pdMS_TO_TICKS(500), pdTRUE,
                         NULL, blink_cb);
    backlight = xTimerCreate("backlight", pdMS_TO_TICKS(2000),
                             pdFALSE, NULL, backlight_cb);
    configASSERT(blink && backlight);
    xTimerStart(blink, 0);      /* queued until the scheduler runs */
    button_init();
    vTaskStartScheduler();
    for (;;) {
    }
}

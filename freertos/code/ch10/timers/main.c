/*
 * timers - software timers instead of tasks:
 *   "heartbeat" auto-reload, 1 s: prints the tick count
 *   "backlight" one-shot, 2 s: B1 turns LD2 on and restarts this
 *               timer; when it expires, LD2 goes off
 * The button ISR restarts the timer and defers its message to the
 * timer service task with xTimerPendFunctionCallFromISR().
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static TimerHandle_t heartbeat, backlight;

static void heartbeat_cb(TimerHandle_t t)
{
    (void)t;
    print("%4lu heartbeat\n", (unsigned long)xTaskGetTickCount());
}

static void backlight_cb(TimerHandle_t t)
{
    (void)t;
    GPIOA->BSRR = GPIO_BSRR_BR5;            /* LD2 off */
    print("%4lu backlight off\n", (unsigned long)xTaskGetTickCount());
}

/* Runs in the timer service task, not in the ISR. */
static void report_press(void *unused, uint32_t tick)
{
    (void)unused;
    print("%4lu button: backlight on for 2 s\n", (unsigned long)tick);
}

void EXTI15_10_IRQHandler(void)            /* B1: line 13 */
{
    BaseType_t woken = pdFALSE;
    if (!(EXTI->PR1 & EXTI_PR1_PIF13))
        return;
    EXTI->PR1 = EXTI_PR1_PIF13;
    GPIOA->BSRR = GPIO_BSRR_BS5;            /* LD2 on */
    xTimerResetFromISR(backlight, &woken);
    xTimerPendFunctionCallFromISR(report_press, NULL,
                                  xTaskGetTickCountFromISR(), &woken);
    portYIELD_FROM_ISR(woken);
}

static void button_init(void)               /* as in Chapter 7 */
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    GPIOC->MODER &= ~GPIO_MODER_MODE13;
    GPIOC->PUPDR = (GPIOC->PUPDR & ~GPIO_PUPDR_PUPD13)
                 | GPIO_PUPDR_PUPD13_1;
    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3]
                         & ~SYSCFG_EXTICR4_EXTI13)
                      | SYSCFG_EXTICR4_EXTI13_PC;
    EXTI->RTSR1 |= EXTI_RTSR1_RT13;
    EXTI->PR1 = EXTI_PR1_PIF13;
    EXTI->IMR1 |= EXTI_IMR1_IM13;
    NVIC_SetPriority(EXTI15_10_IRQn, 6);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    /* PA5 (LD2) as output: MODER5 = 01 (reset value 11, analog). */
    GPIOA->MODER = (GPIOA->MODER & ~(3u << 10)) | (1u << 10);
    print("timers: press B1\n");

    heartbeat = xTimerCreate("heartbeat", pdMS_TO_TICKS(1000),
                             pdTRUE, NULL, heartbeat_cb);
    backlight = xTimerCreate("backlight", pdMS_TO_TICKS(2000),
                             pdFALSE, NULL, backlight_cb);
    configASSERT(heartbeat && backlight);
    xTimerStart(heartbeat, 0);  /* queued until the scheduler runs */
    button_init();
    vTaskStartScheduler();
    for (;;) {
    }
}

/*
 * button-isr - the user button B1 (PC13) interrupts through EXTI
 * line 13. The ISR does two things: clear the request and send the
 * tick count to a queue. A task does the rest: debounce, count,
 * toggle LD2.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define DEBOUNCE pdMS_TO_TICKS(50)

static QueueHandle_t press_q;

/* EXTI lines 10 to 15 share one vector; B1 is line 13. */
void EXTI15_10_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (!(EXTI->PR1 & EXTI_PR1_PIF13))
        return;
    EXTI->PR1 = EXTI_PR1_PIF13;             /* write 1 to clear */
    TickType_t now = xTaskGetTickCountFromISR();
    xQueueSendFromISR(press_q, &now, &woken);
    portYIELD_FROM_ISR(woken);
}

static void button_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    GPIOC->MODER &= ~GPIO_MODER_MODE13;     /* PC13 input */
    GPIOC->PUPDR = (GPIOC->PUPDR & ~GPIO_PUPDR_PUPD13)
                 | GPIO_PUPDR_PUPD13_1;     /* pull-down */
    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3]
                         & ~SYSCFG_EXTICR4_EXTI13)
                      | SYSCFG_EXTICR4_EXTI13_PC;  /* PC13 */
    EXTI->RTSR1 |= EXTI_RTSR1_RT13;         /* rising edge */
    EXTI->PR1 = EXTI_PR1_PIF13;             /* drop a stale edge */
    EXTI->IMR1 |= EXTI_IMR1_IM13;
    NVIC_SetPriority(EXTI15_10_IRQn, 6); /* 5..15: FromISR ok */
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

static void button_task(void *param)
{
    (void)param;
    TickType_t last = 0;
    uint32_t presses = 0, bounces = 0;
    for (;;) {
        TickType_t t;
        xQueueReceive(press_q, &t, portMAX_DELAY);
        if (presses && t - last < DEBOUNCE) {
            bounces++;
            continue;
        }
        last = t;
        GPIOA->ODR ^= GPIO_ODR_OD5;
        print("press %lu at %lu ms (%lu bounces ignored)\n",
              (unsigned long)++presses, (unsigned long)t,
              (unsigned long)bounces);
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
    press_q = xQueueCreate(8, sizeof(TickType_t));
    configASSERT(press_q);
    button_init();
    print("button-isr: press B1\n");
    xTaskCreate(button_task, "button", 256, NULL, 2, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

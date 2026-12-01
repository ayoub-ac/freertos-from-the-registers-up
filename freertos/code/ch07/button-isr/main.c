/*
 * button-isr - the user button (PA0) interrupts through EXTI line 0.
 * The ISR does two things: clear the request and send the tick count
 * to a queue. A task does the rest: debounce, count, toggle the
 * orange LED.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

#define DEBOUNCE pdMS_TO_TICKS(50)

static QueueHandle_t press_q;

void EXTI0_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    EXTI->PR = EXTI_PR_PR0;                 /* write 1 to clear */
    TickType_t now = xTaskGetTickCountFromISR();
    xQueueSendFromISR(press_q, &now, &woken);
    portYIELD_FROM_ISR(woken);
}

static void button_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    GPIOA->MODER &= ~GPIO_MODER_MODER0;     /* PA0 input */
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI0; /* line 0 = PA0 */
    EXTI->RTSR |= EXTI_RTSR_TR0;            /* rising edge */
    EXTI->IMR |= EXTI_IMR_MR0;
    NVIC_SetPriority(EXTI0_IRQn, 6);    /* 5..15 may use FromISR */
    NVIC_EnableIRQ(EXTI0_IRQn);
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
        GPIOD->ODR ^= GPIO_ODR_OD13;
        print("press %lu at %lu ms (%lu bounces ignored)\n",
              (unsigned long)++presses, (unsigned long)t,
              (unsigned long)bounces);
    }
}

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    (void)RCC->AHB1ENR;
    GPIOD->MODER |= 1u << 26;               /* PD13 output */
    press_q = xQueueCreate(8, sizeof(TickType_t));
    configASSERT(press_q);
    button_init();
    print("button-isr: press B1\n");
    xTaskCreate(button_task, "button", 256, NULL, 2, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

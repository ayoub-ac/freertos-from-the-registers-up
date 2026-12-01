/*
 * two-tasks - the first FreeRTOS program: two tasks blink two LEDs at
 * different rates and print the tick count when they toggle.
 */
#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

struct blinker {
    uint32_t pin;           /* PD12 green, PD14 red */
    TickType_t half_period; /* ticks between toggles */
};

static void blink_task(void *param)
{
    const struct blinker *b = param;
    for (;;) {
        GPIOD->ODR ^= 1u << b->pin;
        print("%lu %s\n", (unsigned long)xTaskGetTickCount(),
              pcTaskGetName(NULL));
        vTaskDelay(b->half_period);
    }
}

static const struct blinker green = { 12, pdMS_TO_TICKS(250) };
static const struct blinker red   = { 14, pdMS_TO_TICKS(400) };

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    (void)RCC->AHB1ENR;
    GPIOD->MODER |= (1u << 24) | (1u << 28);    /* PD12, PD14 out */
    print("two-tasks\n");

    xTaskCreate(blink_task, "green", 256, (void *)&green, 1, NULL);
    xTaskCreate(blink_task, "red", 256, (void *)&red, 1, NULL);
    vTaskStartScheduler();
    for (;;) {      /* reached only if the idle task cannot start */
    }
}

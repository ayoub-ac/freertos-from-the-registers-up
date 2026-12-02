/*
 * two-tasks - the first FreeRTOS program: two tasks share one
 * function. "green" toggles LD2 every 250 ms, "beat" only prints,
 * every 400 ms; both print the tick count each time.
 */
#include "FreeRTOS.h"
#include "task.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

struct blinker {
    uint32_t mask;          /* ODR bits to toggle; 0 for none */
    TickType_t half_period; /* ticks between toggles */
};

static void blink_task(void *param)
{
    const struct blinker *b = param;
    for (;;) {
        GPIOA->ODR ^= b->mask;
        print("%lu %s\n", (unsigned long)xTaskGetTickCount(),
              pcTaskGetName(NULL));
        vTaskDelay(b->half_period);
    }
}

static const struct blinker green = { GPIO_ODR_OD5,
                                      pdMS_TO_TICKS(250) };
static const struct blinker beat = { 0, pdMS_TO_TICKS(400) };

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    /* PA5 (LD2) as output: MODER5 = 01 (reset value 11, analog). */
    GPIOA->MODER = (GPIOA->MODER & ~(3u << 10)) | (1u << 10);
    print("two-tasks\n");

    xTaskCreate(blink_task, "green", 256, (void *)&green, 1, NULL);
    xTaskCreate(blink_task, "beat", 256, (void *)&beat, 1, NULL);
    vTaskStartScheduler();
    for (;;) {      /* reached only if the idle task cannot start */
    }
}

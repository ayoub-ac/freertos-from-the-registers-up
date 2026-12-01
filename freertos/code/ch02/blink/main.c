/*
 * blink - the green LED (LD4, PD12) of the STM32F4 Discovery blinks
 * from a busy-wait loop on the 16 MHz HSI clock the chip starts on.
 * No RTOS yet: this is the program FreeRTOS will improve on.
 */
#include "stm32f4xx.h"

static void delay(volatile uint32_t n)
{
    while (n--) {
    }
}

int main(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    (void)RCC->AHB1ENR;
    GPIOD->MODER = (GPIOD->MODER & ~GPIO_MODER_MODER12)
                 | GPIO_MODER_MODER12_0;            /* output */

    for (;;) {
        GPIOD->ODR ^= GPIO_ODR_OD12;
        delay(400000);
    }
}

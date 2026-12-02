/*
 * blink - the green LED (LD2, PA5) of the NUCLEO-G431RB blinks from
 * a busy-wait loop on the 16 MHz HSI16 clock the chip starts on.
 * No RTOS yet: this is the program FreeRTOS will improve on.
 */
#include "stm32g4xx.h"

static void delay(volatile uint32_t n)
{
    while (n--) {
    }
}

int main(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODE5)
                 | GPIO_MODER_MODE5_0;              /* output */

    for (;;) {
        GPIOA->ODR ^= GPIO_ODR_OD5;
        delay(400000);
    }
}

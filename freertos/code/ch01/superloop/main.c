/*
 * superloop - no RTOS: one loop does three jobs in turn. The green
 * LED should change every 250 ms. Typing 'c' starts a checksum of
 * the flash that takes about half a second, and the LED waits for it.
 */
#include <stdint.h>
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static volatile uint32_t ms;            /* counted by SysTick */

void SysTick_Handler(void)
{
    ms++;
}

/* Job 3: add up the 128 KB of flash PASSES times, about half a
 * second at 170 MHz. */
#define PASSES 260

static uint32_t checksum(void)
{
    uint32_t sum = 0;
    for (int pass = 0; pass < PASSES; pass++) {
        const uint32_t *p = (const uint32_t *)0x08000000u;
        for (uint32_t i = 0; i < 128 * 1024 / 4; i++)
            sum += p[i] ^ (uint32_t)pass;
    }
    return sum;
}

int main(void)
{
    clock_init();
    uart_init();
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    /* PA5 (LD2) as output: MODER5 = 01 (reset value 11, analog). */
    GPIOA->MODER = (GPIOA->MODER & ~(3u << 10)) | (1u << 10);
    SysTick_Config(SYSCLK_HZ / 1000);           /* 1 ms interrupt */
    print("superloop: type c for a checksum\n");

    uint32_t next = 250;
    for (;;) {
        /* Job 1: the LED, every 250 ms. */
        if ((int32_t)(ms - next) >= 0) {
            uint32_t late = ms - next;
            GPIOA->ODR ^= GPIO_ODR_OD5;
            if (late > 0)
                print("%lu LED late by %lu ms\n",
                      (unsigned long)ms, (unsigned long)late);
            next = ms + 250;
        }
        /* Job 2: the console. Job 3 runs inside it. */
        int c = uart_getc_nonblock();
        if (c == 'c') {
            uint32_t start = ms;
            uint32_t sum = checksum();
            print("%lu checksum %08lx took %lu ms\n",
                  (unsigned long)ms, (unsigned long)sum,
                  (unsigned long)(ms - start));
        }
    }
}

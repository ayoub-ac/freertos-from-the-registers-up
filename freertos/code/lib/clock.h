/* clock.h - 168 MHz system clock from the 8 MHz HSE (Chapter 2). */
#ifndef CLOCK_H
#define CLOCK_H

#define SYSCLK_HZ 168000000u    /* core, AHB, SysTick */
#define APB1_HZ    42000000u    /* USART2-5, I2C, SPI2/3 */
#define APB2_HZ    84000000u    /* USART1/6, SPI1, SYSCFG */
#define TIMCLK1_HZ 84000000u    /* TIM2-7, TIM12-14: 2 x APB1 */

void clock_init(void);

#endif

/*
 * uart.c - polled USART2 console (RM0090 §30). Needs clock_init():
 * the baud rate is computed for APB1 = 42 MHz.
 */
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"

#define BAUD 115200u

void uart_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;

    /* PA2 and PA3: alternate function 7 (USART2), DS8626 Table 9. */
    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~(0xFFu << 8)) | (0x77u << 8);
    /* A pull-up on PA3 (RX) keeps an unconnected line idle-high. */
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3u << 6)) | (1u << 6);
    GPIOA->MODER = (GPIOA->MODER & ~(0xFu << 4)) | (0xAu << 4);

    /* 16x oversampling: BRR = 42 MHz / 115200 = 364.6, rounded to
     * 365 (0x16D): 115068 baud, 0.11 % slow (RM0090 §30.3.4). */
    USART2->BRR = (APB1_HZ + BAUD / 2) / BAUD;
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void uart_putc(char c)
{
    while (!(USART2->SR & USART_SR_TXE)) {
    }
    USART2->DR = (uint8_t)c;
}

void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s++);
    }
}

int uart_getc_nonblock(void)
{
    if (!(USART2->SR & USART_SR_RXNE))
        return -1;
    return (int)(USART2->DR & 0xFFu);
}

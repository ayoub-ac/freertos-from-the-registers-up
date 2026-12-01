/*
 * clock.c - bring the STM32F407 from the 16 MHz HSI it resets on to
 * 168 MHz from the Discovery's 8 MHz HSE (RM0090 §7.2, §7.3).
 *   PLL: 8 MHz / M 8 = 1 MHz in, x N 336 = 336 MHz VCO,
 *        / P 2 = 168 MHz SYSCLK, / Q 7 = 48 MHz for USB and SDIO.
 *   AHB / 1 = 168 MHz, APB1 / 4 = 42 MHz, APB2 / 2 = 84 MHz.
 */
#include "stm32f4xx.h"
#include "clock.h"

void clock_init(void)
{
    /* 168 MHz needs voltage scale 1 (the reset value on the F407)
     * and 5 flash wait states at 2.7-3.6 V (RM0090 §3.5.1, Table
     * 11). Raise the wait states before the clock. */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_VOS;
    FLASH->ACR = FLASH_ACR_LATENCY_5WS | FLASH_ACR_PRFTEN
               | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)) {
    }

    RCC->PLLCFGR = (8u << RCC_PLLCFGR_PLLM_Pos)
                 | (336u << RCC_PLLCFGR_PLLN_Pos)
                 | (0u << RCC_PLLCFGR_PLLP_Pos)     /* 0 means / 2 */
                 | (7u << RCC_PLLCFGR_PLLQ_Pos)
                 | RCC_PLLCFGR_PLLSRC_HSE;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {
    }

    RCC->CFGR = RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV4
              | RCC_CFGR_PPRE2_DIV2 | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }
}

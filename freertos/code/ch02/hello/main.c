/*
 * hello - the bare-metal base every later program starts from:
 * 168 MHz clock, the USART2 console, print(), and a SysTick
 * millisecond count. It reports the clock set-up it reads back.
 */
#include <stdint.h>
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

static volatile uint32_t ms;

void SysTick_Handler(void)
{
    ms++;
}

int main(void)
{
    clock_init();
    uart_init();
    SysTick_Config(SYSCLK_HZ / 1000);

    uint32_t pll = RCC->PLLCFGR;
    uint32_t m = pll & RCC_PLLCFGR_PLLM;
    uint32_t n = (pll & RCC_PLLCFGR_PLLN) >> RCC_PLLCFGR_PLLN_Pos;
    uint32_t p = 2 * (((pll & RCC_PLLCFGR_PLLP) >>
                       RCC_PLLCFGR_PLLP_Pos) + 1);
    print("hello from the STM32F407\n");
    print("PLL: 8 MHz / %lu * %lu / %lu = %lu MHz\n",
          (unsigned long)m, (unsigned long)n, (unsigned long)p,
          (unsigned long)(8 * n / m / p));
    print("clock source: %s\n",
          (RCC->CFGR & RCC_CFGR_SWS) == RCC_CFGR_SWS_PLL ? "PLL"
                                                         : "not PLL");
    print("flash wait states: %lu\n",
          (unsigned long)(FLASH->ACR & FLASH_ACR_LATENCY));

    for (uint32_t next = 1000;; ) {
        if ((int32_t)(ms - next) >= 0) {
            print("uptime %lu s\n", (unsigned long)(ms / 1000));
            next += 1000;
        }
    }
}

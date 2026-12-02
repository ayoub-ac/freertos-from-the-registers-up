/*
 * adc-share - two tasks share ADC1 through the driver's mutex:
 *   "climate" reads the chip's temperature sensor every 500 ms
 *   "supply"  measures VREF+ with VREFINT every 700 ms; its third
 *            reading switches the ADC's clock off first, the way a
 *            peripheral can stop answering, so the driver times out
 * Output goes through the DMA console.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "uart.h"
#include "console_dma.h"
#include "adc.h"

static volatile uint32_t vref_mv = 3250;     /* VREF+, latest */

static void climate_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(500));
        uint16_t raw;
        int r = adc_read(ADC_CH_TEMP, &raw);
        if (r) {
            console_print("%5lu climate: %s\n",
                          (unsigned long)xTaskGetTickCount(),
                          adc_error(r));
            continue;
        }
        int32_t t = adc_temp_c100(raw, vref_mv);
        uint32_t ta = (uint32_t)(t < 0 ? -t : t);
        console_print("%5lu climate: %s%lu.%02lu C (raw %u)\n",
                      (unsigned long)xTaskGetTickCount(),
                      t < 0 ? "-" : "", (unsigned long)(ta / 100),
                      (unsigned long)(ta % 100), raw);
    }
}

static void supply_task(void *param)
{
    (void)param;
    for (int n = 1;; n++) {
        vTaskDelay(pdMS_TO_TICKS(700));
        if (n == 3)                         /* inject the fault */
            RCC->AHB2ENR &= ~RCC_AHB2ENR_ADC12EN;
        uint16_t raw;
        int r = adc_read(ADC_CH_VREFINT, &raw);
        RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;
        if (r) {
            console_print("%5lu supply: %s\n",
                          (unsigned long)xTaskGetTickCount(),
                          adc_error(r));
            continue;
        }
        vref_mv = adc_vref_mv(raw);
        console_print("%5lu supply: VREF+ %lu mV (raw %u)\n",
                      (unsigned long)xTaskGetTickCount(),
                      (unsigned long)vref_mv, raw);
    }
}

int main(void)
{
    clock_init();
    uart_init();
    console_dma_init();
    adc_init();
    uart_puts("adc-share\n");
    xTaskCreate(climate_task, "climate", 256, NULL, 2, NULL);
    xTaskCreate(supply_task, "supply", 256, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

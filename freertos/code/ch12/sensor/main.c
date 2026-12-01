/*
 * sensor - two tasks share I2C1 through the driver's mutex:
 *   "climate" reads a Si7021 (address 0x40) every 500 ms: start a
 *            conversion, sleep while the sensor measures, read it
 *   "probe"  asks the board's CS43L22 audio DAC (address 0x4A) for
 *            its ID every 700 ms; held in reset, it does not answer
 * Output goes through the DMA console.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "clock.h"
#include "uart.h"
#include "console_dma.h"
#include "i2c.h"

#define SI7021      0x40
#define CS43L22     0x4A
#define MEASURE_RH  0xF5    /* no-hold mode: the bus stays free */
#define READ_T      0xE0    /* the temperature of that conversion */

static int read16(uint16_t *code)       /* MSB, LSB; no checksum */
{
    uint8_t raw[2];
    int r = i2c_read(SI7021, raw, 2);
    if (!r)
        *code = (uint16_t)(raw[0] << 8 | raw[1]);
    return r;
}

/* One conversion gives both values. An RH measurement includes a
 * temperature measurement: up to 12 + 10.8 ms at the default 12-bit
 * RH and 14-bit T (Si7021 datasheet, Table 2). */
static int si7021_read(uint16_t *rh_code, uint16_t *t_code)
{
    uint8_t cmd = MEASURE_RH;
    int r = i2c_write(SI7021, &cmd, 1);
    if (r)
        return r;
    vTaskDelay(pdMS_TO_TICKS(23));      /* other tasks run */
    if ((r = read16(rh_code)) != 0)
        return r;
    cmd = READ_T;
    if ((r = i2c_write(SI7021, &cmd, 1)) != 0)
        return r;
    return read16(t_code);
}

static void climate_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(500));
        uint16_t t_code, rh_code;
        int r = si7021_read(&rh_code, &t_code);
        if (r) {
            console_print("%5lu climate: %s\n",
                          (unsigned long)xTaskGetTickCount(),
                          i2c_error(r));
            continue;
        }
        /* T = 175.72 * code / 65536 - 46.85 C,
         * RH = 125 * code / 65536 - 6 %, in hundredths and tenths,
         * rounded (+ 32768 before the shift); RH kept in 0..100 %. */
        int32_t t = (int32_t)((17572u * t_code + 32768u) >> 16)
                  - 4685;
        int32_t rh = (int32_t)((1250u * rh_code + 32768u) >> 16) - 60;
        rh = rh < 0 ? 0 : rh > 1000 ? 1000 : rh;
        uint32_t ta = (uint32_t)(t < 0 ? -t : t);
        console_print("%5lu climate: %s%lu.%02lu C, %ld.%ld %%RH\n",
                      (unsigned long)xTaskGetTickCount(),
                      t < 0 ? "-" : "", (unsigned long)(ta / 100),
                      (unsigned long)(ta % 100),
                      (long)(rh / 10), (long)(rh % 10));
    }
}

static void probe_task(void *param)
{
    (void)param;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(700));
        uint8_t reg = 0x01, id;             /* chip ID register */
        int r = i2c_write(CS43L22, &reg, 1);
        if (!r)
            r = i2c_read(CS43L22, &id, 1);
        if (r)
            console_print("%5lu probe: 0x4A %s\n",
                          (unsigned long)xTaskGetTickCount(),
                          i2c_error(r));
        else
            console_print("%5lu probe: 0x4A id %02x\n",
                          (unsigned long)xTaskGetTickCount(), id);
    }
}

int main(void)
{
    clock_init();
    uart_init();
    console_dma_init();
    i2c_init();
    uart_puts("sensor\n");
    xTaskCreate(climate_task, "climate", 256, NULL, 2, NULL);
    xTaskCreate(probe_task, "probe", 256, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

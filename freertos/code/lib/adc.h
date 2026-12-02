/* adc.h - ADC1 for several tasks: one conversion at a time, the
 * caller sleeps until end of conversion (Chapter 12). */
#ifndef ADC_H
#define ADC_H

#include <stdint.h>

#define ADC_CH_TEMP     16u     /* temperature sensor */
#define ADC_CH_VREFINT  18u     /* internal reference */

enum { ADC_OK = 0, ADC_TIMEOUT = -1, ADC_BUSY = -2 };

void adc_init(void);            /* after the scheduler-free set-up */
int adc_read(uint32_t channel, uint16_t *raw);
int32_t adc_temp_c100(uint16_t ts_raw, uint32_t vref_mv);
uint32_t adc_vref_mv(uint16_t vref_raw);
const char *adc_error(int r);

#endif

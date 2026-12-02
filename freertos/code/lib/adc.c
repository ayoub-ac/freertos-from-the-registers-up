/*
 * adc.c - ADC1 shared by several tasks (Chapter 12). The driver
 * holds a mutex for one whole reading; the caller sleeps until the
 * end-of-conversion interrupt gives it a task notification.
 * Power-up order: RM0440 §21.4.6 to §21.4.9 (deep power-down,
 * regulator, calibration, enable).
 */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stm32g4xx.h"
#include "clock.h"
#include "adc.h"

#define READ_TIMEOUT pdMS_TO_TICKS(5)

/* Factory calibration, taken with VREF+ = 3.0 V (DS12589 §3.18,
 * Tables 5 and 6). */
#define CAL16(addr) (*(const volatile uint16_t *)(addr))
#define TS_CAL1   CAL16(0x1FFF75A8u)          /* at 30 C */
#define TS_CAL2   CAL16(0x1FFF75CAu)          /* at 130 C */
#define VREF_CAL  CAL16(0x1FFF75AAu)
#define CAL_MV    3000u

/* CR bits that start an action when written 1: never write them
 * back by accident with a read-modify-write. */
#define CR_ACTIONS (ADC_CR_ADCAL | ADC_CR_JADSTP | ADC_CR_ADSTP \
                    | ADC_CR_JADSTART | ADC_CR_ADSTART           \
                    | ADC_CR_ADDIS | ADC_CR_ADEN)

static SemaphoreHandle_t lock;
static TaskHandle_t waiting;

static void cr_set(uint32_t clear, uint32_t set)
{
    ADC1->CR = (ADC1->CR & ~(CR_ACTIONS | clear)) | set;
}

static void delay_cycles(uint32_t n)     /* DWT, before the kernel */
{
    uint32_t start = DWT->CYCCNT;
    while (DWT->CYCCNT - start < n) {
    }
}

void ADC1_2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (ADC1->ISR & ADC_ISR_EOC) {
        ADC1->IER &= ~ADC_IER_EOCIE;    /* the task reads DR */
        if (waiting)
            vTaskNotifyGiveFromISR(waiting, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

void adc_init(void)
{
    lock = xSemaphoreCreateMutex();
    configASSERT(lock);
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;
    (void)RCC->AHB2ENR;

    /* ADC clock HCLK / 4 = 42.5 MHz (CKMODE = 11); internal
     * channels on: temperature sensor and VREFINT. */
    ADC12_COMMON->CCR = (ADC12_COMMON->CCR & ~ADC_CCR_CKMODE)
                      | ADC_CCR_CKMODE | ADC_CCR_VSENSESEL
                      | ADC_CCR_VREFEN;
    cr_set(ADC_CR_DEEPPWD, 0);              /* leave deep sleep */
    cr_set(0, ADC_CR_ADVREGEN);             /* regulator on */
    delay_cycles(20 * (SYSCLK_HZ / 1000000));   /* tADCVREG_STUP */
    cr_set(ADC_CR_ADCALDIF, ADC_CR_ADCAL);  /* calibrate */
    while (ADC1->CR & ADC_CR_ADCAL) {
    }
    delay_cycles(SYSCLK_HZ / 1000000);      /* >= 4 ADC clocks */
    ADC1->ISR = ADC_ISR_ADRDY;
    cr_set(0, ADC_CR_ADEN);
    while (!(ADC1->ISR & ADC_ISR_ADRDY)) {
    }
    /* 640.5 ADC clocks = 15 us of sampling for both internal
     * channels; the sensor needs at least 5 us (DS12589 §5.3.23,
     * Table 75). */
    ADC1->SMPR2 = (7u << ADC_SMPR2_SMP16_Pos)
                | (7u << ADC_SMPR2_SMP18_Pos);
    NVIC_SetPriority(ADC1_2_IRQn, 6);
    NVIC_EnableIRQ(ADC1_2_IRQn);
}

/* One conversion; the caller holds the lock. */
static int convert(uint16_t *raw)
{
    waiting = xTaskGetCurrentTaskHandle();
    ulTaskNotifyTake(pdTRUE, 0);            /* drop a stale wake-up */
    ADC1->ISR = ADC_ISR_EOC | ADC_ISR_OVR;
    ADC1->IER |= ADC_IER_EOCIE;
    cr_set(0, ADC_CR_ADSTART);
    uint32_t done = ulTaskNotifyTake(pdTRUE, READ_TIMEOUT);
    waiting = NULL;
    if (!done) {
        ADC1->IER &= ~ADC_IER_EOCIE;
        return ADC_TIMEOUT;
    }
    *raw = (uint16_t)ADC1->DR;              /* reading clears EOC */
    return ADC_OK;
}

int adc_read(uint32_t channel, uint16_t *raw)
{
    if (xSemaphoreTake(lock, pdMS_TO_TICKS(50)) != pdTRUE)
        return ADC_BUSY;
    ADC1->SQR1 = channel << ADC_SQR1_SQ1_Pos;   /* one conversion */
    /* ES0431 §2.5.9: a conversion more than 1 ms after the last one
     * may be wrong; convert twice and keep the second. */
    int r = convert(raw);
    if (r == ADC_OK)
        r = convert(raw);
    xSemaphoreGive(lock);
    return r;
}

/* Temperature in hundredths of a degree: two-point line through the
 * factory values, the reading first scaled to the 3.0 V of the
 * calibration (RM0440 §21.4.31). */
int32_t adc_temp_c100(uint16_t ts_raw, uint32_t vref_mv)
{
    int32_t ts = (int32_t)((ts_raw * vref_mv + CAL_MV / 2) / CAL_MV);
    return (ts - TS_CAL1) * 10000 / (TS_CAL2 - TS_CAL1) + 3000;
}

/* VREF+, the ADC reference, from VREFINT: VREF+ x raw = 3.0 V x
 * VREF_CAL (RM0440 §21.4.33). On the board VREF+ is the 3.25 V
 * TL1431 reference or VDD, set by JP8 (UM2505 §7.6.3). */
uint32_t adc_vref_mv(uint16_t vref_raw)
{
    if (vref_raw == 0)
        return 0;
    return (CAL_MV * VREF_CAL + vref_raw / 2u) / vref_raw;
}

const char *adc_error(int r)
{
    return r == ADC_TIMEOUT ? "timeout"
         : r == ADC_BUSY    ? "busy" : "ok";
}

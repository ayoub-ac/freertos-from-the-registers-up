/* FreeRTOSConfig.h for top: the book's settings plus run-time
 * statistics. TIM2, a 32-bit timer, counts microseconds; the kernel
 * reads it at every context switch and charges the elapsed time to
 * the task that was running. */
#ifndef TOP_CONFIG_H
#define TOP_CONFIG_H

#include "../../common/FreeRTOSConfig.h"

#define configUSE_TRACE_FACILITY        1   /* uxTaskGetSystemState */
#define configGENERATE_RUN_TIME_STATS   1
void runtime_timer_init(void);
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() runtime_timer_init()
#define portGET_RUN_TIME_COUNTER_VALUE()        (TIM2->CNT)

#include "stm32g4xx.h"

#endif

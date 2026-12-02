/* FreeRTOSConfig.h for tickless: the book's settings with the tick
 * stopped while the idle task sleeps. SysTick_Handler is this
 * program's own (it counts, then calls the port's handler), so the
 * port's handler keeps its own name here. */
#ifndef TICKLESS_CONFIG_H
#define TICKLESS_CONFIG_H

#include "../../common/FreeRTOSConfig.h"

#undef configUSE_TICKLESS_IDLE
#define configUSE_TICKLESS_IDLE 1
#undef xPortSysTickHandler

/* Sleep only if at least this many ticks are free (default 2). */
#define configEXPECTED_IDLE_TIME_BEFORE_SLEEP 150

/* Called by the port around its WFI. x is the number of ticks the
 * kernel expects to sleep; the macros may change it. */
extern volatile uint32_t sleeps, slept_ticks;
#define configPRE_SLEEP_PROCESSING(x) \
    do { sleeps++; slept_ticks += (x); } while (0)

#endif

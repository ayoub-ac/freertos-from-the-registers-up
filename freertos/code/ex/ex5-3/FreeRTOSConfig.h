/* FreeRTOSConfig.h for switch-trace: the book's settings plus a trace
 * hook. The kernel expands traceTASK_SWITCHED_IN() inside
 * vTaskSwitchContext() (tasks.c), right after it has chosen the next
 * task, so pxCurrentTCB and xTickCount are in scope there. */
#ifndef SWITCH_TRACE_CONFIG_H
#define SWITCH_TRACE_CONFIG_H

#include "../../common/FreeRTOSConfig.h"

void trace_switch_in(const char *name, unsigned long tick);
#define traceTASK_SWITCHED_IN() \
    trace_switch_in(pxCurrentTCB->pcTaskName, xTickCount)

#endif

/* FreeRTOSConfig.h for logger: the book's settings plus the trace
 * facility, which the "tasks" command needs: uxTaskGetSystemState().
 */
#ifndef LOGGER_CONFIG_H
#define LOGGER_CONFIG_H

#include "../../common/FreeRTOSConfig.h"

#define configUSE_TRACE_FACILITY 1

#endif

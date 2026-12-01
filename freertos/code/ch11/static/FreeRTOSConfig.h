/* FreeRTOSConfig.h for static: the book's settings with dynamic
 * allocation off. Without a heap there is no malloc-failed hook. */
#ifndef STATIC_CONFIG_H
#define STATIC_CONFIG_H

#include "../../common/FreeRTOSConfig.h"

#undef configSUPPORT_DYNAMIC_ALLOCATION
#define configSUPPORT_DYNAMIC_ALLOCATION 0
#undef configSUPPORT_STATIC_ALLOCATION
#define configSUPPORT_STATIC_ALLOCATION  1
#undef configUSE_MALLOC_FAILED_HOOK
#define configUSE_MALLOC_FAILED_HOOK     0

#endif

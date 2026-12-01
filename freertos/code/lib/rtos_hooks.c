/*
 * rtos_hooks.c - what the book's programs do when the kernel reports
 * a fault: print one line on the console, then stop with interrupts
 * off, so the state is still there for the debugger (Chapter 11).
 * Each hook is weak: a program that defines its own replaces it.
 */
#include "FreeRTOS.h"
#include "task.h"
#include "print.h"
#include "rtos_hooks.h"

void rtos_halt(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;) {
    }
}

__attribute__((weak))
void rtos_assert_failed(const char *file, int line)
{
    print("ASSERT %s:%d\n", file, line);
    rtos_halt();
}

__attribute__((weak))
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    print("STACK OVERFLOW in %s\n", name);
    rtos_halt();
}

__attribute__((weak))
void vApplicationMallocFailedHook(void)
{
    print("OUT OF HEAP\n");
    rtos_halt();
}

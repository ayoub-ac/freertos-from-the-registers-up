/* rtos_hooks.h - stop the program with interrupts off. */
#ifndef RTOS_HOOKS_H
#define RTOS_HOOKS_H

void rtos_halt(void) __attribute__((noreturn));

#endif

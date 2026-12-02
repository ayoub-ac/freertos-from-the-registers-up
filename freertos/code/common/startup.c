/*
 * startup.c - vector table and reset handler for the STM32G431.
 * Every handler is a weak alias of Default_Handler: define a function
 * with the same name and the linker uses yours. FreeRTOS's port
 * supplies SVC_Handler, PendSV_Handler and SysTick_Handler through
 * the names mapped in FreeRTOSConfig.h.
 */
#include <stdint.h>

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK __attribute__((weak, alias("Default_Handler")))
#define H(name) void name(void) WEAK;
#define IRQ(name) void name##_IRQHandler(void) WEAK;
#include "vectors.def"
#undef H
#undef IRQ

/* Position 0 is the initial stack pointer, 1 the reset handler, then
 * the 14 system exceptions and 102 interrupt positions (RM0440
 * §14.3, Table 100). A 0 marks a reserved slot. */
#define H(name) name,
#define IRQ(name) name##_IRQHandler,
#define RESERVED 0,
__attribute__((section(".vectors"), used))
void (*const vector_table[16 + 102])(void) = {
    (void (*)(void))&_estack,
    Reset_Handler,
#include "vectors.def"
};

void Reset_Handler(void)
{
    /* Full access to coprocessors 10 and 11, the FPU, before any
     * code that may use a floating-point register (PM0214 §4.6.1). */
    *(volatile uint32_t *)0xE000ED88u |= 0xFu << 20;
    __asm volatile ("dsb\n isb");

    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; )
        *dst++ = *src++;
    for (uint32_t *dst = &_sbss; dst < &_ebss; )
        *dst++ = 0;

    main();
    for (;;) {
    }
}

/* An exception nobody handles: stop here, where a debugger shows
 * which one it was (IPSR, Chapter 13). */
void Default_Handler(void)
{
    for (;;) {
    }
}

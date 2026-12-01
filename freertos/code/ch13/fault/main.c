/*
 * fault - two ways to crash, chosen from the console, and a
 * HardFault handler that says where it happened:
 *   'u'  execute an undefined instruction
 *   'd'  divide by zero with the divide-by-zero trap on
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"

/* The CPU pushed r0-r3, r12, lr, pc, xPSR on the stack that was in
 * use: MSP for handlers, PSP for tasks. Bit 2 of EXC_RETURN in lr
 * says which (PM0214 §2.3.7). */
__attribute__((naked)) void HardFault_Handler(void)
{
    __asm volatile(
        "tst lr, #4      \n"
        "ite eq          \n"
        "mrseq r0, msp   \n"
        "mrsne r0, psp   \n"
        "mov r1, lr      \n"
        "b fault_report  \n");
}

__attribute__((used))
void fault_report(const uint32_t *frame, uint32_t exc_return)
{
    print("HARD FAULT\n");
    print("  pc   %08lx  lr  %08lx  xpsr %08lx\n",
          (unsigned long)frame[6], (unsigned long)frame[5],
          (unsigned long)frame[7]);
    print("  CFSR %08lx  HFSR %08lx  EXC_RETURN %08lx\n",
          (unsigned long)SCB->CFSR, (unsigned long)SCB->HFSR,
          (unsigned long)exc_return);
    print("  task %s\n", pcTaskGetName(NULL));
    for (;;) {
    }
}

static volatile int zero = 0;

static void crash_task(void *param)
{
    (void)param;
    for (;;) {
        int c = uart_getc_nonblock();
        if (c == 'u') {
            print("undefined instruction\n");
            __asm volatile("udf #0");
        } else if (c == 'd') {
            print("divide by zero\n");
            SCB->CCR |= SCB_CCR_DIV_0_TRP_Msk;
            print("%d\n", 100 / zero);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

int main(void)
{
    clock_init();
    uart_init();
    print("fault: u or d\n");
    xTaskCreate(crash_task, "crash", 256, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}

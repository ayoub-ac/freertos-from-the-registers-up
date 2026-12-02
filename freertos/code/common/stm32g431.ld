/* stm32g431.ld - memory layout of the STM32G431RB (DS12589 §3.5,
 * RM0440 §2.4): 128 KB flash at 0x08000000, 32 KB SRAM at
 * 0x20000000: SRAM1 16 KB, SRAM2 6 KB and the 10 KB CCM SRAM,
 * which is aliased at 0x20005800, right after SRAM2. */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}

/* Stack for main() and every exception handler (MSP). */
_min_stack = 2K;

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .ARM.exidx : { *(.ARM.exidx*) } > FLASH

    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Not cleared by startup.c: survives a reset that keeps power,
     * such as a watchdog reset (Chapter 14). */
    .noinit (NOLOAD) :
    {
        . = ALIGN(4);
        *(.noinit*)
        . = ALIGN(4);
        _enoinit = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);
    ASSERT(_enoinit + _min_stack <= _estack, "RAM overflow")
}

/* stm32f407.ld - memory layout of the STM32F407VG (RM0090 §2.3,
 * DS8626 §3.4): 1 MB flash at 0x08000000, 128 KB SRAM at 0x20000000
 * (SRAM1 112 KB + SRAM2 16 KB, one block). The 64 KB CCM RAM at
 * 0x10000000 is not used. */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 1024K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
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

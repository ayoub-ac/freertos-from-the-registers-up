# common.mk - included by every example Makefile.
#   TARGET := blink          name of the program
#   SRCS   := main.c         its own sources
#   LIBS   := clock uart     drivers from code/lib (optional)
#   RTOS   := 1              build and link the FreeRTOS kernel
#   HEAP   := 4              heap_N.c from the kernel (default 4),
#                            or none: every object is static
# An example's own folder comes first on the include path, so a
# FreeRTOSConfig.h there replaces common/FreeRTOSConfig.h.
CODE    := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))..)
TP      := $(CODE)/../third_party
KERNEL  := $(TP)/FreeRTOS-Kernel
PORT    := $(KERNEL)/portable/GCC/ARM_CM4F
BUILD   := build
HEAP    ?= 4
PYTHON  ?= python3

CC      := arm-none-eabi-gcc
OBJCOPY := arm-none-eabi-objcopy
SIZE    := arm-none-eabi-size

ARCH    := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
INC     := -I. -I$(CODE)/lib -I$(CODE)/common -I$(KERNEL)/include \
           -I$(PORT) -I$(TP)/cmsis-device-g4/Include \
           -I$(TP)/CMSIS_5/CMSIS/Core/Include
CFLAGS  := $(ARCH) -std=c11 -O2 -g -Wall -Wextra -Werror \
           -ffreestanding -fno-common -ffunction-sections \
           -fdata-sections -DSTM32G431xx $(INC)
LDFLAGS := -nostdlib -T$(CODE)/common/stm32g431.ld -Wl,--gc-sections \
           -Wl,-Map=$(BUILD)/$(TARGET).map

ALL_SRCS := $(SRCS) $(CODE)/common/startup.c \
            $(CODE)/common/libc_min.c $(LIBS:%=$(CODE)/lib/%.c)
ifeq ($(RTOS),1)
ALL_SRCS += $(addprefix $(KERNEL)/,tasks.c list.c queue.c timers.c \
              event_groups.c stream_buffer.c) $(PORT)/port.c
ifneq ($(HEAP),none)
ALL_SRCS += $(KERNEL)/portable/MemMang/heap_$(HEAP).c
endif
endif

all: $(BUILD)/$(TARGET).elf

DEPS    := $(wildcard *.h $(CODE)/lib/*.h $(CODE)/common/*.h) \
           $(CODE)/common/stm32g431.ld

$(BUILD)/$(TARGET).elf: $(ALL_SRCS) $(DEPS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(ALL_SRCS) $(LDFLAGS) -lgcc -o $@
	$(SIZE) $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

# Program the board, then check the lab on its serial console.
test: $(BUILD)/$(TARGET).elf
	$(PYTHON) $(CODE)/../tools/labs.py $(TARGET)

# Program the board over its ST-LINK with OpenOCD.
flash: $(BUILD)/$(TARGET).elf
	openocd -f board/st_nucleo_g4.cfg \
	    -c "program $< verify reset exit"

clean:
	rm -rf $(BUILD)

.PHONY: all test flash clean

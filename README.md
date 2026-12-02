# FreeRTOS from the Registers Up — example code

Companion code for the book **FreeRTOS from the Registers Up** by Marcus Kellner: the FreeRTOS kernel on ST's NUCLEO-G431RB board (STM32G4, Arm Cortex-M4F, 170 MHz) in plain register-level C, with no HAL.

Every example in the book is here, one folder per example under `freertos/code/chNN/`, each with its own four-line Makefile. Every lab has a script that programs the board, records its console with time stamps and checks the output. The labs use only the board's own LED, button and serial port: no wiring and no extra parts.

## What you need

- A NUCLEO-G431RB board and a USB cable with a Micro-B plug for its ST-LINK connector.
- Arm GNU Toolchain (`arm-none-eabi-gcc`, tested with 14.2.Rel1), GNU Make, OpenOCD 0.12.0, Python 3 with `pyserial`, and Git.

On Windows, a Git Bash or MSYS2 shell runs the commands below as shown. On Linux, install OpenOCD's udev rules (`contrib/60-openocd.rules`) to use the ST-LINK without root.

## Quick start

```sh
git clone https://github.com/ayoub-ac/freertos-from-the-registers-up.git
cd freertos-from-the-registers-up/freertos
sh tools/fetch-sources.sh          # FreeRTOS-Kernel V11.3.3, ST device header, CMSIS (pinned)
cd code/ch03/two-tasks
make                               # builds build/two-tasks.elf
make flash                         # programs the board through OpenOCD
make test                          # programs, records the console and checks it
```

The console is USART2 on PA2 and PA3, which reach the ST-LINK's virtual COM port: open it at 115200 baud, 8N1 (`python3 -m serial.tools.miniterm COM3 115200`, with your port's name). The lab scripts find the port by the ST-LINK's USB vendor ID.

Every check from one command, with the board connected:

```sh
cd freertos
sh tools/check-all.sh
```

It fetches the pinned sources, checks that every source line fits a printed listing, builds all 24 examples with `-Werror`, runs all 25 labs on the board and ends with `check-all: ok`. Numbers that depend on the individual chip, such as clock errors, differ on your board; the checks accept a range for them.

## Layout

| Folder | What |
|---|---|
| `freertos/code/common/` | Startup code, vector table, linker script, `libc_min.c`, the book's `FreeRTOSConfig.h` and the shared `common.mk` rules |
| `freertos/code/lib/` | The drivers built up in the chapters: clock, polled and DMA console, `print()`, ADC, the kernel hooks |
| `freertos/code/chNN/` | The examples of chapter NN |
| `freertos/code/ex/` | Programs from the exercise solutions |
| `freertos/tools/` | `fetch-sources.sh`, `check-all.sh`, `board.py` (program, record, type), `labs.py` (one check per lab) and the listing-width check |

`fetch-sources.sh` puts the outside sources in `freertos/third_party/`, and `labs.py` writes its results to `freertos/research/`; neither folder is part of the repository.

## Errata and questions

Corrections to the book are listed in this repository's [issues](https://github.com/ayoub-ac/freertos-from-the-registers-up/issues). If you find an error in the book or the code, please open an issue with the page or listing number.

## License

The example code is released under the [MIT license](LICENSE). The files fetched by `fetch-sources.sh` keep their own licenses (FreeRTOS-Kernel: MIT; ST's cmsis-device-g4 and Arm's CMSIS: Apache-2.0).

FreeRTOS is a trademark of Amazon Web Services, Inc. STM32 is a trademark of STMicroelectronics. Arm and Cortex are trademarks of Arm Limited (or its subsidiaries). This project is independent and is not affiliated with, endorsed by, or sponsored by any of them.

# FreeRTOS from the Registers Up — example code

Companion code for the book **FreeRTOS from the Registers Up** by Marcus Kellner: the FreeRTOS kernel on the STM32F4 (Arm Cortex-M4F) in plain register-level C, with no HAL.

Every example in the book is here, one folder per example under `freertos/code/chNN/`, each with its own three-line Makefile. Every lab also has an automatic test that runs the example's ELF file in [Renode](https://renode.io), a free open-source emulator, on a model of the STM32F4 Discovery board, and checks its console output and LED timing. No board is needed; the same ELF files run on an STM32F407G-DISC1.

## What you need

- Arm GNU Toolchain (`arm-none-eabi-gcc`, tested with 14.2.Rel1), GNU Make, Python 3 and Git.
- Renode 1.17.1 for the lab tests.
- Optional: an STM32F407G-DISC1 board and OpenOCD to run and debug on silicon, and a Si7021 module for the sensor examples of Chapters 12 and 14.

Or use Docker: the image in `freertos/tools/docker` pins every tool, Renode included.

## Quick start

```sh
git clone https://github.com/ayoub-ac/freertos-from-the-registers-up.git
cd freertos-from-the-registers-up/freertos
sh tools/fetch-sources.sh          # FreeRTOS-Kernel V11.3.3, ST device header, CMSIS (pinned)
cd code/ch03/two-tasks
make                               # builds build/two-tasks.elf
make test                          # runs it in Renode and checks it
```

Every check from one command, in the pinned Docker environment:

```sh
cd freertos
docker build -t freertos-book tools/docker
docker run --rm -v "$PWD":/book freertos-book sh tools/check-all.sh
```

It fetches the pinned sources, checks that every source line fits a printed listing, builds all 24 examples with `-Werror`, runs all 25 labs in the emulator and ends with `check-all: ok`.

## Layout

| Folder | What |
|---|---|
| `freertos/code/common/` | Startup code, vector table, linker script, `libc_min.c`, the book's `FreeRTOSConfig.h` and the shared `common.mk` rules |
| `freertos/code/lib/` | The drivers built up in the chapters: clock, polled and DMA console, `print()`, I2C, the kernel hooks |
| `freertos/code/chNN/` | The examples of chapter NN |
| `freertos/tools/` | `fetch-sources.sh`, `check-all.sh` and the listing-width check |
| `freertos/tools/emu/` | The emulator harness (`emu.py`), the board description and one test per lab (`labs.py`) |
| `freertos/tools/docker/` | The pinned build and emulation image |

## On a real board

Run `make flash` in an example folder with the board connected over its ST-LINK and OpenOCD installed. The console is USART2 on PA2 and PA3 at 115200 baud; Chapter 1 of the book shows the wiring.

## Errata and questions

Corrections to the book are listed in this repository's [issues](https://github.com/ayoub-ac/freertos-from-the-registers-up/issues). If you find an error in the book or the code, please open an issue with the page or listing number.

## License

The example code is released under the [MIT license](LICENSE). The files fetched by `fetch-sources.sh` keep their own licenses (FreeRTOS-Kernel: MIT; ST's cmsis-device-f4 and Arm's CMSIS: Apache-2.0); Renode is MIT.

FreeRTOS is a trademark of Amazon Web Services, Inc. STM32 is a trademark of STMicroelectronics. Arm and Cortex are trademarks of Arm Limited (or its subsidiaries). This project is independent and is not affiliated with, endorsed by, or sponsored by any of them.

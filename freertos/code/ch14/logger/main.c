/*
 * logger - the book's project: a climate data logger.
 *
 *   task      prio  job
 *   monitor    4    every second: did every task check in? Feed the
 *                   watchdog only if they all did
 *   climate    3    every <rate> ms: read the Si7021, add a record
 *   shell      2    console commands: help, log, rate, tasks, stats,
 *                   hang
 *
 * Output goes through the DMA console, input arrives through a stream
 * buffer, the log is shared under a mutex, and check-ins are bits in
 * an event group. "hang" makes the climate task wait for an event
 * that never comes; the monitor notices, writes a crash record to RAM
 * that survives the reset, and lets the watchdog reset the chip.
 */
#include <stdint.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "event_groups.h"
#include "stream_buffer.h"
#include "stm32f4xx.h"
#include "clock.h"
#include "uart.h"
#include "print.h"
#include "console_dma.h"
#include "i2c.h"

/* ---- shared state ---------------------------------------------- */

#define LOG_SIZE        64
#define ALIVE_CLIMATE   (1u << 0)
#define ALIVE_SHELL     (1u << 1)
#define ALIVE_ALL       (ALIVE_CLIMATE | ALIVE_SHELL)

struct record {
    TickType_t tick;
    int16_t t_centi;            /* temperature, 0.01 C */
    int16_t rh_deci;            /* relative humidity, 0.1 % */
};

static struct record log_buf[LOG_SIZE];
static uint32_t log_count;              /* records ever written */
static SemaphoreHandle_t log_lock;
static EventGroupHandle_t alive;
static StreamBufferHandle_t rx_stream;
static SemaphoreHandle_t never_given;   /* for the "hang" command */
static volatile TickType_t rate = pdMS_TO_TICKS(1000);
static volatile int hang_requested;

/* Kept through a reset that keeps power (stm32f407.ld, .noinit). */
#define CRASH_MAGIC 0x57A7C0DEu
static struct {
    uint32_t magic;
    TickType_t tick;
    char task[configMAX_TASK_NAME_LEN];
} crash __attribute__((section(".noinit")));

/* ---- watchdog -------------------------------------------------- */

/* LSI (32 kHz nominal) / 64 = 500 Hz; 1000 counts = 2 s (RM0090
 * §21.3). Writing 0xCCCC starts it, 0x5555 unlocks PR and RLR,
 * 0xAAAA reloads the counter. */
static void watchdog_start(void)
{
    IWDG->KR = 0xCCCC;
    IWDG->KR = 0x5555;
    IWDG->PR = 4;                       /* divide by 64 */
    IWDG->RLR = 1000 - 1;
    while (IWDG->SR) {                  /* PVU, RVU: update done */
    }
    IWDG->KR = 0xAAAA;
}

static void watchdog_feed(void)
{
    IWDG->KR = 0xAAAA;
}

/* ---- tasks ----------------------------------------------------- */

static void monitor_task(void *param)
{
    (void)param;
    static const struct { EventBits_t bit; const char *name; }
        tasks[] = { { ALIVE_CLIMATE, "climate" },
                    { ALIVE_SHELL, "shell" } };
    int feeding = 1;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        EventBits_t bits = xEventGroupClearBits(alive, ALIVE_ALL);
        if (feeding && (bits & ALIVE_ALL) == ALIVE_ALL) {
            watchdog_feed();
            continue;
        }
        for (unsigned i = 0; feeding && i < 2; i++) {
            if (bits & tasks[i].bit)
                continue;
            crash.tick = xTaskGetTickCount();
            strncpy(crash.task, tasks[i].name, sizeof crash.task);
            crash.magic = CRASH_MAGIC;
            console_print("%5lu monitor: %s missed its check-in, "
                          "the watchdog will reset\n",
                          (unsigned long)crash.tick, crash.task);
            feeding = 0;
        }
    }
}

static int read16(uint16_t *code)       /* as in Chapter 12 */
{
    uint8_t raw[2];
    int r = i2c_read(0x40, raw, 2);
    if (!r)
        *code = (uint16_t)(raw[0] << 8 | raw[1]);
    return r;
}

static int si7021_read(uint16_t *rh_code, uint16_t *t_code)
{
    uint8_t cmd = 0xF5;                 /* measure RH, no hold */
    int r = i2c_write(0x40, &cmd, 1);
    if (r)
        return r;
    vTaskDelay(pdMS_TO_TICKS(23));      /* RH + T conversion */
    if ((r = read16(rh_code)) != 0)
        return r;
    cmd = 0xE0;                         /* T of that conversion */
    if ((r = i2c_write(0x40, &cmd, 1)) != 0)
        return r;
    return read16(t_code);
}

static void climate_task(void *param)
{
    (void)param;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        xEventGroupSetBits(alive, ALIVE_CLIMATE);  /* loop is alive */
        xTaskDelayUntil(&last, rate);
        if (hang_requested)             /* a bug: waits forever */
            xSemaphoreTake(never_given, portMAX_DELAY);
        uint16_t tc, rc;
        int r = si7021_read(&rc, &tc);
        if (r) {
            console_print("%5lu climate: %s\n",
                          (unsigned long)xTaskGetTickCount(),
                          i2c_error(r));
        } else {
            int32_t rh = (int32_t)((1250u * rc + 32768u) >> 16) - 60;
            struct record rec = {
                xTaskGetTickCount(),
                (int16_t)(((17572u * tc + 32768u) >> 16) - 4685),
                (int16_t)(rh < 0 ? 0 : rh > 1000 ? 1000 : rh),
            };
            xSemaphoreTake(log_lock, portMAX_DELAY);
            log_buf[log_count++ % LOG_SIZE] = rec;
            xSemaphoreGive(log_lock);
        }
    }
}

/* ---- shell commands -------------------------------------------- */

static void cmd_log(unsigned n)
{
    struct record recs[LOG_SIZE];
    xSemaphoreTake(log_lock, portMAX_DELAY);
    uint32_t count = log_count;
    if (n > count)
        n = count;
    if (n > LOG_SIZE)
        n = LOG_SIZE;
    for (unsigned i = 0; i < n; i++)
        recs[i] = log_buf[(count - n + i) % LOG_SIZE];
    xSemaphoreGive(log_lock);           /* print without the lock */
    for (unsigned i = 0; i < n; i++) {
        int t = recs[i].t_centi, ta = t < 0 ? -t : t;
        console_print("%5lu  %c%2d.%02d C  %3d.%d %%RH\n",
                      (unsigned long)recs[i].tick, t < 0 ? '-' : ' ',
                      ta / 100, ta % 100,
                      recs[i].rh_deci / 10, recs[i].rh_deci % 10);
    }
}

static void cmd_tasks(void)
{
    static const char state[] = { 'X', 'R', 'B', 'S', 'D', '?' };
    TaskStatus_t ts[8];
    UBaseType_t n = uxTaskGetSystemState(ts, 8, NULL);
    console_print("task     st pri free\n");
    for (UBaseType_t i = 0; i < n; i++)
        console_print("%-8s %c  %2lu  %4lu\n", ts[i].pcTaskName,
                      state[ts[i].eCurrentState],
                      (unsigned long)ts[i].uxCurrentPriority,
                      (unsigned long)ts[i].usStackHighWaterMark);
}

static unsigned to_number(const char *s)
{
    unsigned v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (unsigned)(*s++ - '0');
    return v;
}

static void run_command(char *line)
{
    if (strcmp(line, "help") == 0) {
        console_print("help | log [n] | rate <100-1000 ms> | tasks "
                      "| stats | hang\n");
    } else if (strncmp(line, "log", 3) == 0) {
        cmd_log(line[3] == ' ' ? to_number(line + 4) : 5);
    } else if (strncmp(line, "rate ", 5) == 0) {
        unsigned ms = to_number(line + 5);
        if (ms < 100 || ms > 1000) {
            console_print("rate: 100 to 1000 ms\n");
            return;
        }
        rate = pdMS_TO_TICKS(ms);
        console_print("rate: %u ms\n", ms);
    } else if (strcmp(line, "tasks") == 0) {
        cmd_tasks();
    } else if (strcmp(line, "stats") == 0) {
        console_print("uptime %lu ms, %lu records, heap free %u "
                      "(lowest %u)\n",
                      (unsigned long)xTaskGetTickCount(),
                      (unsigned long)log_count,
                      (unsigned)xPortGetFreeHeapSize(),
                      (unsigned)xPortGetMinimumEverFreeHeapSize());
    } else if (strcmp(line, "hang") == 0) {
        console_print("climate will wait for an event that never "
                      "comes\n");
        hang_requested = 1;
    } else if (line[0]) {
        console_print("unknown command: %s\n", line);
    }
}

void USART2_IRQHandler(void)            /* as in Chapter 9 */
{
    BaseType_t woken = pdFALSE;
    if (USART2->SR & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t c = (uint8_t)USART2->DR;
        xStreamBufferSendFromISR(rx_stream, &c, 1, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

static void shell_task(void *param)
{
    (void)param;
    char line[40];
    size_t len = 0;
    for (;;) {
        uint8_t c;
        /* Wake at least every 250 ms to check in, input or not. */
        size_t n = xStreamBufferReceive(rx_stream, &c, 1,
                                        pdMS_TO_TICKS(250));
        xEventGroupSetBits(alive, ALIVE_SHELL);
        if (n == 0)
            continue;
        if (c == '\r' || c == '\n') {
            line[len] = '\0';
            run_command(line);
            len = 0;
        } else if (len < sizeof line - 1) {
            line[len++] = (char)c;
        }
    }
}

/* ---- start-up -------------------------------------------------- */

static void report_reset_cause(void)
{
    uint32_t csr = RCC->CSR;
    print("reset flags:%s%s%s%s%s\n",
          (csr & RCC_CSR_IWDGRSTF) ? " watchdog" : "",
          (csr & RCC_CSR_SFTRSTF) ? " software" : "",
          (csr & RCC_CSR_PORRSTF) ? " power-on" : "",
          (csr & RCC_CSR_PINRSTF) ? " pin" : "",
          (csr & RCC_CSR_BORRSTF) ? " brown-out" : "");
    RCC->CSR |= RCC_CSR_RMVF;           /* clear them for next time */
    if (crash.magic == CRASH_MAGIC) {
        crash.task[sizeof crash.task - 1] = '\0';
        print("last run: %s stopped checking in at %lu ms\n",
              crash.task, (unsigned long)crash.tick);
        crash.magic = 0;
    }
}

int main(void)
{
    clock_init();
    uart_init();
    print("logger\n");
    report_reset_cause();

    log_lock = xSemaphoreCreateMutex();
    alive = xEventGroupCreate();
    rx_stream = xStreamBufferCreate(64, 1);
    never_given = xSemaphoreCreateBinary();
    configASSERT(log_lock && alive && rx_stream && never_given);
    console_dma_init();
    i2c_init();
    USART2->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART2_IRQn, 6);
    NVIC_EnableIRQ(USART2_IRQn);

    xTaskCreate(monitor_task, "monitor", 256, NULL, 4, NULL);
    xTaskCreate(climate_task, "climate", 256, NULL, 3, NULL);
    xTaskCreate(shell_task, "shell", 512, NULL, 2, NULL);
    watchdog_start();
    vTaskStartScheduler();
    for (;;) {
    }
}

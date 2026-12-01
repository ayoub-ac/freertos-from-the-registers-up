/*
 * i2c.c - I2C1 controller on PB6 (SCL) and PB9 (SDA), 100 kHz, for
 * tasks (Chapter 12). A mutex gives one task the bus for a whole
 * transaction. Every wait has a timeout, and every error ends with a
 * STOP, so a missing or stuck device cannot hang the caller.
 * Sequences: RM0090 §27.3.3 (controller transmitter and receiver).
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stm32f4xx.h"
#include "clock.h"
#include "i2c.h"

#define WAIT_TICKS pdMS_TO_TICKS(5)

static SemaphoreHandle_t bus;

void i2c_init(void)
{
    bus = xSemaphoreCreateMutex();
    configASSERT(bus);
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    (void)RCC->APB1ENR;
    /* PB6, PB9: alternate function 4, open-drain (DS8626 Table 9). */
    GPIOB->OTYPER |= (1u << 6) | (1u << 9);
    GPIOB->AFR[0] = (GPIOB->AFR[0] & ~(0xFu << 24)) | (4u << 24);
    GPIOB->AFR[1] = (GPIOB->AFR[1] & ~(0xFu << 4)) | (4u << 4);
    GPIOB->MODER = (GPIOB->MODER & ~((3u << 12) | (3u << 18)))
                 | (2u << 12) | (2u << 18);

    I2C1->CR1 = I2C_CR1_SWRST;              /* clean start */
    I2C1->CR1 = 0;
    I2C1->CR2 = APB1_HZ / 1000000;          /* FREQ = 42 (MHz) */
    I2C1->CCR = APB1_HZ / (2 * 100000);     /* 210: 100 kHz */
    I2C1->TRISE = APB1_HZ / 1000000 + 1;    /* 1000 ns rise + 1 */
    I2C1->CR1 = I2C_CR1_PE;
}

/* Wait until all bits of mask are set in SR1. A NACK (AF) or a
 * timeout ends the wait with an error. */
static int wait_sr1(uint32_t mask)
{
    TickType_t start = xTaskGetTickCount();
    while ((I2C1->SR1 & mask) != mask) {
        if (I2C1->SR1 & I2C_SR1_AF) {
            I2C1->SR1 = ~I2C_SR1_AF;        /* rc_w0: write 0 */
            return I2C_NACK;
        }
        if (xTaskGetTickCount() - start > WAIT_TICKS)
            return I2C_TIMEOUT;
    }
    return I2C_OK;
}

static int start(uint8_t addr, int read)
{
    I2C1->CR1 |= I2C_CR1_START;
    int r = wait_sr1(I2C_SR1_SB);           /* EV5 */
    if (r)
        return r;
    I2C1->DR = (uint8_t)(addr << 1 | (read ? 1 : 0));
    return wait_sr1(I2C_SR1_ADDR);          /* EV6 */
}

static void clear_addr(void)                /* read SR1, then SR2 */
{
    (void)I2C1->SR1;
    (void)I2C1->SR2;
}

static int write_locked(uint8_t addr, const uint8_t *data,
                        size_t len)
{
    int r = start(addr, 0);
    if (r)
        return r;
    clear_addr();
    for (size_t i = 0; i < len; i++) {
        if ((r = wait_sr1(I2C_SR1_TXE)) != 0)
            return r;
        I2C1->DR = data[i];
    }
    return wait_sr1(I2C_SR1_BTF);           /* EV8_2 */
}

/* Reads of 1 or 2 bytes, the cases the book's sensor needs, each
 * with its own sequence from RM0090 §27.3.3. */
static int read_locked(uint8_t addr, uint8_t *data, size_t len)
{
    if (len == 0 || len > 2)
        return I2C_BADARG;
    I2C1->CR1 |= I2C_CR1_ACK;
    int r = start(addr, 1);
    if (r)
        return r;
    I2C1->CR1 &= ~I2C_CR1_ACK;              /* NACK the last byte */
    if (len == 1) {
        /* Clearing ADDR starts the byte; STOP must be set before
         * it ends, so nothing may run in between. */
        taskENTER_CRITICAL();
        clear_addr();
        I2C1->CR1 |= I2C_CR1_STOP;
        taskEXIT_CRITICAL();
        if ((r = wait_sr1(I2C_SR1_RXNE)) != 0)
            return r;
        data[0] = (uint8_t)I2C1->DR;
        return I2C_OK;
    }
    I2C1->CR1 |= I2C_CR1_POS;               /* NACK goes to byte 2 */
    clear_addr();
    if ((r = wait_sr1(I2C_SR1_BTF)) != 0)   /* both bytes in */
        return r;
    I2C1->CR1 |= I2C_CR1_STOP;
    data[0] = (uint8_t)I2C1->DR;
    data[1] = (uint8_t)I2C1->DR;
    return I2C_OK;
}

static void finish(int r)
{
    if (r)                                  /* end every failure */
        I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->CR1 &= ~(I2C_CR1_POS | I2C_CR1_ACK);
}

int i2c_write(uint8_t addr, const uint8_t *data, size_t len)
{
    if (xSemaphoreTake(bus, pdMS_TO_TICKS(50)) != pdTRUE)
        return I2C_BUSY;
    int r = write_locked(addr, data, len);
    if (r == I2C_OK)
        I2C1->CR1 |= I2C_CR1_STOP;
    finish(r);
    xSemaphoreGive(bus);
    return r;
}

int i2c_read(uint8_t addr, uint8_t *data, size_t len)
{
    if (xSemaphoreTake(bus, pdMS_TO_TICKS(50)) != pdTRUE)
        return I2C_BUSY;
    int r = read_locked(addr, data, len);
    finish(r);
    xSemaphoreGive(bus);
    return r;
}

const char *i2c_error(int r)
{
    switch (r) {
    case I2C_OK:      return "ok";
    case I2C_NACK:    return "no acknowledge";
    case I2C_TIMEOUT: return "timeout";
    case I2C_BUSY:    return "bus busy";
    default:          return "bad argument";
    }
}

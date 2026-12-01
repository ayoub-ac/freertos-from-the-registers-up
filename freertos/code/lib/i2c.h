/* i2c.h - I2C1 controller for tasks (Chapter 12). Addresses are
 * 7-bit. Call i2c_init() before the scheduler starts. */
#ifndef I2C_H
#define I2C_H

#include <stddef.h>
#include <stdint.h>

enum { I2C_OK = 0, I2C_NACK = -1, I2C_TIMEOUT = -2, I2C_BUSY = -3,
       I2C_BADARG = -4 };

void i2c_init(void);
int  i2c_write(uint8_t addr, const uint8_t *data, size_t len);
int  i2c_read(uint8_t addr, uint8_t *data, size_t len);  /* 1 or 2 */
const char *i2c_error(int result);

#endif

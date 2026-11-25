/*
 * i2c_bus.h
 *
 * Purpose: the I2C1 bus shared by the LCD and the DHT20. This is the only
 *          module that calls HAL_I2C_*.
 *
 * API:
 *   i2c_bus_init()                               reset the error counters
 *   i2c_bus_write(addr7, data, len, timeout_ms)  I2C_BUS_OK or I2C_BUS_FAIL
 *   i2c_bus_read(addr7, data, len, timeout_ms)   I2C_BUS_OK or I2C_BUS_FAIL
 *   i2c_bus_get_recover_count()                  how many bus resets so far
 *
 * Error handling:
 *   - A device that does not answer (NACK) only makes that call fail.
 *   - A bus-level problem (BUSY flag stuck, timeout, bus error, lost
 *     arbitration) is counted; after 3 in a row the I2C peripheral is
 *     de-initialised and initialised again (HAL_I2C_Init also does a
 *     software reset of the peripheral).
 *   - If the BUSY flag is already set, the transfer is skipped at once
 *     instead of letting HAL wait 25 ms for it, so a stuck bus never
 *     blocks a task for longer than one tick.
 *
 * Timing: about 90 us per byte at 100 kHz. timeout_ms is the limit for the
 * whole transfer (HAL starts counting at the beginning of the call).
 */
#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdint.h>

#define I2C_BUS_OK    1u
#define I2C_BUS_FAIL  0u

void     i2c_bus_init(void);
uint8_t  i2c_bus_write(uint8_t addr7, const uint8_t *data, uint16_t len, uint32_t timeout_ms);
uint8_t  i2c_bus_read(uint8_t addr7, uint8_t *data, uint16_t len, uint32_t timeout_ms);
uint32_t i2c_bus_get_recover_count(void);

#endif /* I2C_BUS_H */

/*
 * dht20.h
 *
 * Purpose: DHT20 temperature and humidity sensor on I2C (address in
 *          board_config.h). Values are integers scaled by 10:
 *          285 = 28.5 C, -5 = -0.5 C, 652 = 65.2 %RH.
 *
 * API:
 *   dht20_init()                    reset the driver (no I2C traffic)
 *   dht20_task_measure()            TASK, every 2 s, first run >= 100 ms
 *                                   after power-up (datasheet)
 *   dht20_get_status()              WAITING (no data yet), OK or ERROR
 *   dht20_get_temperature_x10(&t)   1 and the last valid value, or 0
 *   dht20_get_humidity_x10(&h)      1 and the last valid value, or 0
 *   dht20_get_error_count()         total failed reads (for debugging)
 *
 * Sequence (DHT20 datasheet):
 *   1. Read the status byte. If (status & 0x18) != 0x18, initialise the
 *      registers 0x1B, 0x1C, 0x1E (chain of one-shot tasks, 20 ms apart).
 *   2. Send the measure command 0xAC 0x33 0x00.
 *   3. Wait >= 80 ms: a ONE-SHOT task is added 100 ms later (no waiting).
 *   4. Read 7 bytes: if the busy bit (bit 7) is still set, try again 20 ms
 *      later (up to 5 times); check the CRC-8 (polynomial 0x31, start 0xFF).
 *   5. RH = raw / 2^20 * 100 %, T = raw / 2^20 * 200 - 50 C, in 32-bit
 *      integer arithmetic (no overflow, rounded).
 *
 * Errors: a failed read keeps the last valid value. After 3 failed reads in
 * a row the status becomes ERROR (the LCD shows "--.-") and the status byte
 * is checked again before the next measurement. Bus recovery is done by
 * i2c_bus.c.
 *
 * Only dht20.c talks to the sensor; it uses i2c_bus.c, the scheduler (one-
 * shot tasks) and HAL_GetTick.
 */
#ifndef DHT20_H
#define DHT20_H

#include <stdint.h>

typedef enum {
    DHT20_STATUS_WAITING = 0,   /* no valid measurement yet          */
    DHT20_STATUS_OK,            /* last values are valid             */
    DHT20_STATUS_ERROR          /* 3 or more failed reads in a row   */
} dht20_status_t;

void           dht20_init(void);
void           dht20_task_measure(void);
dht20_status_t dht20_get_status(void);
uint8_t        dht20_get_temperature_x10(int16_t *value);
uint8_t        dht20_get_humidity_x10(uint16_t *value);
uint32_t       dht20_get_error_count(void);

#endif /* DHT20_H */

/*
 * dht20.c
 *
 * Purpose: DHT20 driver built from short steps (see dht20.h).
 * Tasks:   dht20_task_measure()  periodic, 2 s (added by app.c)
 *          dht20_task_trigger()  one-shot, 20 ms after a good status check
 *          dht20_task_read()     one-shot, 100 ms after the measure command
 *          dht20_task_reg_init() one-shot chain, 20 ms between steps
 * HAL:     HAL_GetTick only; the I2C transfers go through i2c_bus.c.
 *
 * Every step is one short I2C transfer (at most 8 bytes, < 1 ms), so no
 * task gets close to one tick.
 */
#include "dht20.h"
#include "main.h"               /* HAL_GetTick */
#include "board_config.h"
#include "i2c_bus.h"
#include "scheduler.h"

#define DHT20_I2C_TIMEOUT_MS        3u
#define DHT20_STATUS_CAL_MASK       0x18u   /* both bits must be 1        */
#define DHT20_STATUS_BUSY           0x80u   /* 1 = measurement running    */

#define DHT20_TRIGGER_DELAY_TICKS   2u      /* >= 10 ms after the status check  */
#define DHT20_MEASURE_DELAY_TICKS  10u      /* read 100 ms after the command    */
#define DHT20_MEASURE_MIN_MS       80u      /* datasheet: wait >= 80 ms         */
#define DHT20_RETRY_DELAY_TICKS     2u      /* busy or too early: 20 ms later   */
#define DHT20_BUSY_RETRY_MAX        5u
#define DHT20_REG_STEP_TICKS        2u      /* register init: 20 ms per step    */
#define DHT20_REG_STEP_MIN_MS      11u      /* datasheet: >= 10 ms (+1 for the
                                               1 ms resolution of HAL_GetTick) */
#define DHT20_REG_COUNT             3u
#define DHT20_REG_STEPS            (3u * DHT20_REG_COUNT)
#define DHT20_MAX_ERRORS            3u      /* failed reads in a row -> ERROR   */

#define DHT20_CRC_INIT              0xFFu
#define DHT20_CRC_POLY              0x31u   /* x^8 + x^5 + x^4 + 1 */
#define DHT20_HUMIDITY_MAX_X10      1000u

typedef enum {
    DHT20_ST_CHECK = 0,         /* read the status byte at the next run  */
    DHT20_ST_REG_INIT,          /* register init chain running           */
    DHT20_ST_WAIT_TRIGGER,      /* status OK, trigger one-shot pending   */
    DHT20_ST_READY,             /* idle, measure at the next run         */
    DHT20_ST_MEASURING          /* command sent, read one-shot pending   */
} dht20_state_t;

static const uint8_t dht20_regs[DHT20_REG_COUNT] = { 0x1Bu, 0x1Cu, 0x1Eu };

static dht20_state_t  dht20_state;
static dht20_status_t dht20_status;
static int16_t        dht20_temperature_x10;
static uint16_t       dht20_humidity_x10;
static uint8_t        dht20_errors_in_row;
static uint32_t       dht20_error_total;
static uint8_t        dht20_busy_retries;
static uint32_t       dht20_command_ms;
static uint8_t        dht20_reg_step;
static uint8_t        dht20_reg_data[3];
static uint32_t       dht20_reg_step_ms;

static void dht20_task_trigger(void);
static void dht20_task_read(void);
static void dht20_task_reg_init(void);

/* ---------------- helpers ----------------------------------------------------- */

static uint8_t dht20_add_one_shot(void (*task)(void), uint32_t delay_ticks)
{
    return (SCH_Add_Task(task, delay_ticks, 0u) != SCH_INVALID_ID) ? 1u : 0u;
}

static void dht20_count_error(void)
{
    if (dht20_errors_in_row < 0xFFu)
    {
        dht20_errors_in_row++;
    }
    dht20_error_total++;
    if (dht20_errors_in_row >= DHT20_MAX_ERRORS)
    {
        dht20_status = DHT20_STATUS_ERROR;   /* values are no longer shown */
    }
}

/* A step failed: count it and choose where to continue. */
static void dht20_fail(dht20_state_t next)
{
    dht20_count_error();
    dht20_state = (dht20_errors_in_row >= DHT20_MAX_ERRORS) ? DHT20_ST_CHECK : next;
}

static uint8_t dht20_crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = DHT20_CRC_INIT;
    uint8_t i;
    uint8_t bit;

    for (i = 0u; i < len; i++)
    {
        crc ^= data[i];
        for (bit = 0u; bit < 8u; bit++)
        {
            if ((crc & 0x80u) != 0u)
            {
                crc = (uint8_t)((uint8_t)(crc << 1) ^ DHT20_CRC_POLY);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
        }
    }
    return crc;
}

/* data[1..5]: 20-bit humidity, 20-bit temperature (datasheet layout). */
static void dht20_convert(const uint8_t *data)
{
    uint32_t raw_h = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) |
                     ((uint32_t)data[3] >> 4);
    uint32_t raw_t = (((uint32_t)data[3] & 0x0Fu) << 16) | ((uint32_t)data[4] << 8) |
                     (uint32_t)data[5];
    uint32_t h_x10;
    int32_t  t_x10;

    /* raw < 2^20, so raw * 2000 + 2^19 < 2^32: no overflow. +2^19 rounds. */
    h_x10 = ((raw_h * 1000u) + (1u << 19)) >> 20;                     /* 0..1000   */
    t_x10 = (int32_t)(((raw_t * 2000u) + (1u << 19)) >> 20) - 500;     /* -500..1500 */

    if (h_x10 > DHT20_HUMIDITY_MAX_X10)
    {
        h_x10 = DHT20_HUMIDITY_MAX_X10;
    }
    dht20_humidity_x10    = (uint16_t)h_x10;
    dht20_temperature_x10 = (int16_t)t_x10;
}

/* ---------------- tasks ------------------------------------------------------- */

void dht20_task_measure(void)
{
    uint8_t status_byte = 0u;

    switch (dht20_state)
    {
    case DHT20_ST_CHECK:
        if (i2c_bus_read(BOARD_DHT20_ADDR, &status_byte, 1u, DHT20_I2C_TIMEOUT_MS) != I2C_BUS_OK)
        {
            dht20_fail(DHT20_ST_CHECK);
            break;
        }
        if ((status_byte & DHT20_STATUS_CAL_MASK) != DHT20_STATUS_CAL_MASK)
        {
            dht20_count_error();             /* not calibrated: init registers */
            dht20_reg_step = 0u;
            dht20_state    = DHT20_ST_REG_INIT;
            if (dht20_add_one_shot(dht20_task_reg_init, DHT20_REG_STEP_TICKS) == 0u)
            {
                dht20_fail(DHT20_ST_CHECK);
            }
            break;
        }
        dht20_state = DHT20_ST_WAIT_TRIGGER;
        if (dht20_add_one_shot(dht20_task_trigger, DHT20_TRIGGER_DELAY_TICKS) == 0u)
        {
            dht20_fail(DHT20_ST_CHECK);
        }
        break;

    case DHT20_ST_READY:
        dht20_task_trigger();
        break;

    case DHT20_ST_REG_INIT:
    case DHT20_ST_WAIT_TRIGGER:
    case DHT20_ST_MEASURING:
        break;                               /* a one-shot chain is still running */

    default:
        dht20_state = DHT20_ST_CHECK;
        break;
    }
}

/* Send the measure command, then read the result 100 ms later. */
static void dht20_task_trigger(void)
{
    static const uint8_t command[3] = { 0xACu, 0x33u, 0x00u };

    if ((dht20_state != DHT20_ST_READY) && (dht20_state != DHT20_ST_WAIT_TRIGGER))
    {
        return;
    }
    if (i2c_bus_write(BOARD_DHT20_ADDR, command, 3u, DHT20_I2C_TIMEOUT_MS) != I2C_BUS_OK)
    {
        dht20_fail(DHT20_ST_READY);
        return;
    }
    dht20_command_ms   = HAL_GetTick();
    dht20_busy_retries = 0u;
    dht20_state        = DHT20_ST_MEASURING;
    if (dht20_add_one_shot(dht20_task_read, DHT20_MEASURE_DELAY_TICKS) == 0u)
    {
        dht20_fail(DHT20_ST_READY);
    }
}

/* One-shot: read the 7-byte result. */
static void dht20_task_read(void)
{
    uint8_t data[7];

    if (dht20_state != DHT20_ST_MEASURING)
    {
        return;
    }

    /* Defensive check of the datasheet minimum. SCH_Add_Task counts the
     * delay from the real current time, even during a catch-up, so this
     * one-shot should never run early; if it ever did, wait a bit more. */
    if ((uint32_t)(HAL_GetTick() - dht20_command_ms) < DHT20_MEASURE_MIN_MS)
    {
        if (dht20_add_one_shot(dht20_task_read, DHT20_RETRY_DELAY_TICKS) == 0u)
        {
            dht20_fail(DHT20_ST_READY);
        }
        return;
    }

    if (i2c_bus_read(BOARD_DHT20_ADDR, data, 7u, DHT20_I2C_TIMEOUT_MS) != I2C_BUS_OK)
    {
        dht20_fail(DHT20_ST_READY);
        return;
    }
    if ((data[0] & DHT20_STATUS_BUSY) != 0u)
    {
        dht20_busy_retries++;
        if ((dht20_busy_retries > DHT20_BUSY_RETRY_MAX) ||
            (dht20_add_one_shot(dht20_task_read, DHT20_RETRY_DELAY_TICKS) == 0u))
        {
            dht20_fail(DHT20_ST_READY);
        }
        return;
    }
    if (dht20_crc8(data, 6u) != data[6])
    {
        dht20_fail(DHT20_ST_READY);          /* keep the last valid values */
        return;
    }

    dht20_convert(data);
    dht20_status        = DHT20_STATUS_OK;
    dht20_errors_in_row = 0u;
    dht20_state         = DHT20_ST_READY;
}

/* One-shot chain: for each register 0x1B, 0x1C, 0x1E
 *   step 0: write {reg, 0x00, 0x00}       (datasheet: then wait 5 ms)
 *   step 1: read 3 bytes                  (then wait 10 ms)
 *   step 2: write {0xB0 | reg, b1, b2}    (then wait 10 ms)              */
static void dht20_task_reg_init(void)
{
    uint8_t tx[3];
    uint8_t reg;
    uint8_t ok;

    if ((dht20_state != DHT20_ST_REG_INIT) || (dht20_reg_step >= DHT20_REG_STEPS))
    {
        return;
    }
    if ((dht20_reg_step > 0u) &&
        ((uint32_t)(HAL_GetTick() - dht20_reg_step_ms) < DHT20_REG_STEP_MIN_MS))
    {
        if (dht20_add_one_shot(dht20_task_reg_init, DHT20_REG_STEP_TICKS) == 0u)
        {
            dht20_fail(DHT20_ST_CHECK);      /* defensive: too early, try later */
        }
        return;
    }

    reg = dht20_regs[dht20_reg_step / 3u];
    switch (dht20_reg_step % 3u)
    {
    case 0u:
        tx[0] = reg;
        tx[1] = 0x00u;
        tx[2] = 0x00u;
        ok = i2c_bus_write(BOARD_DHT20_ADDR, tx, 3u, DHT20_I2C_TIMEOUT_MS);
        break;
    case 1u:
        ok = i2c_bus_read(BOARD_DHT20_ADDR, dht20_reg_data, 3u, DHT20_I2C_TIMEOUT_MS);
        break;
    default:
        tx[0] = (uint8_t)(0xB0u | reg);
        tx[1] = dht20_reg_data[1];
        tx[2] = dht20_reg_data[2];
        ok = i2c_bus_write(BOARD_DHT20_ADDR, tx, 3u, DHT20_I2C_TIMEOUT_MS);
        break;
    }
    if (ok != I2C_BUS_OK)
    {
        dht20_fail(DHT20_ST_CHECK);
        return;
    }

    dht20_reg_step_ms = HAL_GetTick();
    dht20_reg_step++;
    if (dht20_reg_step >= DHT20_REG_STEPS)
    {
        dht20_state = DHT20_ST_CHECK;        /* check the status again next run */
        return;
    }
    if (dht20_add_one_shot(dht20_task_reg_init, DHT20_REG_STEP_TICKS) == 0u)
    {
        dht20_fail(DHT20_ST_CHECK);
    }
}

/* ---------------- public ------------------------------------------------------ */

void dht20_init(void)
{
    dht20_state           = DHT20_ST_CHECK;
    dht20_status          = DHT20_STATUS_WAITING;
    dht20_temperature_x10 = 0;
    dht20_humidity_x10    = 0u;
    dht20_errors_in_row   = 0u;
    dht20_error_total     = 0u;
    dht20_busy_retries    = 0u;
    dht20_command_ms      = 0u;
    dht20_reg_step        = 0u;
    dht20_reg_step_ms     = 0u;
}

dht20_status_t dht20_get_status(void)
{
    return dht20_status;
}

uint8_t dht20_get_temperature_x10(int16_t *value)
{
    if ((value == 0) || (dht20_status != DHT20_STATUS_OK))
    {
        return 0u;
    }
    *value = dht20_temperature_x10;
    return 1u;
}

uint8_t dht20_get_humidity_x10(uint16_t *value)
{
    if ((value == 0) || (dht20_status != DHT20_STATUS_OK))
    {
        return 0u;
    }
    *value = dht20_humidity_x10;
    return 1u;
}

uint32_t dht20_get_error_count(void)
{
    return dht20_error_total;
}

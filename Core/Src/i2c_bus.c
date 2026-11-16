/*
 * i2c_bus.c
 *
 * Purpose: shared I2C1 access with error counting and bus recovery
 *          (see i2c_bus.h).
 * HAL:     HAL_I2C_Master_Transmit / Receive, HAL_I2C_DeInit / Init
 *          (this is a hardware module).
 */
#include "i2c_bus.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c1;          /* defined by CubeMX in main.c */

#define I2C_BUS_RECOVER_AFTER  3u        /* bus-level errors in a row */

static uint8_t  i2c_bus_error_count;
static uint32_t i2c_bus_recover_count;

void i2c_bus_init(void)
{
    i2c_bus_error_count   = 0u;
    i2c_bus_recover_count = 0u;
}

static void i2c_bus_recover(void)
{
    (void)HAL_I2C_DeInit(&hi2c1);
    (void)HAL_I2C_Init(&hi2c1);         /* includes a peripheral software reset */
    i2c_bus_error_count = 0u;
    i2c_bus_recover_count++;
}

static void i2c_bus_bus_error(void)
{
    i2c_bus_error_count++;
    if (i2c_bus_error_count >= I2C_BUS_RECOVER_AFTER)
    {
        i2c_bus_recover();
    }
}

/* 1 if a transfer can start now. Skips the 25 ms HAL wait on a stuck bus. */
static uint8_t i2c_bus_is_idle(void)
{
    if ((__HAL_I2C_GET_FLAG(&hi2c1, I2C_FLAG_BUSY) != RESET) ||
        (hi2c1.State != HAL_I2C_STATE_READY))
    {
        i2c_bus_bus_error();
        return 0u;
    }
    return 1u;
}

static uint8_t i2c_bus_result(HAL_StatusTypeDef status)
{
    if (status == HAL_OK)
    {
        i2c_bus_error_count = 0u;
        return I2C_BUS_OK;
    }
    if ((status == HAL_ERROR) && (hi2c1.ErrorCode == HAL_I2C_ERROR_AF))
    {
        return I2C_BUS_FAIL;            /* NACK only: the device did not answer */
    }
    i2c_bus_bus_error();                /* timeout, bus error, busy, ... */
    return I2C_BUS_FAIL;
}

uint8_t i2c_bus_write(uint8_t addr7, const uint8_t *data, uint16_t len, uint32_t timeout_ms)
{
    if ((data == 0) || (len == 0u) || (i2c_bus_is_idle() == 0u))
    {
        return I2C_BUS_FAIL;
    }
    /* HAL does not modify the buffer; the cast only removes "const" */
    return i2c_bus_result(HAL_I2C_Master_Transmit(&hi2c1, (uint16_t)((uint16_t)addr7 << 1),
                                                  (uint8_t *)data, len, timeout_ms));
}

uint8_t i2c_bus_read(uint8_t addr7, uint8_t *data, uint16_t len, uint32_t timeout_ms)
{
    if ((data == 0) || (len == 0u) || (i2c_bus_is_idle() == 0u))
    {
        return I2C_BUS_FAIL;
    }
    return i2c_bus_result(HAL_I2C_Master_Receive(&hi2c1, (uint16_t)((uint16_t)addr7 << 1),
                                                 data, len, timeout_ms));
}

uint32_t i2c_bus_get_recover_count(void)
{
    return i2c_bus_recover_count;
}

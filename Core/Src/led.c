/*
 * led.c
 *
 * Purpose: on-board LEDs (see led.h).
 * HAL:     HAL_GPIO_WritePin (this is a hardware module).
 */
#include "led.h"
#include "main.h"               /* HAL, LED1/LED2 labels */
#include "board_config.h"

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
    uint8_t       on_level;
} led_hw_t;

static const led_hw_t led_hw[LED_COUNT] = {
    { LED1_GPIO_Port, LED1_Pin, BOARD_LED1_ON_LEVEL },
    { LED2_GPIO_Port, LED2_Pin, BOARD_LED2_ON_LEVEL }
};

static uint8_t led_on[LED_COUNT];

void led_set(led_id_t id, uint8_t on)
{
    uint8_t level;

    if ((uint32_t)id >= (uint32_t)LED_COUNT)
    {
        return;
    }
    led_on[id] = (on != 0u) ? 1u : 0u;
    level = (led_on[id] != 0u) ? led_hw[id].on_level : (uint8_t)(1u - led_hw[id].on_level);
    HAL_GPIO_WritePin(led_hw[id].port, led_hw[id].pin,
                      (level != 0u) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void led_toggle(led_id_t id)
{
    if ((uint32_t)id >= (uint32_t)LED_COUNT)
    {
        return;
    }
    led_set(id, (uint8_t)(1u - led_on[id]));
}

void led_init(void)
{
    led_set(LED_1, 0u);
    led_set(LED_2, 0u);
}

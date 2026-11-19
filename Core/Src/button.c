/*
 * button.c
 *
 * Purpose: button sampling, debouncing and events (see button.h).
 * Task:    button_read(), period 1 tick (10 ms).
 * HAL:     HAL_GPIO_ReadPin, HAL_GetTick (this is a hardware module).
 */
#include "button.h"
#include "main.h"               /* HAL, BTN_x_Pin / BTN_x_GPIO_Port labels */
#include "board_config.h"

#define BUTTON_DEBOUNCE_SAMPLES   3u      /* 3 equal samples = 30 ms stable  */
#define BUTTON_LONG_PRESS_TICKS 100u      /* 1 s held -> first long press    */
#define BUTTON_REPEAT_TICKS      20u      /* then one every 200 ms           */

/* Catch-up guard. Normally this task runs every 10 ms. After an overrun
 * the scheduler runs missed ticks back to back; samples taken microseconds
 * apart would weaken the debounce. A sample is only taken if at least
 * this much real time has passed since the previous one.                   */
#define BUTTON_MIN_SAMPLE_GAP_MS  5u

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
    uint8_t       pressed_level;
} button_hw_t;

static const button_hw_t button_hw[BUTTON_COUNT] = {
    { BTN_1_GPIO_Port,    BTN_1_Pin,    BOARD_BTN1_PRESSED_LEVEL     },
    { BTN_2_GPIO_Port,    BTN_2_Pin,    BOARD_BTN2_PRESSED_LEVEL     },
    { BTN_3_GPIO_Port,    BTN_3_Pin,    BOARD_BTN3_PRESSED_LEVEL     },
    { BTN_4_GPIO_Port,    BTN_4_Pin,    BOARD_BTN4_PRESSED_LEVEL     },
    { BTN_USER_GPIO_Port, BTN_USER_Pin, BOARD_BTN_USER_PRESSED_LEVEL }
};

typedef struct {
    uint8_t  stable;        /* debounced state, 1 = pressed                 */
    uint8_t  change_count;  /* samples in a row that differ from "stable"   */
    uint8_t  locked;        /* 1 = no events until the button is released   */
    uint8_t  press_flag;    /* "pressed" event waiting to be read           */
    uint8_t  long_flag;     /* "long press" event waiting to be read        */
    uint16_t hold_ticks;    /* ticks held, counts up to the long-press time */
    uint16_t repeat_ticks;  /* ticks until the next repeated long press     */
} button_state_t;

static button_state_t button_state[BUTTON_COUNT];
static uint32_t       button_last_sample_ms;
static uint8_t        button_sampled;

void button_init(void)
{
    uint8_t i;

    for (i = 0u; i < (uint8_t)BUTTON_COUNT; i++)
    {
        button_state[i].stable       = 0u;
        button_state[i].change_count = 0u;
        button_state[i].locked       = 0u;
        button_state[i].press_flag   = 0u;
        button_state[i].long_flag    = 0u;
        button_state[i].hold_ticks   = 0u;
        button_state[i].repeat_ticks = 0u;
    }
    button_last_sample_ms = 0u;
    button_sampled = 0u;
}

/* One button, one sample. level: 1 = pressed now (raw, not debounced). */
static void button_process(button_state_t *b, uint8_t level)
{
    /* Debounce: accept a new level only after N equal samples in a row */
    if (level != b->stable)
    {
        b->change_count++;
        if (b->change_count >= BUTTON_DEBOUNCE_SAMPLES)
        {
            b->stable       = level;
            b->change_count = 0u;
            b->hold_ticks   = 0u;
            b->repeat_ticks = 0u;
            if (level != 0u)
            {
                if (b->locked == 0u)
                {
                    b->press_flag = 1u;     /* released -> pressed: one event */
                }
            }
            else
            {
                b->locked = 0u;             /* released: unlock               */
            }
        }
    }
    else
    {
        b->change_count = 0u;
    }

    /* Long press: first event after 1 s, then one every 200 ms */
    if ((b->stable != 0u) && (b->locked == 0u))
    {
        if (b->hold_ticks < BUTTON_LONG_PRESS_TICKS)
        {
            b->hold_ticks++;
            if (b->hold_ticks == BUTTON_LONG_PRESS_TICKS)
            {
                b->long_flag    = 1u;
                b->repeat_ticks = BUTTON_REPEAT_TICKS;
            }
        }
        else
        {
            if (b->repeat_ticks > 0u)
            {
                b->repeat_ticks--;
            }
            if (b->repeat_ticks == 0u)
            {
                b->long_flag    = 1u;
                b->repeat_ticks = BUTTON_REPEAT_TICKS;
            }
        }
    }
}

void button_read(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t  i;
    uint8_t  level;

    if ((button_sampled != 0u) &&
        ((uint32_t)(now - button_last_sample_ms) < BUTTON_MIN_SAMPLE_GAP_MS))
    {
        return;                             /* catch-up run: skip this sample */
    }
    button_last_sample_ms = now;
    button_sampled = 1u;

    for (i = 0u; i < (uint8_t)BUTTON_COUNT; i++)
    {
        level = ((uint8_t)HAL_GPIO_ReadPin(button_hw[i].port, button_hw[i].pin)
                 == button_hw[i].pressed_level) ? 1u : 0u;
        button_process(&button_state[i], level);
    }
}

uint8_t button_is_pressed(button_id_t id)
{
    uint8_t flag;

    if ((uint32_t)id >= (uint32_t)BUTTON_COUNT)
    {
        return 0u;
    }
    flag = button_state[id].press_flag;
    button_state[id].press_flag = 0u;
    return flag;
}

uint8_t button_is_long_pressed(button_id_t id)
{
    uint8_t flag;

    if ((uint32_t)id >= (uint32_t)BUTTON_COUNT)
    {
        return 0u;
    }
    flag = button_state[id].long_flag;
    button_state[id].long_flag = 0u;
    return flag;
}

uint8_t button_is_held(button_id_t id)
{
    if ((uint32_t)id >= (uint32_t)BUTTON_COUNT)
    {
        return 0u;
    }
    return button_state[id].stable;
}

void button_clear_all(void)
{
    uint8_t i;

    for (i = 0u; i < (uint8_t)BUTTON_COUNT; i++)
    {
        button_state[i].press_flag = 0u;
        button_state[i].long_flag  = 0u;
        if (button_state[i].stable != 0u)
        {
            button_state[i].locked = 1u;    /* held now: wait for release */
        }
    }
}

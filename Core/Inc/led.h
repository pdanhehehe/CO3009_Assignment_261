/*
 * led.h
 *
 * Purpose: the two on-board LEDs.
 *   LED_1 (PA5, also D13 on the shield): heartbeat, toggles every 500 ms
 *         while the scheduler runs.
 *   LED_2 (PC9): error indicator (safety fault, sensor error or a task
 *         that could not be added).
 *
 * API:
 *   led_init()          both LEDs off
 *   led_set(id, on)     on = 1 turns the LED on
 *   led_toggle(id)
 *
 * Only led.c calls HAL (GPIO write).
 */
#ifndef LED_H
#define LED_H

#include <stdint.h>

typedef enum {
    LED_1 = 0,
    LED_2,
    LED_COUNT
} led_id_t;

void led_init(void);
void led_set(led_id_t id, uint8_t on);
void led_toggle(led_id_t id);

#endif /* LED_H */

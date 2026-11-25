/*
 * button.h
 *
 * Purpose: the five push buttons (BTN_1..BTN_4 on the two button modules
 *          and the USER button on the board): sampling, debouncing, press
 *          and long-press events.
 *
 * API:
 *   button_init()              all buttons released, no events
 *   button_read()              TASK, every 10 ms (1 tick)
 *   button_is_pressed(id)      1 once per press (flag cleared by the read)
 *   button_is_long_pressed(id) 1 once when held for 1 s, then once every
 *                              200 ms while still held (flag cleared by the read)
 *   button_is_held(id)         debounced state: 1 = pressed now
 *   button_clear_all()         drop all pending events; a button that is
 *                              held now gives no event until it is released
 *
 * Behaviour:
 *   - A level change is accepted after 3 equal samples in a row (30 ms).
 *   - The "pressed" event is raised when the press is accepted, once.
 *     Holding the button gives no extra "pressed" events, only the
 *     long-press events above.
 *   - Buttons are independent: two buttons pressed together give two events.
 *
 * Context: task context only. Only button.c calls HAL (GPIO read, tick).
 */
#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>

typedef enum {
    BUTTON_1 = 0,     /* D7  (PA8),  module 1, key CRW1 */
    BUTTON_2,         /* D8  (PA9),  module 1, key CRW2 */
    BUTTON_3,         /* D9  (PC7),  module 2, key CRW1 */
    BUTTON_4,         /* D10 (PB6),  module 2, key CRW2 */
    BUTTON_USER,      /* PC13, USER button on the board */
    BUTTON_COUNT
} button_id_t;

void    button_init(void);
void    button_read(void);
uint8_t button_is_pressed(button_id_t id);
uint8_t button_is_long_pressed(button_id_t id);
uint8_t button_is_held(button_id_t id);
void    button_clear_all(void);

#endif /* BUTTON_H */

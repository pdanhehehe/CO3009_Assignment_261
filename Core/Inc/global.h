/*
 * global.h
 *
 * Purpose: variables shared by the state machines (the course rule: shared
 *          variables live in global.h / global.c).
 *
 *   global_mode       current main mode (written only by fsm_mode.c)
 *   global_red_s      Red duration in seconds   } written only by
 *   global_green_s    Green duration in seconds } fsm_tuning.c, after the
 *   global_amber_s    Amber duration in seconds } new values were validated
 *
 * Invariant: global_red_s == global_green_s + global_amber_s, and each value
 * is inside its range in app_config.h. Red is not timed on its own: a road
 * is Red while the other road shows Green and then Amber.
 *
 * Context: task context only. No HAL calls.
 */
#ifndef GLOBAL_H
#define GLOBAL_H

#include <stdint.h>

typedef enum {
    GLOBAL_MODE_INIT = 0,   /* after reset: both roads Red for 2 s     */
    GLOBAL_MODE_AUTO,       /* automatic cycle                         */
    GLOBAL_MODE_MANUAL,     /* phase changed with a button             */
    GLOBAL_MODE_TUNING,     /* durations edited, both roads held Red   */
    GLOBAL_MODE_FAULT       /* safety fault: Red/Red until reset       */
} global_mode_t;

extern global_mode_t global_mode;
extern uint8_t       global_red_s;
extern uint8_t       global_green_s;
extern uint8_t       global_amber_s;

void global_init(void);

#endif /* GLOBAL_H */

/*
 * fsm_tuning.h
 *
 * Purpose: timing adjustment mode. Two parts run side by side:
 *
 * 1) Lights: the intersection is held all-Red while the durations change.
 *      TUNE_LIGHTS_CLEARING  the road that was Green shows Amber for
 *                            amber_s (an Amber already running keeps its
 *                            timer), then both roads go Red
 *      TUNE_LIGHTS_ALL_RED   both roads Red until the mode ends
 *
 * 2) User interface, on a copy of the durations:
 *      TUNE_EDIT     NEXT (BTN_2) selects Red -> Green -> Amber -> Red
 *                    UP (BTN_3) +1 s, DOWN (BTN_4) -1 s; hold to repeat;
 *                    the copy stays inside 1..99 s
 *                    SET (USER) validates the copy:
 *                      valid   -> copied to global_*_s, LCD "SAVED"
 *                      invalid -> NOT applied, LCD shows the reason,
 *                                 the copy is kept so it can be fixed
 *      TUNE_MESSAGE  the message stays 1.5 s, then back to TUNE_EDIT;
 *                    edit keys pressed meanwhile are ignored
 *
 * Valid durations (app_config.h): Amber 2..10 s, Green 3..90 s,
 * Red 5..99 s, and Red = Green + Amber. Leaving the mode with MODE discards
 * the copy if it was not saved. The new durations start in the automatic
 * cycle at AUTO_RED1_GREEN2, because the next mode starts from all-Red.
 *
 * API:
 *   fsm_tuning_enter()   called by fsm_mode.c when the mode starts
 *   fsm_tuning_run()     TASK, every 10 ms, only while in this mode
 *   fsm_tuning_validate(red, green, amber)   TUNE_RESULT_* (also for tests)
 *
 * No HAL calls.
 */
#ifndef FSM_TUNING_H
#define FSM_TUNING_H

#include <stdint.h>

typedef enum {
    TUNE_LIGHTS_CLEARING = 0,
    TUNE_LIGHTS_ALL_RED
} fsm_tuning_lights_t;

typedef enum {
    TUNE_EDIT = 0,
    TUNE_MESSAGE
} fsm_tuning_ui_t;

typedef enum {
    TUNE_FIELD_RED = 0,
    TUNE_FIELD_GREEN,
    TUNE_FIELD_AMBER,
    TUNE_FIELD_COUNT
} fsm_tuning_field_t;

typedef enum {
    TUNE_RESULT_OK = 0,
    TUNE_RESULT_AMBER_RANGE,
    TUNE_RESULT_GREEN_RANGE,
    TUNE_RESULT_RED_RANGE,
    TUNE_RESULT_SUM             /* Red != Green + Amber */
} fsm_tuning_result_t;

void                fsm_tuning_enter(void);
void                fsm_tuning_run(void);
fsm_tuning_result_t fsm_tuning_validate(uint8_t red_s, uint8_t green_s, uint8_t amber_s);
fsm_tuning_lights_t fsm_tuning_get_lights_state(void);
fsm_tuning_ui_t     fsm_tuning_get_ui_state(void);

#endif /* FSM_TUNING_H */

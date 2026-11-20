/*
 * fsm_tuning.c
 *
 * Purpose: timing adjustment mode state machine (see fsm_tuning.h).
 * Task:    fsm_tuning_run(), period 1 tick (10 ms), added by fsm_mode.c
 *          when the mode starts and deleted when it ends.
 * No HAL calls.
 */
#include "fsm_tuning.h"
#include "global.h"
#include "app_config.h"
#include "software_timer.h"
#include "traffic_light.h"
#include "button.h"
#include "display.h"

#define TUNE_MS_PER_S  1000u

/* LCD row 0 for each field (16 characters at most) */
static const char * const tune_title[TUNE_FIELD_COUNT] = {
    "TUNE  Edit RED",
    "TUNE  Edit GREEN",
    "TUNE  Edit AMBER"
};

static fsm_tuning_lights_t tune_lights = TUNE_LIGHTS_ALL_RED;
static fsm_tuning_ui_t     tune_ui     = TUNE_EDIT;
static fsm_tuning_field_t  tune_field  = TUNE_FIELD_RED;
static fsm_tuning_result_t tune_result = TUNE_RESULT_OK;
static uint8_t             tune_value[TUNE_FIELD_COUNT];   /* the edited copy */

fsm_tuning_result_t fsm_tuning_validate(uint8_t red_s, uint8_t green_s, uint8_t amber_s)
{
    if ((amber_s < APP_AMBER_MIN_S) || (amber_s > APP_AMBER_MAX_S))
    {
        return TUNE_RESULT_AMBER_RANGE;
    }
    if ((green_s < APP_GREEN_MIN_S) || (green_s > APP_GREEN_MAX_S))
    {
        return TUNE_RESULT_GREEN_RANGE;
    }
    if ((red_s < APP_RED_MIN_S) || (red_s > APP_RED_MAX_S))
    {
        return TUNE_RESULT_RED_RANGE;
    }
    if ((uint16_t)red_s != (uint16_t)((uint16_t)green_s + (uint16_t)amber_s))
    {
        return TUNE_RESULT_SUM;
    }
    return TUNE_RESULT_OK;
}

static void tune_show(void)
{
    display_show_text(0u, tune_title[tune_field]);

    if (tune_ui == TUNE_EDIT)
    {
        display_show_durations(1u, tune_value[TUNE_FIELD_RED], tune_value[TUNE_FIELD_GREEN],
                               tune_value[TUNE_FIELD_AMBER], (uint8_t)tune_field);
        return;
    }

    switch (tune_result)
    {
    case TUNE_RESULT_OK:
        display_show_text(1u, "SAVED");
        break;
    case TUNE_RESULT_AMBER_RANGE:
        display_show_range_error(1u, 'A', APP_AMBER_MIN_S, APP_AMBER_MAX_S);
        break;
    case TUNE_RESULT_GREEN_RANGE:
        display_show_range_error(1u, 'G', APP_GREEN_MIN_S, APP_GREEN_MAX_S);
        break;
    case TUNE_RESULT_RED_RANGE:
        display_show_range_error(1u, 'R', APP_RED_MIN_S, APP_RED_MAX_S);
        break;
    case TUNE_RESULT_SUM:
        display_show_sum_error(1u, (uint16_t)((uint16_t)tune_value[TUNE_FIELD_GREEN] +
                                              (uint16_t)tune_value[TUNE_FIELD_AMBER]));
        break;
    default:
        display_show_text(1u, "ERR");
        break;
    }
}

void fsm_tuning_enter(void)
{
    traffic_color_t road1 = traffic_get_color(TRAFFIC_ROAD_1);
    traffic_color_t road2 = traffic_get_color(TRAFFIC_ROAD_2);

    /* Lights: bring the intersection to all-Red through Amber */
    if ((road1 == TRAFFIC_RED) && (road2 == TRAFFIC_GREEN))
    {
        (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_AMBER);
        software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * TUNE_MS_PER_S);
        tune_lights = TUNE_LIGHTS_CLEARING;
    }
    else if ((road1 == TRAFFIC_GREEN) && (road2 == TRAFFIC_RED))
    {
        (void)traffic_set_state(TRAFFIC_AMBER, TRAFFIC_RED);
        software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * TUNE_MS_PER_S);
        tune_lights = TUNE_LIGHTS_CLEARING;
    }
    else if (((road1 == TRAFFIC_RED) && (road2 == TRAFFIC_AMBER)) ||
             ((road1 == TRAFFIC_AMBER) && (road2 == TRAFFIC_RED)))
    {
        tune_lights = TUNE_LIGHTS_CLEARING;  /* Amber in progress: finish it */
        if ((software_timer_is_running(SOFTWARE_TIMER_PHASE) == 0u) &&
            (software_timer_is_expired(SOFTWARE_TIMER_PHASE) == 0u))
        {
            software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * TUNE_MS_PER_S);
        }
    }
    else
    {
        (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_RED);
        software_timer_stop(SOFTWARE_TIMER_PHASE);
        tune_lights = TUNE_LIGHTS_ALL_RED;
    }

    /* User interface: edit a copy of the current durations */
    tune_value[TUNE_FIELD_RED]   = global_red_s;
    tune_value[TUNE_FIELD_GREEN] = global_green_s;
    tune_value[TUNE_FIELD_AMBER] = global_amber_s;
    tune_field  = TUNE_FIELD_RED;
    tune_ui     = TUNE_EDIT;
    tune_result = TUNE_RESULT_OK;
    tune_show();
}

void fsm_tuning_run(void)
{
    uint8_t next;
    uint8_t up;
    uint8_t down;
    uint8_t save;

    /* Part 1: lights */
    if ((tune_lights == TUNE_LIGHTS_CLEARING) &&
        (software_timer_is_expired(SOFTWARE_TIMER_PHASE) != 0u))
    {
        (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_RED);
        software_timer_stop(SOFTWARE_TIMER_PHASE);
        tune_lights = TUNE_LIGHTS_ALL_RED;
    }

    /* Read every event once, so none is left over for later */
    next = button_is_pressed(APP_BUTTON_NEXT);
    up   = button_is_pressed(APP_BUTTON_UP);
    up   = (uint8_t)(up | button_is_long_pressed(APP_BUTTON_UP));
    down = button_is_pressed(APP_BUTTON_DOWN);
    down = (uint8_t)(down | button_is_long_pressed(APP_BUTTON_DOWN));
    save = button_is_pressed(APP_BUTTON_SET);

    /* Part 2: user interface */
    switch (tune_ui)
    {
    case TUNE_EDIT:
        if (next != 0u)
        {
            tune_field = (fsm_tuning_field_t)(((uint8_t)tune_field + 1u) % (uint8_t)TUNE_FIELD_COUNT);
        }
        if ((up != 0u) && (tune_value[tune_field] < APP_EDIT_MAX_S))
        {
            tune_value[tune_field]++;
        }
        if ((down != 0u) && (tune_value[tune_field] > APP_EDIT_MIN_S))
        {
            tune_value[tune_field]--;
        }
        if (save != 0u)
        {
            tune_result = fsm_tuning_validate(tune_value[TUNE_FIELD_RED],
                                              tune_value[TUNE_FIELD_GREEN],
                                              tune_value[TUNE_FIELD_AMBER]);
            if (tune_result == TUNE_RESULT_OK)
            {
                global_red_s   = tune_value[TUNE_FIELD_RED];
                global_green_s = tune_value[TUNE_FIELD_GREEN];
                global_amber_s = tune_value[TUNE_FIELD_AMBER];
            }
            tune_ui = TUNE_MESSAGE;
            software_timer_set(SOFTWARE_TIMER_MESSAGE, APP_MESSAGE_MS);
        }
        break;

    case TUNE_MESSAGE:
        if (software_timer_is_expired(SOFTWARE_TIMER_MESSAGE) != 0u)
        {
            software_timer_stop(SOFTWARE_TIMER_MESSAGE);
            tune_ui = TUNE_EDIT;
        }
        break;                               /* edit keys are ignored here */

    default:
        tune_ui = TUNE_EDIT;
        break;
    }
    tune_show();
}

fsm_tuning_lights_t fsm_tuning_get_lights_state(void)
{
    return tune_lights;
}

fsm_tuning_ui_t fsm_tuning_get_ui_state(void)
{
    return tune_ui;
}

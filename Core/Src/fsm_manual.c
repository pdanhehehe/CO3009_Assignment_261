/*
 * fsm_manual.c
 *
 * Purpose: manual mode state machine (see fsm_manual.h).
 * Task:    fsm_manual_run(), period 1 tick (10 ms), added by fsm_mode.c
 *          when the mode starts and deleted when it ends.
 * No HAL calls.
 */
#include "fsm_manual.h"
#include "global.h"
#include "app_config.h"
#include "software_timer.h"
#include "traffic_light.h"
#include "button.h"
#include "display.h"

#define MAN_MS_PER_S  1000u

static fsm_manual_state_t man_state = MAN_RED1_GREEN2;

/* Start a state: set both roads in one call. Amber states start the phase
 * timer; Green states are held, so the timer is stopped. */
static void man_start(fsm_manual_state_t state)
{
    switch (state)
    {
    case MAN_RED1_AMBER2:
        (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_AMBER);
        software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * MAN_MS_PER_S);
        break;
    case MAN_GREEN1_RED2:
        (void)traffic_set_state(TRAFFIC_GREEN, TRAFFIC_RED);
        software_timer_stop(SOFTWARE_TIMER_PHASE);
        break;
    case MAN_AMBER1_RED2:
        (void)traffic_set_state(TRAFFIC_AMBER, TRAFFIC_RED);
        software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * MAN_MS_PER_S);
        break;
    case MAN_RED1_GREEN2:
    default:
        state = MAN_RED1_GREEN2;
        (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_GREEN);
        software_timer_stop(SOFTWARE_TIMER_PHASE);
        break;
    }
    man_state = state;
}

static void man_keep_amber_timer(void)
{
    if ((software_timer_is_running(SOFTWARE_TIMER_PHASE) == 0u) &&
        (software_timer_is_expired(SOFTWARE_TIMER_PHASE) == 0u))
    {
        software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * MAN_MS_PER_S);
    }
}

static void man_show(void)
{
    uint8_t amber = ((man_state == MAN_RED1_AMBER2) || (man_state == MAN_AMBER1_RED2)) ? 1u : 0u;

    display_show_lights("MANUAL", amber, software_timer_get_remaining_ms(SOFTWARE_TIMER_PHASE));
    display_show_info();
}

void fsm_manual_enter(void)
{
    traffic_color_t road1 = traffic_get_color(TRAFFIC_ROAD_1);
    traffic_color_t road2 = traffic_get_color(TRAFFIC_ROAD_2);

    if ((road1 == TRAFFIC_RED) && (road2 == TRAFFIC_AMBER))
    {
        man_state = MAN_RED1_AMBER2;        /* Amber in progress: finish it */
        man_keep_amber_timer();
    }
    else if ((road1 == TRAFFIC_AMBER) && (road2 == TRAFFIC_RED))
    {
        man_state = MAN_AMBER1_RED2;
        man_keep_amber_timer();
    }
    else if ((road1 == TRAFFIC_GREEN) && (road2 == TRAFFIC_RED))
    {
        man_start(MAN_GREEN1_RED2);         /* hold this Green */
    }
    else
    {
        man_start(MAN_RED1_GREEN2);         /* hold road 2 Green */
    }
    man_show();
}

void fsm_manual_run(void)
{
    uint8_t next = button_is_pressed(APP_BUTTON_NEXT);   /* read once: consumed */

    if (button_is_pressed(APP_BUTTON_SET) != 0u)
    {
        display_toggle_view();
    }

    switch (man_state)
    {
    case MAN_RED1_GREEN2:
        if (next != 0u)
        {
            man_start(MAN_RED1_AMBER2);
        }
        break;
    case MAN_RED1_AMBER2:
        if (software_timer_is_expired(SOFTWARE_TIMER_PHASE) != 0u)
        {
            man_start(MAN_GREEN1_RED2);     /* NEXT during Amber: ignored */
        }
        break;
    case MAN_GREEN1_RED2:
        if (next != 0u)
        {
            man_start(MAN_AMBER1_RED2);
        }
        break;
    case MAN_AMBER1_RED2:
        if (software_timer_is_expired(SOFTWARE_TIMER_PHASE) != 0u)
        {
            man_start(MAN_RED1_GREEN2);
        }
        break;
    default:
        man_start(MAN_RED1_GREEN2);
        break;
    }
    man_show();
}

fsm_manual_state_t fsm_manual_get_state(void)
{
    return man_state;
}

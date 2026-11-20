/*
 * fsm_automatic.c
 *
 * Purpose: automatic mode state machine (see fsm_automatic.h).
 * Task:    fsm_automatic_run(), period 1 tick (10 ms), added by fsm_mode.c
 *          when the mode starts and deleted when it ends.
 * No HAL calls: lights through traffic_light.c, time through
 * software_timer.c, LCD through display.c.
 */
#include "fsm_automatic.h"
#include "global.h"
#include "app_config.h"
#include "software_timer.h"
#include "traffic_light.h"
#include "button.h"
#include "display.h"

#define AUTO_MS_PER_S  1000u

static fsm_automatic_state_t auto_state = AUTO_RED1_GREEN2;

/* Start a state: set both roads in one call and restart the phase timer. */
static void auto_start(fsm_automatic_state_t state)
{
    traffic_color_t road1   = TRAFFIC_RED;
    traffic_color_t road2   = TRAFFIC_GREEN;
    uint8_t         seconds = global_green_s;

    switch (state)
    {
    case AUTO_RED1_AMBER2:
        road2   = TRAFFIC_AMBER;
        seconds = global_amber_s;
        break;
    case AUTO_GREEN1_RED2:
        road1   = TRAFFIC_GREEN;
        road2   = TRAFFIC_RED;
        break;
    case AUTO_AMBER1_RED2:
        road1   = TRAFFIC_AMBER;
        road2   = TRAFFIC_RED;
        seconds = global_amber_s;
        break;
    case AUTO_RED1_GREEN2:
    default:
        state = AUTO_RED1_GREEN2;
        break;
    }
    auto_state = state;
    (void)traffic_set_state(road1, road2);
    software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)seconds * AUTO_MS_PER_S);
}

/* An Amber phase that started in another mode continues with its timer.
 * Only if the timer is somehow stopped, a full Amber time is given. */
static void auto_keep_amber_timer(void)
{
    if ((software_timer_is_running(SOFTWARE_TIMER_PHASE) == 0u) &&
        (software_timer_is_expired(SOFTWARE_TIMER_PHASE) == 0u))
    {
        software_timer_set(SOFTWARE_TIMER_PHASE, (uint32_t)global_amber_s * AUTO_MS_PER_S);
    }
}

static void auto_show(void)
{
    display_show_lights("AUTO", 1u, software_timer_get_remaining_ms(SOFTWARE_TIMER_PHASE));
    display_show_info();
}

void fsm_automatic_enter(void)
{
    traffic_color_t road1 = traffic_get_color(TRAFFIC_ROAD_1);
    traffic_color_t road2 = traffic_get_color(TRAFFIC_ROAD_2);

    if ((road1 == TRAFFIC_RED) && (road2 == TRAFFIC_AMBER))
    {
        auto_state = AUTO_RED1_AMBER2;      /* Amber in progress: finish it */
        auto_keep_amber_timer();
    }
    else if ((road1 == TRAFFIC_AMBER) && (road2 == TRAFFIC_RED))
    {
        auto_state = AUTO_AMBER1_RED2;
        auto_keep_amber_timer();
    }
    else if ((road1 == TRAFFIC_GREEN) && (road2 == TRAFFIC_RED))
    {
        auto_start(AUTO_GREEN1_RED2);       /* keep Green, full Green time */
    }
    else
    {
        auto_start(AUTO_RED1_GREEN2);       /* both Red (or road 2 Green) */
    }
    auto_show();
}

void fsm_automatic_run(void)
{
    if (button_is_pressed(APP_BUTTON_SET) != 0u)
    {
        display_toggle_view();
    }

    if (software_timer_is_expired(SOFTWARE_TIMER_PHASE) != 0u)
    {
        switch (auto_state)
        {
        case AUTO_RED1_GREEN2: auto_start(AUTO_RED1_AMBER2); break;
        case AUTO_RED1_AMBER2: auto_start(AUTO_GREEN1_RED2); break;
        case AUTO_GREEN1_RED2: auto_start(AUTO_AMBER1_RED2); break;
        case AUTO_AMBER1_RED2: auto_start(AUTO_RED1_GREEN2); break;
        default:               auto_start(AUTO_RED1_GREEN2); break;
        }
    }
    auto_show();
}

fsm_automatic_state_t fsm_automatic_get_state(void)
{
    return auto_state;
}

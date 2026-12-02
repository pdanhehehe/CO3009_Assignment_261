/*
 * fsm_mode.c
 *
 * Purpose: mode-switching state machine (see fsm_mode.h).
 * Task:    fsm_mode_run(), period 1 tick (10 ms), added once by app.c.
 * No HAL calls.
 */
#include "fsm_mode.h"
#include "global.h"
#include "app_config.h"
#include "scheduler.h"
#include "software_timer.h"
#include "traffic_light.h"
#include "button.h"
#include "display.h"
#include "fsm_automatic.h"
#include "fsm_manual.h"
#include "fsm_tuning.h"

static uint32_t mode_task_id = SCH_INVALID_ID;     /* task of the active mode */
static uint32_t mode_switch_failures;

static void mode_show_fault(void)
{
    display_show_text(0u, "SAFETY FAULT");
    display_show_text(1u, "Reset the board");
}

static void mode_enter_fault(void)
{
    if (mode_task_id != SCH_INVALID_ID)
    {
        (void)SCH_Delete_Task(mode_task_id);
        mode_task_id = SCH_INVALID_ID;
    }
    (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_RED);  /* already forced by the fault */
    software_timer_stop(SOFTWARE_TIMER_PHASE);
    software_timer_stop(SOFTWARE_TIMER_MESSAGE);
    global_mode = GLOBAL_MODE_FAULT;
    mode_show_fault();
}

static void mode_switch(global_mode_t next)
{
    void   (*run)(void);
    void   (*enter)(void);
    uint32_t new_id;

    switch (next)
    {
    case GLOBAL_MODE_AUTO:
        run   = fsm_automatic_run;
        enter = fsm_automatic_enter;
        break;
    case GLOBAL_MODE_MANUAL:
        run   = fsm_manual_run;
        enter = fsm_manual_enter;
        break;
    case GLOBAL_MODE_TUNING:
        run   = fsm_tuning_run;
        enter = fsm_tuning_enter;
        break;
    default:
        return;                              /* not a mode with its own FSM */
    }

    /* 1. Add the new task first: if the scheduler is full, stay in the old
     *    mode (its task is still there) instead of having no FSM at all. */
    new_id = SCH_Add_Task(run, 0u, APP_TASK_FSM_PERIOD);
    if (new_id == SCH_INVALID_ID)
    {
        mode_switch_failures++;
        return;
    }

    /* 2. Remove the old task */
    if (mode_task_id != SCH_INVALID_ID)
    {
        (void)SCH_Delete_Task(mode_task_id);
    }
    mode_task_id = new_id;

    /* 3. No left-over events in the new mode */
    button_clear_all();
    software_timer_stop(SOFTWARE_TIMER_MESSAGE);

    /* 4. Enter the new mode: lights, phase timer, LCD */
    global_mode = next;
    enter();
}

void fsm_mode_init(void)
{
    mode_task_id         = SCH_INVALID_ID;
    mode_switch_failures = 0u;
    global_mode          = GLOBAL_MODE_INIT;
    (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_RED);
    software_timer_set(SOFTWARE_TIMER_PHASE, APP_STARTUP_ALL_RED_MS);
    display_show_text(0u, "TRAFFIC LIGHT");
    display_show_text(1u, "Starting...");
}

void fsm_mode_run(void)
{
    if ((traffic_is_fault() != 0u) && (global_mode != GLOBAL_MODE_FAULT))
    {
        mode_enter_fault();
        return;
    }

    switch (global_mode)
    {
    case GLOBAL_MODE_INIT:
        if (software_timer_is_expired(SOFTWARE_TIMER_PHASE) != 0u)
        {
            mode_switch(GLOBAL_MODE_AUTO);
        }
        break;
    case GLOBAL_MODE_AUTO:
        if (button_is_pressed(APP_BUTTON_MODE) != 0u)
        {
            mode_switch(GLOBAL_MODE_MANUAL);
        }
        break;
    case GLOBAL_MODE_MANUAL:
        if (button_is_pressed(APP_BUTTON_MODE) != 0u)
        {
            mode_switch(GLOBAL_MODE_TUNING);
        }
        break;
    case GLOBAL_MODE_TUNING:
        if (button_is_pressed(APP_BUTTON_MODE) != 0u)
        {
            mode_switch(GLOBAL_MODE_AUTO);
        }
        break;
    case GLOBAL_MODE_FAULT:
        mode_show_fault();
        break;
    default:
        mode_enter_fault();
        break;
    }
}

uint32_t fsm_mode_get_switch_failures(void)
{
    return mode_switch_failures;
}

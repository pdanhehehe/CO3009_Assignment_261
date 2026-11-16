/*
 * app_config.h
 *
 * Purpose: software settings of the application in one place: build mode,
 *          scheduler task periods, default and allowed light durations,
 *          button roles and user-interface timings.
 *          Hardware-dependent values are in board_config.h.
 *
 * Units: task delays and periods are scheduler ticks (1 tick = 10 ms,
 *        SCH_TICK_MS in scheduler.h); durations are seconds; UI times are ms.
 *
 * Used by: app.c, board_test.c, global.c, fsm_*.c, display.c.
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ---------------- Build mode -------------------------------------------------
 * APP_BUILD_NORMAL         : the traffic light application (default).
 * APP_BUILD_SCHEDULER_TEST : Step 4 scheduler test on the board.
 * APP_BUILD_MODULE_TEST    : Step 5 module demo on the board.
 * Change APP_BUILD_MODE, rebuild and flash. See docs/test_plan.md.          */
#define APP_BUILD_NORMAL          0u
#define APP_BUILD_SCHEDULER_TEST  1u
#define APP_BUILD_MODULE_TEST     2u

#ifndef APP_BUILD_MODE
#define APP_BUILD_MODE  APP_BUILD_NORMAL
#endif

/* ---------------- Scheduler tasks (ticks) ------------------------------------
 * The four 10 ms tasks keep the order in which they are added (equal due
 * times run first-in first-out): button -> software timer -> mode FSM ->
 * active mode FSM. So every FSM run sees fresh button and timer flags.     */
#define APP_TASK_START_DELAY        1u    /* the 10 ms tasks start at the
                                             first tick, so a timer set during
                                             start-up counts full ticks      */
#define APP_TASK_BUTTON_PERIOD      1u    /* 10 ms: button sampling          */
#define APP_TASK_TIMER_PERIOD       1u    /* 10 ms: software timers          */
#define APP_TASK_MODE_PERIOD        1u    /* 10 ms: mode-switching FSM       */
#define APP_TASK_FSM_PERIOD         1u    /* 10 ms: active mode FSM          */
#define APP_TASK_LCD_DELAY          5u    /* first run at 50 ms: the LCD needs
                                             >= 40 ms after power-up         */
#define APP_TASK_LCD_PERIOD         2u    /* 20 ms: one LCD step per run     */
#define APP_TASK_DHT20_DELAY       50u    /* first run at 500 ms: the DHT20
                                             needs >= 100 ms after power-up  */
#define APP_TASK_DHT20_PERIOD     200u    /* 2 s: one measurement            */
#define APP_TASK_HEARTBEAT_DELAY    0u
#define APP_TASK_HEARTBEAT_PERIOD  50u    /* 500 ms: LED1 toggles            */

/* ---------------- Light durations (seconds) ----------------------------------
 * Constraint: RED = GREEN + AMBER. In the automatic cycle a road is Red
 * exactly while the other road shows Green then Amber.                     */
#define APP_DEFAULT_RED_S     8u
#define APP_DEFAULT_GREEN_S   5u
#define APP_DEFAULT_AMBER_S   3u

#define APP_RED_MIN_S         5u
#define APP_RED_MAX_S        99u    /* two digits on the LCD */
#define APP_GREEN_MIN_S       3u
#define APP_GREEN_MAX_S      90u
#define APP_AMBER_MIN_S       2u
#define APP_AMBER_MAX_S      10u

/* Range of the value while it is being edited in the tuning mode. It is
 * wider than the valid ranges on purpose: an invalid value can be entered,
 * and it is rejected when the user tries to save it.                       */
#define APP_EDIT_MIN_S        1u
#define APP_EDIT_MAX_S       99u

/* ---------------- Button roles (button ids are in button.h) ------------------ */
#define APP_BUTTON_MODE   BUTTON_1      /* D7 : next mode                     */
#define APP_BUTTON_NEXT   BUTTON_2      /* D8 : manual: next phase;
                                           tuning: next duration           */
#define APP_BUTTON_UP     BUTTON_3      /* D9 : tuning: +1 s (hold: repeat)   */
#define APP_BUTTON_DOWN   BUTTON_4      /* D10: tuning: -1 s (hold: repeat)   */
#define APP_BUTTON_SET    BUTTON_USER   /* PC13: tuning: save;
                                           auto/manual: LCD line 2 view    */

/* ---------------- User interface (ms) ---------------------------------------- */
#define APP_STARTUP_ALL_RED_MS  2000u   /* both roads Red after reset          */
#define APP_MESSAGE_MS          1500u   /* "SAVED" / error message on the LCD  */

#endif /* APP_CONFIG_H */

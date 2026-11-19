/*
 * global.c
 *
 * Purpose: definitions of the shared variables (see global.h).
 * No HAL calls.
 */
#include "global.h"
#include "app_config.h"

/* The default durations must satisfy the same rules as user input */
_Static_assert(APP_DEFAULT_RED_S == (APP_DEFAULT_GREEN_S + APP_DEFAULT_AMBER_S),
               "default durations: RED must equal GREEN + AMBER");
_Static_assert((APP_DEFAULT_RED_S >= APP_RED_MIN_S) && (APP_DEFAULT_RED_S <= APP_RED_MAX_S) &&
               (APP_DEFAULT_GREEN_S >= APP_GREEN_MIN_S) && (APP_DEFAULT_GREEN_S <= APP_GREEN_MAX_S) &&
               (APP_DEFAULT_AMBER_S >= APP_AMBER_MIN_S) && (APP_DEFAULT_AMBER_S <= APP_AMBER_MAX_S),
               "default durations out of range");

global_mode_t global_mode    = GLOBAL_MODE_INIT;
uint8_t       global_red_s   = APP_DEFAULT_RED_S;
uint8_t       global_green_s = APP_DEFAULT_GREEN_S;
uint8_t       global_amber_s = APP_DEFAULT_AMBER_S;

void global_init(void)
{
    global_mode    = GLOBAL_MODE_INIT;
    global_red_s   = APP_DEFAULT_RED_S;
    global_green_s = APP_DEFAULT_GREEN_S;
    global_amber_s = APP_DEFAULT_AMBER_S;
}

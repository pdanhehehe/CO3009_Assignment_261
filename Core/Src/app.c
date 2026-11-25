/*
 * app.c
 *
 * Purpose: application start-up and the task table (see app.h).
 * Task:    app_heartbeat(), period 50 ticks (500 ms).
 * No HAL calls.
 */
#include "app.h"
#include "app_config.h"
#include "scheduler.h"

#if (APP_BUILD_MODE == APP_BUILD_NORMAL)

#include "global.h"
#include "software_timer.h"
#include "button.h"
#include "led.h"
#include "traffic_light.h"
#include "i2c_bus.h"
#include "lcd.h"
#include "dht20.h"
#include "display.h"
#include "fsm_mode.h"

static uint32_t app_task_add_failures;   /* must stay 0 (Live Expressions) */

static void app_add_task(void (*task)(void), uint32_t delay, uint32_t period)
{
    if (SCH_Add_Task(task, delay, period) == SCH_INVALID_ID)
    {
        app_task_add_failures++;
    }
}

/* LED1 shows that the scheduler runs. LED2 shows that something is wrong. */
static void app_heartbeat(void)
{
    uint8_t error = 0u;

    if ((traffic_is_fault() != 0u) ||
        (dht20_get_status() == DHT20_STATUS_ERROR) ||
        (app_task_add_failures != 0u) ||
        (fsm_mode_get_switch_failures() != 0u))
    {
        error = 1u;
    }
    led_toggle(LED_1);
    led_set(LED_2, error);
}

void app_init(void)
{
    SCH_Init();

    /* Modules. traffic_init() puts both roads to Red at once. */
    global_init();
    software_timer_init();
    led_init();
    traffic_init();
    button_init();
    i2c_bus_init();
    lcd_init();
    dht20_init();
    display_init();
    fsm_mode_init();
    app_task_add_failures = 0u;

    /* Order matters for the 10 ms tasks (see app_config.h) */
    app_add_task(button_read,        APP_TASK_START_DELAY,     APP_TASK_BUTTON_PERIOD);
    app_add_task(software_timer_run, APP_TASK_START_DELAY,     APP_TASK_TIMER_PERIOD);
    app_add_task(fsm_mode_run,       APP_TASK_START_DELAY,     APP_TASK_MODE_PERIOD);
    app_add_task(lcd_update,         APP_TASK_LCD_DELAY,       APP_TASK_LCD_PERIOD);
    app_add_task(dht20_task_measure, APP_TASK_DHT20_DELAY,     APP_TASK_DHT20_PERIOD);
    app_add_task(app_heartbeat,      APP_TASK_HEARTBEAT_DELAY, APP_TASK_HEARTBEAT_PERIOD);
}

#elif (APP_BUILD_MODE == APP_BUILD_SCHEDULER_TEST)

#include "board_test.h"

void app_init(void)
{
    SCH_Init();
    board_test_scheduler_init();
}

#elif (APP_BUILD_MODE == APP_BUILD_MODULE_TEST)

#include "board_test.h"

void app_init(void)
{
    SCH_Init();
    board_test_modules_init();
}

#else
#error "app.c: unknown APP_BUILD_MODE (see app_config.h)"
#endif

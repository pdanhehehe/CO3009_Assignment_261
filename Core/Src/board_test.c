/*
 * board_test.c
 *
 * Purpose: board test programs for Step 4 and Step 5 (see board_test.h).
 *          Not used by the normal application (APP_BUILD_NORMAL); the
 *          linker removes this code from that build.
 * No HAL calls.
 */
#include "board_test.h"
#include "scheduler.h"
#include "led.h"
#include "traffic_light.h"
#include "button.h"
#include "software_timer.h"
#include "i2c_bus.h"
#include "lcd.h"
#include "dht20.h"
#include "display.h"
#include "board_config.h"
#include "app_config.h"

/* =========================== Step 4: scheduler test =========================== */

#define TEST_LED1_PERIOD       50u    /* LED1 toggles every 500 ms           */
#define TEST_LED2_PERIOD      100u    /* LED2 toggles every 1 s              */
#define TEST_ONE_SHOT_DELAY   300u    /* one-shot after 3 s                  */
#define TEST_DELETE_DELAY     600u    /* after 6 s: delete the LED2 task     */
#define TEST_READD_DELAY     1000u    /* after 10 s: add the LED2 task again */
#define TEST_INSERT_COUNT       4u    /* one-shot tasks of the insert test   */

/* Results: watch them in Live Expressions (expected values in comments) */
volatile uint32_t test_add_failures       = 0u;     /* 0                         */
volatile uint32_t test_one_shot_runs      = 0u;     /* 1 (after 3 s)             */
volatile uint32_t test_delete_result      = 0xFFu;  /* 1 = SCH_DELETE_OK (6 s)   */
volatile uint32_t test_delete_done_result = 0xFFu;  /* 0 = SCH_DELETE_FAIL       */
volatile uint32_t test_order[TEST_INSERT_COUNT];    /* 2, 4, 1, 3                */
volatile uint32_t test_tick[TEST_INSERT_COUNT];     /* 150, 350, 550, 850        */
volatile uint32_t test_order_count        = 0u;     /* 4 (after 8.5 s)           */
volatile uint32_t test_late_ticks         = 0u;     /* 0                         */

static uint32_t test_id_led2     = SCH_INVALID_ID;
static uint32_t test_id_one_shot = SCH_INVALID_ID;

static uint32_t test_add(void (*task)(void), uint32_t delay, uint32_t period)
{
    uint32_t id = SCH_Add_Task(task, delay, period);

    if (id == SCH_INVALID_ID)
    {
        test_add_failures++;
    }
    return id;
}

/* Uses the scheduled time, so the result does not depend on task delays */
static void test_record(uint32_t tag)
{
    if (test_order_count < TEST_INSERT_COUNT)
    {
        test_order[test_order_count] = tag;
        test_tick[test_order_count]  = SCH_Get_Time();
        test_order_count++;
    }
}

static void test_toggle_led1(void)
{
    led_toggle(LED_1);
    test_late_ticks = SCH_Get_Late_Ticks();
}

static void test_toggle_led2(void)
{
    led_toggle(LED_2);
}

static void test_one_shot(void)
{
    test_one_shot_runs++;
    (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_OFF);   /* visible: road 1 Red */
}

static void test_delete(void)
{
    test_delete_result      = SCH_Delete_Task(test_id_led2);      /* LED2 stops    */
    test_delete_done_result = SCH_Delete_Task(test_id_one_shot);  /* must fail     */
}

static void test_readd(void)
{
    test_id_led2 = test_add(test_toggle_led2, 0u, TEST_LED2_PERIOD);  /* LED2 again */
}

static void test_insert_1(void) { test_record(1u); }
static void test_insert_2(void) { test_record(2u); }
static void test_insert_3(void) { test_record(3u); }
static void test_insert_4(void) { test_record(4u); }

void board_test_scheduler_init(void)
{
    uint8_t i;

    led_init();
    traffic_init();
    (void)traffic_set_state(TRAFFIC_OFF, TRAFFIC_OFF);   /* lights off at start */

    test_add_failures       = 0u;
    test_one_shot_runs      = 0u;
    test_delete_result      = 0xFFu;
    test_delete_done_result = 0xFFu;
    test_order_count        = 0u;
    test_late_ticks         = 0u;
    for (i = 0u; i < TEST_INSERT_COUNT; i++)
    {
        test_order[i] = 0u;
        test_tick[i]  = 0u;
    }

    /* Insert test, added first so the positions are exact:
     * empty list -> head -> tail -> middle. They must run as 2, 4, 1, 3. */
    (void)test_add(test_insert_1, 550u, 0u);    /* into the empty list */
    (void)test_add(test_insert_2, 150u, 0u);    /* goes to the head    */
    (void)test_add(test_insert_3, 850u, 0u);    /* goes to the tail    */
    (void)test_add(test_insert_4, 350u, 0u);    /* goes to the middle  */

    /* Guide test: two periodic tasks and one one-shot task */
    (void)test_add(test_toggle_led1, 0u, TEST_LED1_PERIOD);
    test_id_led2     = test_add(test_toggle_led2, 0u, TEST_LED2_PERIOD);
    test_id_one_shot = test_add(test_one_shot, TEST_ONE_SHOT_DELAY, 0u);

    /* Delete test: remove the LED2 task at 6 s, add it again at 10 s */
    (void)test_add(test_delete, TEST_DELETE_DELAY, 0u);
    (void)test_add(test_readd, TEST_READD_DELAY, 0u);
}

/* ============================ Step 5: module demo ============================= */

#define MODTEST_TIMER_MS    3000u
#define MODTEST_PHASES      4u

static const traffic_color_t modtest_phase_color[MODTEST_PHASES][TRAFFIC_ROAD_COUNT] = {
    { TRAFFIC_RED,   TRAFFIC_GREEN },
    { TRAFFIC_RED,   TRAFFIC_AMBER },
    { TRAFFIC_GREEN, TRAFFIC_RED   },
    { TRAFFIC_AMBER, TRAFFIC_RED   }
};

static uint8_t modtest_press[BUTTON_COUNT];
static uint8_t modtest_long;
static uint8_t modtest_phase;

static char modtest_digit(uint8_t value)
{
    return (char)('0' + (char)(value % 10u));
}

/* 10 ms task: buttons -> counters, LED2, lights, timer; LCD text */
static void modtest_run(void)
{
    char     line[BOARD_LCD_COLS + 1u];
    uint8_t  i;
    uint32_t left_ms;

    for (i = 0u; i < (uint8_t)BUTTON_COUNT; i++)
    {
        if (button_is_pressed((button_id_t)i) != 0u)
        {
            modtest_press[i]++;
            if (i == (uint8_t)BUTTON_1)
            {
                led_toggle(LED_2);
            }
            else if (i == (uint8_t)BUTTON_2)
            {
                modtest_phase = (uint8_t)((modtest_phase + 1u) % MODTEST_PHASES);
                (void)traffic_set_state(modtest_phase_color[modtest_phase][0],
                                        modtest_phase_color[modtest_phase][1]);
            }
            else if (i == (uint8_t)BUTTON_4)
            {
                software_timer_set(SOFTWARE_TIMER_MESSAGE, MODTEST_TIMER_MS);
            }
            else
            {
                /* BTN_3 and USER: counter only */
            }
        }
    }
    if (button_is_long_pressed(BUTTON_3) != 0u)
    {
        modtest_long++;
    }

    /* "C:abcde L:f T:g" */
    for (i = 0u; i < BOARD_LCD_COLS; i++)
    {
        line[i] = ' ';
    }
    line[BOARD_LCD_COLS] = '\0';
    line[0] = 'C';
    line[1] = ':';
    for (i = 0u; i < (uint8_t)BUTTON_COUNT; i++)
    {
        line[2u + i] = modtest_digit(modtest_press[i]);
    }
    line[8]  = 'L';
    line[9]  = ':';
    line[10] = modtest_digit(modtest_long);
    line[12] = 'T';
    line[13] = ':';
    if (software_timer_is_running(SOFTWARE_TIMER_MESSAGE) != 0u)
    {
        left_ms  = software_timer_get_remaining_ms(SOFTWARE_TIMER_MESSAGE);
        line[14] = modtest_digit((uint8_t)((left_ms + 999u) / 1000u));
    }
    else
    {
        line[14] = '-';
    }
    lcd_write_line(0u, line);
    display_show_environment(1u);
}

static void modtest_heartbeat(void)
{
    led_toggle(LED_1);
}

void board_test_modules_init(void)
{
    uint8_t i;

    software_timer_init();
    led_init();
    traffic_init();
    button_init();
    i2c_bus_init();
    lcd_init();
    dht20_init();
    display_init();

    for (i = 0u; i < (uint8_t)BUTTON_COUNT; i++)
    {
        modtest_press[i] = 0u;
    }
    modtest_long  = 0u;
    modtest_phase = 0u;
    (void)traffic_set_state(modtest_phase_color[0][0], modtest_phase_color[0][1]);

    /* Same periods as the application (app_config.h) */
    (void)test_add(button_read,        APP_TASK_START_DELAY,     APP_TASK_BUTTON_PERIOD);
    (void)test_add(software_timer_run, APP_TASK_START_DELAY,     APP_TASK_TIMER_PERIOD);
    (void)test_add(modtest_run,        APP_TASK_START_DELAY,     APP_TASK_FSM_PERIOD);
    (void)test_add(lcd_update,         APP_TASK_LCD_DELAY,       APP_TASK_LCD_PERIOD);
    (void)test_add(dht20_task_measure, APP_TASK_DHT20_DELAY,     APP_TASK_DHT20_PERIOD);
    (void)test_add(modtest_heartbeat,  APP_TASK_HEARTBEAT_DELAY, APP_TASK_HEARTBEAT_PERIOD);
}

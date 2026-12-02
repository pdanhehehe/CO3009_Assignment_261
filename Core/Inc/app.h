/*
 * app.h
 *
 * Purpose: start-up of the application. main.c calls app_init() once,
 *          after the CubeMX peripheral init and before starting TIM2.
 *
 * app_init() initialises the scheduler and all modules, puts both roads
 * to Red, and adds the scheduler tasks. What is started depends on
 * APP_BUILD_MODE in app_config.h (normal application or a board test).
 *
 * Tasks of the normal application (1 tick = 10 ms):
 *   task                  delay  period   added by
 *   button_read             1      1      app.c
 *   software_timer_run      1      1      app.c
 *   fsm_mode_run            1      1      app.c
 *   lcd_update              5      2      app.c
 *   dht20_task_measure     50    200      app.c
 *   app_heartbeat           0     50      app.c
 *   fsm_<mode>_run          0      1      fsm_mode.c, on each mode switch
 *   dht20 one-shot tasks    2/10   0      dht20.c
 *
 * No HAL calls (TIM2 is started in main.c).
 */
#ifndef APP_H
#define APP_H

void app_init(void);

#endif /* APP_H */

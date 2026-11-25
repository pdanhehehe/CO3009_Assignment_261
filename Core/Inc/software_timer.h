/*
 * software_timer.h
 *
 * Purpose: named software timers for the state machines. A timer counts
 *          down in 10 ms steps and raises an "expired" flag at zero.
 *
 * API:
 *   software_timer_init()                 stop all timers
 *   software_timer_run()                  TASK, every 10 ms (1 tick)
 *   software_timer_set(id, duration_ms)   (re)start; rounds UP to 10 ms
 *   software_timer_stop(id)               stop and clear the flag
 *   software_timer_is_expired(id)         1 after the time is up; the flag
 *                                         stays set until set() or stop()
 *   software_timer_is_running(id)         1 while counting
 *   software_timer_get_remaining_ms(id)   time left, 0 if not running
 *
 * Context: task context only (never called from an interrupt), so no
 * critical section is needed. No HAL calls.
 *
 * Note: the timer counts runs of its task. When the scheduler catches up
 * missed ticks it runs this task once per missed tick, so the timers stay
 * on time.
 */
#ifndef SOFTWARE_TIMER_H
#define SOFTWARE_TIMER_H

#include <stdint.h>

/* One timer per purpose */
typedef enum {
    SOFTWARE_TIMER_PHASE = 0,   /* length of the current light phase      */
    SOFTWARE_TIMER_MESSAGE,     /* how long a message stays on the LCD    */
    SOFTWARE_TIMER_COUNT
} software_timer_id_t;

void     software_timer_init(void);
void     software_timer_run(void);
void     software_timer_set(software_timer_id_t id, uint32_t duration_ms);
void     software_timer_stop(software_timer_id_t id);
uint8_t  software_timer_is_expired(software_timer_id_t id);
uint8_t  software_timer_is_running(software_timer_id_t id);
uint32_t software_timer_get_remaining_ms(software_timer_id_t id);

#endif /* SOFTWARE_TIMER_H */

/*
 * software_timer.c
 *
 * Purpose: named software timers (see software_timer.h).
 * Task:    software_timer_run(), period 1 tick (10 ms).
 * No HAL calls.
 */
#include "software_timer.h"
#include "scheduler.h"          /* SCH_TICK_MS */

typedef struct {
    uint32_t counter;           /* ticks left                   */
    uint8_t  running;           /* 1 while counting             */
    uint8_t  expired;           /* 1 when the time is up        */
} software_timer_t;

static software_timer_t software_timer[SOFTWARE_TIMER_COUNT];

void software_timer_init(void)
{
    uint8_t i;

    for (i = 0u; i < (uint8_t)SOFTWARE_TIMER_COUNT; i++)
    {
        software_timer[i].counter = 0u;
        software_timer[i].running = 0u;
        software_timer[i].expired = 0u;
    }
}

void software_timer_run(void)
{
    uint8_t i;

    for (i = 0u; i < (uint8_t)SOFTWARE_TIMER_COUNT; i++)
    {
        if (software_timer[i].running != 0u)
        {
            if (software_timer[i].counter > 0u)
            {
                software_timer[i].counter--;
            }
            if (software_timer[i].counter == 0u)
            {
                software_timer[i].running = 0u;
                software_timer[i].expired = 1u;
            }
        }
    }
}

void software_timer_set(software_timer_id_t id, uint32_t duration_ms)
{
    uint32_t ticks;

    if ((uint32_t)id >= (uint32_t)SOFTWARE_TIMER_COUNT)
    {
        return;
    }

    /* Round up, so the timer never expires earlier than asked.
     * Written without (ms + 9) to avoid an overflow for huge values. */
    ticks = duration_ms / SCH_TICK_MS;
    if ((duration_ms % SCH_TICK_MS) != 0u)
    {
        ticks++;
    }

    software_timer[id].counter = ticks;
    if (ticks == 0u)
    {
        software_timer[id].running = 0u;     /* 0 ms: expired at once */
        software_timer[id].expired = 1u;
    }
    else
    {
        software_timer[id].running = 1u;
        software_timer[id].expired = 0u;
    }
}

void software_timer_stop(software_timer_id_t id)
{
    if ((uint32_t)id >= (uint32_t)SOFTWARE_TIMER_COUNT)
    {
        return;
    }
    software_timer[id].counter = 0u;
    software_timer[id].running = 0u;
    software_timer[id].expired = 0u;
}

uint8_t software_timer_is_expired(software_timer_id_t id)
{
    if ((uint32_t)id >= (uint32_t)SOFTWARE_TIMER_COUNT)
    {
        return 0u;
    }
    return software_timer[id].expired;
}

uint8_t software_timer_is_running(software_timer_id_t id)
{
    if ((uint32_t)id >= (uint32_t)SOFTWARE_TIMER_COUNT)
    {
        return 0u;
    }
    return software_timer[id].running;
}

uint32_t software_timer_get_remaining_ms(software_timer_id_t id)
{
    if ((uint32_t)id >= (uint32_t)SOFTWARE_TIMER_COUNT)
    {
        return 0u;
    }
    if (software_timer[id].running == 0u)
    {
        return 0u;
    }
    if (software_timer[id].counter > (UINT32_MAX / SCH_TICK_MS))
    {
        return UINT32_MAX;                   /* saturate instead of wrapping */
    }
    return software_timer[id].counter * SCH_TICK_MS;
}

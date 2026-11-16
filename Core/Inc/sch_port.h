/**
 ******************************************************************************
 * @file    sch_port.h
 * @brief   Critical section for the scheduler (Cortex-M / STM32).
 *
 * Same method as the course reference (Week 11, sch_port.h):
 *   SCH_Lock()   saves PRIMASK and disables interrupts, returns the old value;
 *   SCH_Unlock() restores the saved PRIMASK.
 * Restoring the old value, instead of always enabling interrupts, keeps
 * nested calls safe (for example SCH_Add_Task called from code that has
 * already disabled interrupts).
 *
 * __get_PRIMASK, __disable_irq and __set_PRIMASK are CMSIS core functions
 * of the Cortex-M CPU, not HAL functions.
 *
 * Used by: scheduler.c only.
 ******************************************************************************
 */
#ifndef SCH_PORT_H
#define SCH_PORT_H

#include <stdint.h>

#ifdef SCH_HOST_TEST            /* host PC test build: no interrupts */
static inline uint32_t SCH_Lock(void)         { return 0u; }
static inline void     SCH_Unlock(uint32_t m) { (void)m; }
#else
#include "main.h"               /* CubeMX header: pulls in the CMSIS core */

static inline uint32_t SCH_Lock(void)
{
    uint32_t primask = __get_PRIMASK();   /* remember the old state */
    __disable_irq();                      /* PRIMASK = 1: block interrupts */
    return primask;
}

static inline void SCH_Unlock(uint32_t primask)
{
    __set_PRIMASK(primask);               /* restore the old state */
}
#endif

#endif /* SCH_PORT_H */

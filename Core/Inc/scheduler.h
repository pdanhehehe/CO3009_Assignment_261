/**
 ******************************************************************************
 * @file    scheduler.h
 * @brief   O(1) cooperative task scheduler.
 *
 * The task list is sorted by due time and every task stores its Delay
 * relative to the task before it, so SCH_Update only touches the head of
 * the list (O(1)). The list lives in a static array (no dynamic memory).
 *
 * Public API:
 *   SCH_Init()           Clear the task list. Call once, before starting TIM2.
 *   SCH_Add_Task()       Add a task. DELAY and PERIOD are in ticks
 *                        (1 tick = SCH_TICK_MS ms). PERIOD = 0 -> one-shot.
 *                        Returns the TaskID, or SCH_INVALID_ID if the list
 *                        is full or pFunc is NULL.
 *   SCH_Delete_Task()    Delete a task by TaskID. Returns SCH_DELETE_OK or
 *                        SCH_DELETE_FAIL (unknown ID, or a one-shot task
 *                        that has already run).
 *   SCH_Update()         Call from the TIM2 interrupt, once per tick. O(1).
 *   SCH_Dispatch_Tasks() Call repeatedly from while(1) in main().
 *   SCH_Get_Late_Ticks() Diagnostic: number of ticks that arrived while a
 *                        due task was still waiting to be dispatched.
 *   SCH_Get_Time()       Scheduled time in ticks. Called at the start of a
 *                        task, it returns the tick the task was scheduled
 *                        for, even when the task runs late (catch-up).
 *
 * Callers: main.c (init, dispatch loop, timer callback) and any task that
 * adds or deletes tasks. Tasks may call SCH_Add_Task / SCH_Delete_Task,
 * including deleting themselves.
 ******************************************************************************
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

#define SCH_MAX_TASKS    16u   /* size of the static task pool */
#define SCH_TICK_MS      10u   /* tick period in ms (TIM2 interrupt) */
#define SCH_INVALID_ID   0u    /* never used as a TaskID */
#define SCH_DELETE_OK    1u
#define SCH_DELETE_FAIL  0u

/* Convert milliseconds to ticks, rounding up. */
#define SCH_MS_TO_TICKS(ms)  (((uint32_t)(ms) + SCH_TICK_MS - 1u) / SCH_TICK_MS)

typedef struct {
    void   (*pTask)(void);   /* pointer to the task function */
    uint32_t Delay;          /* ticks after the previous task in the list (relative) */
    uint32_t Period;         /* period in ticks, 0 = one-shot task */
    uint8_t  RunMe;          /* 1 = this task is at the head and is due */
    uint32_t TaskID;         /* unique ID, SCH_INVALID_ID = slot is free */
    uint8_t  next;           /* added field: index of the next task in the list */
} sTask;

void     SCH_Init(void);
uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD);
uint8_t  SCH_Delete_Task(uint32_t taskID);
void     SCH_Update(void);          /* called in the timer interrupt */
void     SCH_Dispatch_Tasks(void);  /* called in while(1) */
uint32_t SCH_Get_Late_Ticks(void);
uint32_t SCH_Get_Time(void);

#endif /* SCHEDULER_H */

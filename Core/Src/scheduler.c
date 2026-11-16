/**
 ******************************************************************************
 * @file    scheduler.c
 * @brief   O(1) cooperative task scheduler (see scheduler.h for the API).
 *
 * Data structure
 *   A singly linked list stored in a static array of SCH_MAX_TASKS slots.
 *   Each slot links to the next one with the 'next' index. Free slots form
 *   a second linked list (free list), so taking or returning a slot is O(1).
 *   The task list is sorted by due time; each task stores its Delay
 *   relative to the task before it. Example: tasks due at ticks 5, 8, 8, 20
 *   are stored as  A(5) -> B(3) -> C(0) -> D(12).
 *
 * List time and pending ticks
 *   The list describes due times measured from a "list time" L. Normally L
 *   is the real tick count. If the head is already due but not dispatched
 *   yet (the CPU is busy with a long task), SCH_Update cannot move the list
 *   forward without breaking the order, so it only counts the tick in
 *   sch_pending (sch_pending = real time - L). SCH_Dispatch_Tasks later
 *   replays the pending ticks onto the list. As a result:
 *     - tasks still run in the order of their due times;
 *     - a periodic task is re-added relative to its own due time, so it
 *       does not drift and catches up after an overload;
 *     - SCH_Add_Task adds sch_pending to DELAY, so DELAY counts from now;
 *     - SCH_Get_Time returns the list time. At the start of a task this is
 *       the tick the task was scheduled for, even during catch-up.
 *
 * Critical sections
 *   SCH_Update runs in the TIM2 interrupt and touches the head and
 *   sch_pending. Every change to the list in main context is done between
 *   SCH_Lock() and SCH_Unlock() from sch_port.h (save PRIMASK, disable
 *   interrupts, restore PRIMASK; CMSIS core functions, not HAL), the same
 *   method as the course reference. Task functions are never called inside
 *   a critical section.
 ******************************************************************************
 */
#include "scheduler.h"
#include <stddef.h>
#include "sch_port.h"    /* SCH_Lock / SCH_Unlock (CMSIS); no HAL calls here */

#define SCH_NIL  0xFFu   /* "no slot" marker for the 'next' index */

_Static_assert((SCH_MAX_TASKS > 0u) && (SCH_MAX_TASKS < SCH_NIL),
               "SCH_MAX_TASKS must be between 1 and 254");

/* Shared with the TIM2 interrupt -> volatile. */
static volatile sTask    sch_tasks[SCH_MAX_TASKS];
static volatile uint8_t  sch_head;        /* first task, SCH_NIL if empty */
static volatile uint32_t sch_pending;     /* ticks not yet applied to the list */
static volatile uint32_t sch_late_ticks;  /* diagnostic counter */
static volatile uint32_t sch_ticks;       /* real time: ticks since SCH_Init */

/* Used in main context only (always inside a critical section). */
static uint8_t  sch_free;                 /* first free slot, SCH_NIL if full */
static uint32_t sch_next_id;              /* next TaskID to hand out */

/* ---------------------------------------------------------------------------
 * Internal helpers (call with interrupts disabled)
 * ------------------------------------------------------------------------- */

/* Keep the head invariant: head.RunMe == 1 exactly when head.Delay == 0.
 * An empty list has no list time, so the pending ticks are dropped. */
static void sch_update_head(void)
{
    uint8_t h = sch_head;

    if (h == SCH_NIL) {
        sch_pending = 0u;
    } else {
        sch_tasks[h].RunMe = (sch_tasks[h].Delay == 0u) ? 1u : 0u;
    }
}

/* Take a slot from the free list. Returns SCH_NIL if the pool is full. */
static uint8_t sch_alloc(void)
{
    uint8_t idx = sch_free;

    if (idx != SCH_NIL) {
        sch_free = sch_tasks[idx].next;
    }
    return idx;
}

/* Clear a slot and return it to the free list. Its TaskID dies here. */
static void sch_release(uint8_t idx)
{
    sch_tasks[idx].pTask  = NULL;
    sch_tasks[idx].Delay  = 0u;
    sch_tasks[idx].Period = 0u;
    sch_tasks[idx].RunMe  = 0u;
    sch_tasks[idx].TaskID = SCH_INVALID_ID;
    sch_tasks[idx].next   = sch_free;
    sch_free = idx;
}

static uint8_t sch_id_in_use(uint32_t id)
{
    uint8_t i;

    for (i = 0u; i < SCH_MAX_TASKS; i++) {
        if (sch_tasks[i].TaskID == id) {
            return 1u;
        }
    }
    return 0u;
}

/* IDs count up from 1 and skip 0. An ID is reused only after the 32-bit
 * counter wraps around, and never while a task still holds it. */
static uint32_t sch_new_id(void)
{
    uint32_t id;

    do {
        id = sch_next_id;
        sch_next_id++;
        if (sch_next_id == SCH_INVALID_ID) {
            sch_next_id = 1u;
        }
    } while (sch_id_in_use(id));
    return id;
}

/* Link slot idx into the list so that it is due 'delay' ticks after the
 * list time. A task due at the same time as existing tasks goes after
 * them (FIFO), so the run order inside one tick is deterministic. */
static void sch_insert(uint8_t idx, uint32_t delay)
{
    uint8_t prev = SCH_NIL;
    uint8_t cur  = sch_head;

    while ((cur != SCH_NIL) && (delay >= sch_tasks[cur].Delay)) {
        delay -= sch_tasks[cur].Delay;
        prev = cur;
        cur  = sch_tasks[cur].next;
    }

    sch_tasks[idx].Delay = delay;
    sch_tasks[idx].RunMe = 0u;
    sch_tasks[idx].next  = cur;

    if (cur != SCH_NIL) {
        /* delay < cur.Delay here, so cur.Delay stays >= 1 */
        sch_tasks[cur].Delay -= delay;
    }
    if (prev == SCH_NIL) {
        sch_head = idx;
    } else {
        sch_tasks[prev].next = idx;
    }
    sch_update_head();
}

/* ---------------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------------- */
void SCH_Init(void)
{
    uint32_t primask = SCH_Lock();
    uint8_t  i;

    for (i = 0u; i < SCH_MAX_TASKS; i++) {
        sch_tasks[i].pTask  = NULL;
        sch_tasks[i].Delay  = 0u;
        sch_tasks[i].Period = 0u;
        sch_tasks[i].RunMe  = 0u;
        sch_tasks[i].TaskID = SCH_INVALID_ID;
        sch_tasks[i].next   = ((uint8_t)(i + 1u) < SCH_MAX_TASKS) ? (uint8_t)(i + 1u) : SCH_NIL;
    }
    sch_free       = 0u;
    sch_head       = SCH_NIL;
    sch_pending    = 0u;
    sch_late_ticks = 0u;
    sch_ticks      = 0u;
    sch_next_id    = 1u;

    SCH_Unlock(primask);
}

uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD)
{
    uint32_t id = SCH_INVALID_ID;
    uint32_t primask;
    uint32_t delay;
    uint8_t  idx;

    if (pFunc == NULL) {
        return SCH_INVALID_ID;
    }

    primask = SCH_Lock();
    idx = sch_alloc();
    if (idx != SCH_NIL) {
        id = sch_new_id();
        sch_tasks[idx].pTask  = pFunc;
        sch_tasks[idx].Period = PERIOD;
        sch_tasks[idx].TaskID = id;

        /* DELAY counts from now; the list time is sch_pending ticks behind. */
        delay = DELAY + sch_pending;
        if (delay < DELAY) {
            delay = UINT32_MAX;   /* saturate instead of wrapping */
        }
        sch_insert(idx, delay);
    }
    SCH_Unlock(primask);

    return id;
}

uint8_t SCH_Delete_Task(uint32_t taskID)
{
    uint8_t  result = SCH_DELETE_FAIL;
    uint8_t  prev = SCH_NIL;
    uint8_t  cur;
    uint8_t  nxt;
    uint32_t primask;

    if (taskID == SCH_INVALID_ID) {
        return SCH_DELETE_FAIL;
    }

    primask = SCH_Lock();
    cur = sch_head;
    while ((cur != SCH_NIL) && (sch_tasks[cur].TaskID != taskID)) {
        prev = cur;
        cur  = sch_tasks[cur].next;
    }

    if (cur != SCH_NIL) {
        nxt = sch_tasks[cur].next;
        if (nxt != SCH_NIL) {
            /* Keep the due time of the following task unchanged. */
            sch_tasks[nxt].Delay += sch_tasks[cur].Delay;
        }
        if (prev == SCH_NIL) {
            sch_head = nxt;
        } else {
            sch_tasks[prev].next = nxt;
        }
        sch_release(cur);
        sch_update_head();
        result = SCH_DELETE_OK;
    }
    SCH_Unlock(primask);

    return result;
}

/* Runs in the TIM2 interrupt. No loops: O(1). */
void SCH_Update(void)
{
    uint8_t h = sch_head;

    sch_ticks++;                         /* real time always advances */
    if (h == SCH_NIL) {
        return;                          /* no tasks: nothing to count */
    }

    if ((sch_pending == 0u) && (sch_tasks[h].RunMe == 0u)) {
        /* Normal case: the list is up to date and the head is not due.
         * Head invariant: RunMe == 0 means Delay >= 1. */
        sch_tasks[h].Delay--;
        if (sch_tasks[h].Delay == 0u) {
            sch_tasks[h].RunMe = 1u;
        }
    } else {
        /* The head is due but not dispatched yet: remember the tick. */
        if (sch_pending != UINT32_MAX) {
            sch_pending++;
        }
        sch_late_ticks++;
    }
}

void SCH_Dispatch_Tasks(void)
{
    void   (*task)(void);
    uint32_t primask;
    uint32_t step;
    uint8_t  h;

    for (;;) {
        primask = SCH_Lock();
        h = sch_head;

        /* Replay pending ticks onto the head while it is not due yet. */
        if ((h != SCH_NIL) && (sch_tasks[h].RunMe == 0u) && (sch_pending > 0u)) {
            step = sch_tasks[h].Delay;   /* >= 1 */
            if (step > sch_pending) {
                step = sch_pending;
            }
            sch_tasks[h].Delay -= step;
            sch_pending        -= step;
            sch_update_head();
        }

        if ((h == SCH_NIL) || (sch_tasks[h].RunMe == 0u)) {
            SCH_Unlock(primask);
            return;                      /* nothing is due */
        }

        /* Remove the head from the list before calling its function. */
        sch_head = sch_tasks[h].next;
        task     = sch_tasks[h].pTask;

        if (sch_tasks[h].Period > 0u) {
            /* The list time equals this task's due time here, so the task
             * is re-added exactly one period after its due time. It is
             * back in the list before it runs, so it can delete itself. */
            sch_insert(h, sch_tasks[h].Period);
        } else {
            sch_release(h);              /* one-shot: its ID is no longer valid */
            sch_update_head();
        }
        SCH_Unlock(primask);

        task();                          /* never inside a critical section */
    }
}

uint32_t SCH_Get_Late_Ticks(void)
{
    return sch_late_ticks;
}

/* List time = real time - pending ticks. Read both values with interrupts
 * disabled so that a tick cannot arrive between the two reads. */
uint32_t SCH_Get_Time(void)
{
    uint32_t primask = SCH_Lock();
    uint32_t now = sch_ticks - sch_pending;

    SCH_Unlock(primask);
    return now;
}

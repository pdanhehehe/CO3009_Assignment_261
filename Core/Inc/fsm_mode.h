/*
 * fsm_mode.h
 *
 * Purpose: mode-switching state machine (the top level).
 *
 *   INIT    --2 s all-Red elapsed--> AUTO
 *   AUTO    --MODE (BTN_1)--------> MANUAL
 *   MANUAL  --MODE----------------> TUNING
 *   TUNING  --MODE----------------> AUTO
 *   any     --traffic fault-------> FAULT (stays until reset)
 *
 * Each mode has its own state machine, run by its own scheduler task.
 * On every switch this FSM:
 *   1. adds the task of the new mode (Delay 0, period 10 ms); if the
 *      scheduler is full, the switch does not happen;
 *   2. deletes the task of the old mode;
 *   3. clears the button events (a button still held gives no event in the
 *      new mode) and stops the message timer;
 *   4. writes global_mode and calls the enter function of the new mode,
 *      which sets the lights, the phase timer and the LCD.
 * The phase timer is NOT cleared here: it belongs to the light phase, and
 * an Amber that is running must finish on time in the new mode.
 *
 * API:
 *   fsm_mode_init()   INIT state: both roads Red, 2 s start-up timer
 *   fsm_mode_run()    TASK, every 10 ms, always present
 *   fsm_mode_get_switch_failures()   switches refused (scheduler full)
 *
 * No HAL calls.
 */
#ifndef FSM_MODE_H
#define FSM_MODE_H

#include <stdint.h>

void     fsm_mode_init(void);
void     fsm_mode_run(void);
uint32_t fsm_mode_get_switch_failures(void);

#endif /* FSM_MODE_H */

/*
 * fsm_automatic.h
 *
 * Purpose: automatic mode. The two roads cycle through four combined
 *          states; each state ends when the phase timer expires.
 *
 *   state              road 1  road 2  lasts
 *   AUTO_RED1_GREEN2   Red     Green   green_s
 *   AUTO_RED1_AMBER2   Red     Amber   amber_s
 *   AUTO_GREEN1_RED2   Green   Red     green_s
 *   AUTO_AMBER1_RED2   Amber   Red     amber_s
 *   (then back to AUTO_RED1_GREEN2)
 *
 * API:
 *   fsm_automatic_enter()      called by fsm_mode.c when the mode starts
 *   fsm_automatic_run()        TASK, every 10 ms, only while in this mode
 *   fsm_automatic_get_state()  for debugging and tests
 *
 * Entry (what the lights do right after switching to this mode):
 *   - a road is Amber: keep that state and keep the phase timer running,
 *     so the Amber is never cut short;
 *   - one road is Green: keep it and give it a full Green time;
 *   - otherwise (both Red, e.g. after start-up or tuning): start the cycle
 *     at AUTO_RED1_GREEN2 with the current durations.
 *
 * Buttons: USER switches LCD row 1 between environment and durations.
 * The MODE button is handled by fsm_mode.c. No HAL calls.
 */
#ifndef FSM_AUTOMATIC_H
#define FSM_AUTOMATIC_H

typedef enum {
    AUTO_RED1_GREEN2 = 0,
    AUTO_RED1_AMBER2,
    AUTO_GREEN1_RED2,
    AUTO_AMBER1_RED2
} fsm_automatic_state_t;

void                  fsm_automatic_enter(void);
void                  fsm_automatic_run(void);
fsm_automatic_state_t fsm_automatic_get_state(void);

#endif /* FSM_AUTOMATIC_H */

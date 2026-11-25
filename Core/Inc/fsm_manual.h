/*
 * fsm_manual.h
 *
 * Purpose: manual mode. The user moves the intersection to the next phase
 *          with the NEXT button (BTN_2). Green phases are held as long as
 *          the user wants; Amber phases always last amber_s and then move on
 *          by themselves, so Green -> Red always passes through Amber.
 *
 *   state             road 1  road 2  leaves on
 *   MAN_RED1_GREEN2   Red     Green   NEXT  -> MAN_RED1_AMBER2
 *   MAN_RED1_AMBER2   Red     Amber   timer -> MAN_GREEN1_RED2
 *   MAN_GREEN1_RED2   Green   Red     NEXT  -> MAN_AMBER1_RED2
 *   MAN_AMBER1_RED2   Amber   Red     timer -> MAN_RED1_GREEN2
 *   NEXT pressed during Amber is ignored (and not remembered).
 *
 * API:
 *   fsm_manual_enter()      called by fsm_mode.c when the mode starts
 *   fsm_manual_run()        TASK, every 10 ms, only while in this mode
 *   fsm_manual_get_state()  for debugging and tests
 *
 * Entry: the lights stay as they are. A Green phase is held (phase timer
 * stopped); an Amber phase keeps its running timer and ends on time.
 *
 * Buttons: NEXT changes phase, USER switches LCD row 1. No HAL calls.
 */
#ifndef FSM_MANUAL_H
#define FSM_MANUAL_H

typedef enum {
    MAN_RED1_GREEN2 = 0,
    MAN_RED1_AMBER2,
    MAN_GREEN1_RED2,
    MAN_AMBER1_RED2
} fsm_manual_state_t;

void               fsm_manual_enter(void);
void               fsm_manual_run(void);
fsm_manual_state_t fsm_manual_get_state(void);

#endif /* FSM_MANUAL_H */

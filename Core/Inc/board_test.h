/*
 * board_test.h
 *
 * Purpose: small test programs that run on the board instead of the
 *          application, selected with APP_BUILD_MODE in app_config.h.
 *          Procedures and expected results: docs/test_plan.md.
 *
 * board_test_scheduler_init()   Step 4: scheduler test
 *   LED1 toggles every 0.5 s, LED2 every 1 s; road 1 turns Red after 3 s
 *   (one-shot task); the LED2 task is deleted at 6 s and added again at
 *   10 s; four one-shot tasks check insertion at head, middle and tail.
 *   Results in Live Expressions: test_* variables.
 *
 * board_test_modules_init()     Step 5: module demo
 *   LCD row 0 "C:abcde L:f T:g": press counters (last digit) of BTN_1..4
 *   and USER, long-press counter of BTN_3, seconds left of a 3 s software
 *   timer started by BTN_4. LCD row 1: temperature and humidity (every 2 s).
 *   BTN_1 toggles LED2, BTN_2 steps the lights through the 4 safe phases.
 *
 * No HAL calls: everything goes through the modules.
 */
#ifndef BOARD_TEST_H
#define BOARD_TEST_H

void board_test_scheduler_init(void);
void board_test_modules_init(void);

#endif /* BOARD_TEST_H */

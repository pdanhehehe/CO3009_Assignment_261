# Board Test Plan — Steps 4 to 7

This file lists the tests to run on the board and the expected results. Write the results in `docs/test_results.md`.

## 0. Selecting the program

The program that runs is chosen in `Core/Inc/app_config.h`:

```c
#define APP_BUILD_MODE  APP_BUILD_NORMAL
```

| Value | Program | Section |
|---|---|---|
| `APP_BUILD_SCHEDULER_TEST` | Step 4: scheduler test | 1 |
| `APP_BUILD_MODULE_TEST` | Step 5: module demo | 2 |
| `APP_BUILD_NORMAL` | The traffic light application | 3, 4 |

After changing the value: Project -> Build Project, then Run (or Debug to use Live Expressions). Set it back to `APP_BUILD_NORMAL` before committing.

Live Expressions only work in a Debug session through the STLink port; add each variable with "Add new expression". A `static` variable of a file can be added as `'scheduler.c'::sch_late_ticks`.

## 1. Step 4 — Scheduler test (`APP_BUILD_SCHEDULER_TEST`)

What runs: LED1 task every 50 ticks, LED2 task every 100 ticks, a one-shot task after 300 ticks, a task that deletes the LED2 task after 600 ticks, a task that adds it again after 1000 ticks, and four one-shot tasks added at the head, middle and tail of the list.

| # | Check | Expected |
|---|---|---|
| 1.1 | LED1 (PA5) and D13 | Toggle every 0.5 s |
| 1.2 | LED2 (PC9) | Toggles every 1 s (if it never lights, `BOARD_LED2_ON_LEVEL` may be wrong, see `docs/design.md` section 12) |
| 1.3 | Traffic light 1 | Off at start, Red after 3 s, stays Red; light 2 stays Off |
| 1.4 | LED2 between 6 s and 10 s | Stops blinking, then blinks again from 10 s |
| 1.5 | `test_one_shot_runs` | 1 |
| 1.6 | `test_delete_result` / `test_delete_done_result` | 1 / 0 |
| 1.7 | `test_order[0..3]` | 2, 4, 1, 3 |
| 1.8 | `test_tick[0..3]` | 150, 350, 550, 850 |
| 1.9 | `test_order_count` | 4 (after 8.5 s) |
| 1.10 | `test_add_failures`, `test_late_ticks` | 0, 0 |

Guide checklist: two LEDs with the right periods (1.1, 1.2); one-shot runs once and is removed (1.3, 1.5, 1.6); delete keeps the other tasks on time (1.1 during 1.4); insert at head, middle, tail (1.7, 1.8).

## 2. Step 5 — Module demo (`APP_BUILD_MODULE_TEST`)

LCD row 0: `C:abcde L:f T:g`
- `a b c d e`: last digit of the press counters of BTN_1, BTN_2, BTN_3, BTN_4, USER
- `f`: last digit of the long-press counter of BTN_3
- `g`: seconds left of a 3 s software timer started by BTN_4 (`-` when stopped)

LCD row 1: temperature and humidity, read every 2 s.

| # | Action | Expected |
|---|---|---|
| 2.1 | Start | LED1 blinks every 0.5 s; light 1 Red, light 2 Green; LCD shows text on both rows within 1 s |
| 2.2 | Wait 2 s | Row 1 shows `T: xx.xC H xx.x%`; breathe on the sensor: humidity rises within a few seconds |
| 2.3 | Press BTN_1 | First digit +1; LED2 toggles |
| 2.4 | Press BTN_1 20 times quickly | First digit +20 (back to the same digit): no double counts from bouncing |
| 2.5 | Press BTN_2 4 times | Lights: (Red, Amber) -> (Green, Red) -> (Amber, Red) -> (Red, Green) |
| 2.6 | Hold BTN_3 for 3 s | Third digit +1 only; `L` about +11 (one at 1 s, then one every 0.2 s) |
| 2.7 | Press BTN_4 | `T:3`, `T:2`, `T:1`, then `T:-` |
| 2.8 | Press USER | Fifth digit +1 |
| 2.9 | Press BTN_1 and BTN_4 together | Both counters +1 |
| 2.10 | Unplug the DHT20 for 10 s, plug it back | Row 1 shows `--.-` after about 6 s; values come back within 4 s |

Guide checklist: one press is not counted twice (2.4, 2.9); lights controlled through the module (2.5); LCD shows temperature and humidity, updated periodically (2.2); no HAL calls outside the modules and `main.c` (search the source for `HAL_`).

## 3. Step 6 — Application (`APP_BUILD_NORMAL`)

Default durations: Red 8 s, Green 5 s, Amber 3 s. Buttons: BTN_1 MODE, BTN_2 NEXT, BTN_3 UP, BTN_4 DOWN, USER SET.

| # | Action | Expected |
|---|---|---|
| 3.1 | Reset | Both Red for 2 s; LCD `TRAFFIC LIGHT` / `Starting...` |
| 3.2 | Wait | AUTO: (Red, Green) 5 s -> (Red, Amber) 3 s -> (Green, Red) 5 s -> (Amber, Red) 3 s -> repeat. LCD row 0 e.g. `AUTO   1R 2G  05` counting down; row 1 temperature and humidity |
| 3.3 | Press USER | Row 1 `R08  G05  A03`; press again: back to temperature and humidity |
| 3.4 | Press MODE during a Green | MANUAL: lights do not change; `MANUAL 1R 2G`; the Green stays as long as you wait |
| 3.5 | Press NEXT | The Green road turns Amber for 3 s (seconds shown), then the other road turns Green and stays |
| 3.6 | Press NEXT several times during the Amber | Ignored; after the Amber the new Green stays (no queued press) |
| 3.7 | Press MODE | TUNING: the Green road turns Amber for 3 s, then both Red; LCD `TUNE  Edit RED` / `>R08  G05  A03` |
| 3.8 | NEXT, UP, UP, SET | Green field 07; `ERR R=G+A=10 s` for 1.5 s; durations unchanged; then the edit screen with G07 |
| 3.9 | NEXT, NEXT (to Red), hold UP about 1 s, SET | R10 (one step on press, one at 1 s); `SAVED` |
| 3.10 | NEXT (Green), NEXT (Amber), DOWN, DOWN, SET | A01; `ERR A 2..10 s`; not applied |
| 3.11 | Press MODE | AUTO starts at (Red, Green) with Green 7 s, Amber 3 s; the unsaved A01 is discarded (row 1 after USER: `R10  G07  A03`) |
| 3.12 | In AUTO, press MODE during an Amber | MANUAL: the Amber still ends 3 s after it started, then the next Green stays |
| 3.13 | In MANUAL during a Green, press MODE twice quickly | TUNING then AUTO; the Green road goes through Amber; AUTO continues that Amber, then the cycle goes on |
| 3.14 | Hold UP, then press MODE to enter TUNING while still holding UP | The held UP does nothing in TUNING until it is released and pressed again |
| 3.15 | Press MODE many times quickly | One mode change per press; at no time are both roads Green, or one Green and the other Amber |
| 3.16 | Unplug the DHT20 | `--.-` after about 6 s and LED2 on; plug it back: values return and LED2 off |
| 3.17 | Live Expressions: `global_mode`, `global_red_s`, `global_green_s`, `global_amber_s`, `'scheduler.c'::sch_late_ticks` | Mode 1 AUTO / 2 MANUAL / 3 TUNING; durations as set; late ticks 0 |

Guide checklist: diagrams of the 3 state machines and the mode switching (`docs/design.md` section 7); all modes run and switch as designed (3.2-3.11); no HAL calls in `fsm_*.c`; edge cases: repeated presses (3.6, 3.15), switching while Amber (3.12, 3.13), invalid durations (3.8, 3.10).

## 4. Step 7 — Stability

| # | Check | Expected |
|---|---|---|
| 4.1 | Run in AUTO for at least 30 minutes (Debug session) | Lights keep the same timing (check one cycle with a stopwatch at the start and at the end) |
| 4.2 | `'scheduler.c'::sch_late_ticks` at the end | 0 |
| 4.3 | LED1 | Still blinking every 0.5 s; LED2 off |
| 4.4 | LCD | Countdown and environment still updating |

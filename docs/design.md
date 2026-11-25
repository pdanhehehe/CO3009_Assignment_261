# Design Notes

This document records the design decisions of the firmware and the reason for each one. Sections are added step by step as the project progresses. The tables are written so that they can be reused in the report.

## 1. Scheduler (Step 4)

Files: `Core/Inc/scheduler.h`, `Core/Src/scheduler.c`, `Core/Inc/sch_port.h`. The scheduler does not call any HAL function. Its critical sections use `SCH_Lock()` / `SCH_Unlock()` from `sch_port.h`, which only use three CMSIS core functions (`__get_PRIMASK`, `__disable_irq`, `__set_PRIMASK`), the same as the course reference scheduler (Week 11).

### 1.1 Decisions

| Topic | Decision | Reason |
|---|---|---|
| Tick | 10 ms, from the TIM2 update interrupt (f_TIM = 64 MHz, PSC = 6399, ARR = 99) | Required by the guide; T = (6399 + 1) x (99 + 1) / 64 MHz = 10 ms. |
| Data structure | Sorted singly linked list stored in a static array of 16 slots. Slots are linked by an 8-bit `next` index; free slots form a second list (free list). | Removing the head and linking a new task are O(1), with no shifting of elements and no dynamic memory (see 1.2). |
| Delay | Each task stores its Delay relative to the task before it. | `SCH_Update` only has to decrement the head, so it is O(1). |
| Equal due times | A new task goes after the tasks that are due at the same time (FIFO). | The run order inside one tick is deterministic and easy to predict. |
| Periodic tasks | Re-added one period after their own due time, before their function is called. | No drift; a task can delete itself while it runs. |
| One-shot tasks | Removed from the list before their function is called; their TaskID becomes invalid. | Deleting the ID of a finished one-shot fails instead of deleting another task. |
| Missed ticks | `SCH_Update` counts ticks that arrive while a due task is waiting (`sch_pending`); `SCH_Dispatch_Tasks` replays them (see 1.4). This is the extension suggested in the Week 11 lecture. | No tick is lost, tasks keep their order, and periodic tasks catch up. `SCH_Update` stays O(1). |
| TaskID | 32-bit counter starting at 1; 0 is never used; an ID that is still in use is never handed out again. | Unique IDs; a periodic task keeps its ID for its whole life. |
| Critical sections | `SCH_Lock()` / `SCH_Unlock()` in `sch_port.h`: save PRIMASK, disable interrupts, restore PRIMASK (same as the course reference, Week 11). | `SCH_Update` (interrupt) shares the head and `sch_pending` with main context. Restoring PRIMASK makes nested sections safe. |
| Task calls | Always outside critical sections. | Interrupts are never blocked while a task runs. |
| Capacity | `SCH_MAX_TASKS` = 16 | The full system has at most 9 tasks at the same time (section 9); 16 leaves a margin. |
| Errors | `SCH_Add_Task` returns 0 when the list is full or the function pointer is NULL; `SCH_Delete_Task` returns 0 for an unknown ID. | The caller can detect and handle the failure. |

### 1.2 Array or linked list

| Criterion | Sorted array (elements are shifted) | Linked list in a static array (chosen) |
|---|---|---|
| `SCH_Update` | O(1): element 0 | O(1): head |
| Remove the head in `SCH_Dispatch_Tasks` | O(n): shift every element | O(1): head = head.next |
| `SCH_Add_Task` | O(n) search + O(n) shift | O(n) search + O(1) link |
| `SCH_Delete_Task` | O(n) search + O(n) shift | O(n) search + O(1) unlink |
| Time with interrupts disabled | Longer (shifting) | Shorter |
| Memory (16 slots) | 16 x 20 bytes = 320 bytes | 16 x 24 bytes = 384 bytes (the extra `next` field plus padding) |
| Dynamic memory | None | None (static pool, no `malloc`) |

The course reference (Week 11, `scheduler_o1.c`) uses a sorted array and shifts the elements. The linked list costs 64 more bytes of RAM (out of 20 KB) but removes all element shifting. This matters most in `SCH_Dispatch_Tasks`, which removes the head every time a task runs.

### 1.3 How the list works

Each task stores its Delay relative to the task before it. Tasks due at ticks 5, 8, 8 and 20 are stored as:

```
head -> A(5) -> B(3) -> C(0) -> D(12)
```

- **`SCH_Update` (every tick, in the interrupt):** decrements the Delay of the head only. When it reaches 0, the head's `RunMe` is set to 1. B and C need no update, because their Delay is relative to A.
- **`SCH_Add_Task`:** walks the list and subtracts each Delay from the new task's Delay until it finds a task with a larger Delay. Example: adding E due at tick 10 gives 10 - 5 = 5, 5 - 3 = 2, 2 - 0 = 2, and 2 < 12, so E is linked before D with Delay 2, and D's Delay becomes 12 - 2 = 10:
  ```
  head -> A(5) -> B(3) -> C(0) -> E(2) -> D(10)
  ```
- **`SCH_Dispatch_Tasks` (in `while(1)`):** while the head is due, it removes the head, re-adds it if it is periodic (Delay = Period), and then calls the task function. A task with Delay 0 behind the head becomes due as soon as it becomes the head, so all tasks of the same tick run one after another.
- **`SCH_Delete_Task`:** finds the task by TaskID, adds its Delay to the next task (so the next task keeps its due time), and unlinks it.

Invariant kept by every function: the head's `RunMe` is 1 exactly when its Delay is 0; all other tasks have `RunMe` = 0.

### 1.4 Missed ticks

A tick is "missed" when the timer interrupt arrives while the head is already due but has not been dispatched yet, because another task is still running. A simple `SCH_Update` would do nothing in that case, so all later tasks would be delayed by one tick for every missed tick.

Instead, the list keeps a "list time" that can fall behind the real time:

- In normal operation the list time equals the real time and `SCH_Update` decrements the head.
- When the head is already due, `SCH_Update` only increments `sch_pending` (real time minus list time). This is still O(1).
- `SCH_Dispatch_Tasks` replays the pending ticks: it subtracts them from the head's Delay, at most up to the point where the head becomes due, then runs that task, and repeats. Each task therefore runs with the list time equal to its own due time, so a periodic task is re-added exactly one period after its due time.
- `SCH_Add_Task` adds `sch_pending` to DELAY, so DELAY always counts from the moment of the call.

The Week 11 lecture lists this drift as a known limit of the simple O(1) scheduler and suggests counting pending ticks as an extension; this design implements that extension.

Example: task A runs every 10 ticks. At tick 20 another task runs for 25 ticks (250 ms). Ticks 21 to 45 arrive while A is due, so `sch_pending` becomes 25. When the long task returns at tick 45, A runs three times in a row (for its slots at ticks 20, 30 and 40), and then runs again at ticks 50, 60, ... No tick is lost and A does not drift.

In normal operation every task must finish within one tick, so catching up should never happen. `SCH_Get_Late_Ticks()` returns how many ticks arrived late, so this can be checked on the board (expected value: 0). If the tasks need more CPU time than is available for a long period, no scheduler can catch up; the task periods and run times must keep the total load below 100 %.

### 1.5 Critical sections

All changes to the list from main context (`SCH_Init`, `SCH_Add_Task`, `SCH_Delete_Task`, and the remove/re-add/replay part of `SCH_Dispatch_Tasks`) run between `SCH_Lock()` and `SCH_Unlock()`, that is, with interrupts disabled. The longest one walks at most 16 slots plus one ID check over 16 slots, which takes a few microseconds at 64 MHz. A TIM2 interrupt that arrives meanwhile is not lost: its pending flag stays set and the interrupt runs right after interrupts are enabled again. All variables shared with the interrupt (such as `sch_tasks`, `sch_head` and `sch_pending`) are declared `volatile`.

### 1.6 Function summary

| Function | Complexity | Explanation |
|---|---|---|
| `SCH_Init` | O(n) | Clears all 16 slots, links them into the free list, empties the task list. |
| `SCH_Add_Task` | O(n) | Takes a free slot (O(1)), gives it a new TaskID, walks the list to the insert position and links it there (O(1)). |
| `SCH_Delete_Task` | O(n) | Searches by TaskID, adds the task's Delay to the next task, unlinks the slot and frees it. |
| `SCH_Update` | O(1) | Decrements the head's Delay and sets `RunMe` at 0; if the head is already due, counts the tick in `sch_pending`. No loops. |
| `SCH_Dispatch_Tasks` | O(n) per task run | Replays pending ticks, removes the due head (O(1)), re-adds a periodic task (O(n) insert) or frees a one-shot, then calls the task outside the critical section. Repeats until no task is due. |

### 1.7 Limits

- At most 16 tasks at the same time.
- TaskIDs wrap around after 4 294 967 295 IDs (about 1.36 years even at 100 new tasks per second). An ID that is still in use is never handed out again, but an old ID kept by the application for that long could match a new task.
- `sch_pending` saturates at its maximum value instead of wrapping.

### 1.8 Verification

Host tests (run on a PC with `gcc -std=gnu11 -Wall -Wextra -Werror`, not part of the firmware): the scheduler is compared with a reference model that stores absolute due times and runs tasks in (due time, insertion order).

| Test | What is checked |
|---|---|
| T1 | Guide example: toggle every 50 ticks and every 100 ticks together, one-shot after 300 ticks runs exactly once and its ID becomes invalid |
| T2 | Insert at the head, in the middle, at the tail, and with equal Delay (FIFO) |
| T3 | Delete the head, a middle task, the last task, an unknown ID, ID 0, a finished one-shot |
| T4 | A periodic task deletes itself |
| T5 | A task deletes another task due in the same tick |
| T6 | A task adds a one-shot with Delay 0 (it runs in the same tick, after the others) |
| T7 | Full list: `SCH_Add_Task` returns 0; a running one-shot has already freed its slot |
| T8 | A task that runs for 25 ticks: no tick lost, order kept, periodic tasks catch up without drift |
| T9 | TaskIDs are unique and increasing; a periodic task keeps its ID; a NULL function is rejected |
| T10 | Random add/delete for 20 seeds x 20 000 ticks, compared with the reference model |
| T11 | Same as T10 with long-running tasks (catch-up and overload) |
| T12 | A task adds a task while the scheduler is catching up (DELAY counts from the call) |

The list invariants (no lost slots, unique IDs, `RunMe` rule) are checked after every step, about 277 million checks in total, with 0 failures. To check that the tests can find real bugs, bugs were inserted into the scheduler one at a time (for example a wrong FIFO comparison, the Delay not passed on after a delete, a periodic task re-added from the current time, pending ticks ignored by `SCH_Add_Task`, late ticks dropped, `RunMe` not updated, a task called inside a critical section); every one was detected.

The scheduler (with `sch_port.h` and the STM32F1 HAL headers) was also compiled with `arm-none-eabi-gcc` 13.2 (`-mcpu=cortex-m3 -std=gnu11 -Wall -Wextra`) without warnings. `SCH_Update` compiles to straight-line code with no loop.

Board tests (checklist of Step 4 in the guide): procedure and expected values in `docs/test_plan.md`, section 1; results in `docs/test_results.md`.

## 2. System structure

### 2.1 Layers

```
                 main.c (CubeMX init, TIM2 start, ISR -> SCH_Update, while(1) -> SCH_Dispatch_Tasks)
                                   |
                     app.c (start-up, task table)
                                   |
   +-------------------- software layer (no HAL) --------------------+
   | fsm_mode.c   fsm_automatic.c   fsm_manual.c   fsm_tuning.c      |
   | display.c (LCD layout)   global.c (shared variables)            |
   | software_timer.c         scheduler.c (+ sch_port.h, CMSIS only) |
   +------------------------------------------------------------------+
                                   |
   +------------- hardware modules (the only HAL users) --------------+
   | traffic_light.c  button.c  led.c  lcd.c  dht20.c  i2c_bus.c      |
   +------------------------------------------------------------------+
                                   |
                     board_config.h (all board-dependent values)
```

A search for `HAL_` in `fsm_*.c`, `global.c`, `display.c`, `software_timer.c`, `scheduler.c` and `app.c` finds nothing.

### 2.2 Files

| File (`Core/Inc/*.h`, `Core/Src/*.c`) | Role | Calls HAL? |
|---|---|---|
| `main.c` (CubeMX) | Peripheral init, `app_init()`, TIM2 start, `HAL_TIM_PeriodElapsedCallback` -> `SCH_Update()`, `while(1)` -> `SCH_Dispatch_Tasks()` | Yes |
| `board_config.h` | Board-dependent values: light colour codes, button pressed level, LED on level, I2C addresses, LCD size, PCF8574 bit map | - |
| `app_config.h` | Build mode, task periods, default and allowed durations, button roles, UI times | - |
| `app.h` / `app.c` | Start-up of all modules and the task table; heartbeat task | No |
| `scheduler.h` / `scheduler.c` / `sch_port.h` | O(1) cooperative scheduler (section 1) | No (CMSIS PRIMASK only) |
| `software_timer.h` / `.c` | Named software timers, updated by a 10 ms task | No |
| `global.h` / `.c` | Shared variables: current mode, Red/Green/Amber durations | No |
| `button.h` / `.c` | 5 buttons: sampling, debounce, press and long-press events | Yes (GPIO read, tick) |
| `traffic_light.h` / `.c` | Both light modules; the only function that sets the lights; safety check | Yes (GPIO write) |
| `led.h` / `.c` | LED1 heartbeat, LED2 error indicator | Yes (GPIO write) |
| `i2c_bus.h` / `.c` | Shared I2C1 access, error counting, bus recovery | Yes (I2C) |
| `lcd.h` / `.c` | HD44780 16x2 through PCF8574, buffered, non-blocking init | Yes (tick only; I2C through `i2c_bus`) |
| `dht20.h` / `.c` | DHT20 measurement as short steps and one-shot tasks, CRC, conversion | Yes (tick only; I2C through `i2c_bus`) |
| `display.h` / `.c` | LCD screen layout and number formatting | No |
| `fsm_mode.h` / `.c` | Mode-switching state machine | No |
| `fsm_automatic.h` / `.c` | Automatic mode state machine | No |
| `fsm_manual.h` / `.c` | Manual mode state machine | No |
| `fsm_tuning.h` / `.c` | Timing adjustment mode state machine | No |
| `board_test.h` / `.c` | Board test programs for Step 4 and Step 5 (selected by `APP_BUILD_MODE`) | No |

### 2.3 Build modes

`APP_BUILD_MODE` in `app_config.h` selects what `app_init()` starts:

| Value | Program | Used for |
|---|---|---|
| `APP_BUILD_NORMAL` (default) | The traffic light application | Normal use, demo |
| `APP_BUILD_SCHEDULER_TEST` | Scheduler test of the guide (two LEDs, one-shot, delete, insert order) | Step 4 checklist |
| `APP_BUILD_MODULE_TEST` | Small demo of every module | Step 5 checklist |

`main.c` is the same for all three. The test code of the other modes is removed by the linker (`--gc-sections`).

## 3. Supporting modules (Step 5)

### 3.1 Decisions

| Module | Decision | Reason |
|---|---|---|
| All | Every board-dependent value is in `board_config.h`; pins only through the CubeMX labels (`TL1_A_Pin`, ...) | A new measurement changes one file; the code does not depend on which Dx pin is wired to which Pxx. |
| Software timer | 2 named timers (`SOFTWARE_TIMER_PHASE`, `SOFTWARE_TIMER_MESSAGE`); durations in ms, rounded up to 10 ms; the expired flag stays set until the timer is set or stopped | One timer per purpose; rounding up never ends a phase early; a non-consuming flag can be read by more than one function. |
| Software timer | Updated by the task `software_timer_run()` every 10 ms (not in the interrupt) | Required by the guide; keeps the interrupt O(1). |
| Button | Sampled every 10 ms; a new level is accepted after 3 equal samples (30 ms) | Contact bounce lasts a few ms; 30 ms rejects it and still feels instant. |
| Button | "Pressed" event once, when the press is accepted; "long press" after 1 s, then every 200 ms while held; both flags are cleared when read | One press = one event; holding UP/DOWN repeats the step; holding gives no extra "pressed" events. |
| Button | `button_clear_all()` drops pending events and locks a button that is still held until it is released | Called on every mode switch: an old press or a held button does nothing in the new mode. |
| Button | A sample is skipped if less than 5 ms of real time passed since the previous one | If the scheduler ever replays missed ticks, three back-to-back samples would otherwise pass the debounce at once. |
| Traffic light | One function `traffic_set_state(road1, road2)` sets both roads together and checks the pair; an unsafe pair is never applied, both roads go Red and a fault is latched | The safety rule is enforced in one place, below the state machines (section 8). |
| Traffic light | Pins written in a glitch-free order (section 3.2) | Not even a 1 us unsafe pair on the outputs. |
| I2C bus | One module for the shared bus; NACK only fails that call; timeouts, bus errors and a stuck BUSY flag are counted, and after 3 the peripheral is reset (`HAL_I2C_DeInit` + `HAL_I2C_Init`) | A missing device does not disturb the other one; a stuck bus recovers by itself. |
| I2C bus | If BUSY is already set, the call returns at once instead of letting HAL wait 25 ms | A task never blocks for more than one tick. |
| LCD | The application writes into a 16x2 RAM buffer; the task sends only changed 8-character segments, one per run (about 3.5 ms of I2C) | Every run stays far below 10 ms; no slow "clear" command during normal operation; no flicker. |
| LCD | Initialisation as 7 steps, one per run of the 20 ms task (0x3, 0x3, 0x3, 0x2, function set + display off, clear, entry mode + display on); first run at 50 ms | The datasheet waits (>= 40 ms after power-up, >= 4.1 ms, >= 100 us, >= 1.53 ms) are done by the scheduler, never by a delay loop. A real-time check (>= 6 ms between steps) keeps the waits even if the scheduler ever replays missed runs back to back. |
| LCD | Each 4-bit transfer is [data, EN = 0] (when RS changes), [data, EN = 1], [data, EN = 0] | RS and data are stable before EN rises and while it falls; at 100 kHz one byte (90 us) is longer than every HD44780 timing. |
| LCD | If the LCD does not answer, the init restarts about 1 s later; the buffer is kept and written again | The LCD can be plugged in after start-up. |
| DHT20 | Status check -> (register init if needed) -> measure command -> one-shot read 100 ms later -> busy bit and CRC check; every 2 s | Datasheet sequence; waiting is done with one-shot tasks, so no task blocks. |
| DHT20 | Integer maths x10: RH = raw x 1000 / 2^20, T = raw x 2000 / 2^20 - 500, with rounding; raw < 2^20 so no 32-bit overflow | No floating point; -0.5 C is kept as -5 and printed "-0.5". |
| DHT20 | A failed read keeps the last valid value; after 3 failed reads in a row the values are shown as "--.-" and the status byte is checked again | A single bad read is invisible to the user; a lost sensor is shown honestly. |
| LED | LED1 toggles every 500 ms (heartbeat); LED2 is on for a safety fault, a sensor error, or a task that could not be added | Visible check that the scheduler runs and that nothing failed. |
| Display | Numbers formatted by hand (no `printf`), every line exactly 16 characters, ASCII only | No `%f` (not in newlib-nano), no overflow of the LCD width. |

### 3.2 Glitch-free light outputs

A road has two signals (A, B), so a colour change can take two pin writes, and for about a microsecond the module shows a third code. `traffic_set_state()` uses two rules so that this third code is never unsafe:

1. **Inside one road:** first set the signals that go 0 -> 1, then clear the signals that go 1 -> 0. On this board both signals of a road are on GPIOB, so each step is one register write and the in-between code is (old OR new): the old colour, the new colour, or Red (code 11). Example: Green (10) -> Amber (01) passes through Red (11), never through Off-then-Green.
2. **Between the roads:** a road that leaves Green is written first; a road that becomes Green is written last.

The host test replays every safe old pair -> safe new pair (13 x 13 = 169 cases) and checks the pins after every single write: no unsafe in-between state. The rules assume Red = 11 and Off = 00; `traffic_light.c` checks this with `_Static_assert`.

## 4. Buttons

| Button | Automatic | Manual | Timing adjustment |
|---|---|---|---|
| Button 1 (D7, MODE) | Go to Manual | Go to Timing adjustment | Go to Automatic (unsaved changes are discarded) |
| Button 2 (D8, NEXT) | - | Next phase (only in a Green phase; ignored during Amber) | Select the next duration: Red -> Green -> Amber -> Red |
| Button 3 (D9, UP) | - | - | +1 s (hold 1 s: repeat every 200 ms) |
| Button 4 (D10, DOWN) | - | - | -1 s (hold 1 s: repeat every 200 ms) |
| USER (PC13, SET) | LCD row 1: environment <-> durations | LCD row 1: environment <-> durations | Save (only if the values are valid) |

The roles are defined once, in `app_config.h` (`APP_BUTTON_MODE`, ...). Button 1 and 2 are on the first module, Button 3 and 4 on the second, so mode/phase keys and value keys are on separate modules.

## 5. Durations

| Item | Rule |
|---|---|
| Default | Red 8 s, Green 5 s, Amber 3 s |
| Ranges | Amber 2..10 s, Green 3..90 s, Red 5..99 s (two digits on the LCD) |
| Constraint | Red = Green + Amber |
| Why the constraint | In the automatic cycle road 1 is Red exactly while road 2 shows Green and then Amber (and the other way round). Red is therefore not timed on its own; the constraint makes the configured Red equal to the Red that is really shown. |
| Editing | The user edits a copy; UP/DOWN keep it inside 1..99 s (no underflow of the unsigned value, no 3-digit values). Values outside the valid ranges can be entered on purpose, so that invalid input can be shown and rejected. |
| Invalid value on SAVE | Not applied. The LCD shows the first rule that fails for 1.5 s, then the edit screen comes back with the copy unchanged so it can be corrected: `ERR A 2..10 s`, `ERR G 3..90 s`, `ERR R 5..99 s`, or `ERR R=G+A=13 s` (with the Red value that would be valid). |
| Valid value on SAVE | Copied to `global_red_s`, `global_green_s`, `global_amber_s`; the LCD shows `SAVED`. |
| When new values start | The intersection is all-Red during tuning, and the automatic mode starts again at `AUTO_RED1_GREEN2` with the new values (a defined safe phase). An Amber that is still running when tuning ends keeps its old length. |

## 6. LCD layout

| Screen | Row 0 | Row 1 |
|---|---|---|
| Start-up (2 s) | `TRAFFIC LIGHT` | `Starting...` |
| Automatic | `AUTO   1R 2G  05` (road 1, road 2, seconds left in the phase) | `T: 28.5C H 65.2%` or, after USER, ` R08  G05  A03` |
| Manual | `MANUAL 1R 2G` (seconds shown only during Amber) | as in Automatic |
| Timing adjustment | `TUNE  Edit GREEN` (the duration being edited) | `>R08  G05  A03` ('>' marks it) or a message for 1.5 s |
| Safety fault | `SAFETY FAULT` | `Reset the board` |

Colour letters: R Red, A Amber, G Green, `-` Off. The seconds are rounded up (4.2 s left shows `05`). Temperature and humidity show `--.-` until the first valid reading and after 3 failed readings.

## 7. State machines (Step 6)

### 7.1 Mode switching (`fsm_mode.c`)

```mermaid
stateDiagram-v2
    [*] --> INIT : reset (both roads Red)
    INIT --> AUTO : 2 s elapsed
    AUTO --> MANUAL : MODE
    MANUAL --> TUNING : MODE
    TUNING --> AUTO : MODE
    AUTO --> FAULT : traffic fault
    MANUAL --> FAULT : traffic fault
    TUNING --> FAULT : traffic fault
    FAULT --> [*] : reset only
```

| Current mode | Event | Next mode | Action on the switch |
|---|---|---|---|
| (reset) | - | INIT | Both roads Red; phase timer = 2 s; LCD start-up screen |
| INIT | phase timer expired | AUTO | Add `fsm_automatic_run` task; clear buttons; `fsm_automatic_enter()` |
| AUTO | MODE pressed | MANUAL | Add `fsm_manual_run`, delete `fsm_automatic_run`; clear buttons; stop message timer; `fsm_manual_enter()` |
| MANUAL | MODE pressed | TUNING | Add `fsm_tuning_run`, delete `fsm_manual_run`; clear buttons; stop message timer; `fsm_tuning_enter()` |
| TUNING | MODE pressed | AUTO | Add `fsm_automatic_run`, delete `fsm_tuning_run`; clear buttons; stop message timer; `fsm_automatic_enter()` |
| any | `traffic_is_fault()` | FAULT | Delete the mode task; stop timers; LCD fault screen; LED2 on |

The new task is added before the old one is deleted: if the scheduler were full, the switch is refused and the old mode keeps running (never "no state machine at all"). The phase timer is not cleared on a switch, because it belongs to the light phase: an Amber that is running finishes on time in the new mode.

### 7.2 Automatic mode (`fsm_automatic.c`)

```mermaid
stateDiagram-v2
    [*] --> AUTO_RED1_GREEN2 : enter, both Red
    AUTO_RED1_GREEN2 --> AUTO_RED1_AMBER2 : phase timer (green_s)
    AUTO_RED1_AMBER2 --> AUTO_GREEN1_RED2 : phase timer (amber_s)
    AUTO_GREEN1_RED2 --> AUTO_AMBER1_RED2 : phase timer (green_s)
    AUTO_AMBER1_RED2 --> AUTO_RED1_GREEN2 : phase timer (amber_s)
```

| State | Road 1 | Road 2 | Event | Next state | Action |
|---|---|---|---|---|---|
| AUTO_RED1_GREEN2 | Red | Green | phase timer expired | AUTO_RED1_AMBER2 | lights (Red, Amber); timer = amber_s |
| AUTO_RED1_AMBER2 | Red | Amber | phase timer expired | AUTO_GREEN1_RED2 | lights (Green, Red); timer = green_s |
| AUTO_GREEN1_RED2 | Green | Red | phase timer expired | AUTO_AMBER1_RED2 | lights (Amber, Red); timer = amber_s |
| AUTO_AMBER1_RED2 | Amber | Red | phase timer expired | AUTO_RED1_GREEN2 | lights (Red, Green); timer = green_s |
| any | - | - | USER pressed | same | toggle LCD row 1 view |

Entry (`fsm_automatic_enter`): if a road is Amber, the matching Amber state is used and the running phase timer is kept; if road 1 is Green, AUTO_GREEN1_RED2 with a full Green time; otherwise (both Red after start-up or tuning) the cycle starts at AUTO_RED1_GREEN2.

### 7.3 Manual mode (`fsm_manual.c`)

```mermaid
stateDiagram-v2
    [*] --> MAN_RED1_GREEN2 : enter (keeps the current lights)
    MAN_RED1_GREEN2 --> MAN_RED1_AMBER2 : NEXT
    MAN_RED1_AMBER2 --> MAN_GREEN1_RED2 : phase timer (amber_s)
    MAN_GREEN1_RED2 --> MAN_AMBER1_RED2 : NEXT
    MAN_AMBER1_RED2 --> MAN_RED1_GREEN2 : phase timer (amber_s)
```

| State | Road 1 | Road 2 | Event | Next state | Action |
|---|---|---|---|---|---|
| MAN_RED1_GREEN2 | Red | Green | NEXT pressed | MAN_RED1_AMBER2 | lights (Red, Amber); timer = amber_s |
| MAN_RED1_AMBER2 | Red | Amber | phase timer expired | MAN_GREEN1_RED2 | lights (Green, Red); stop timer (Green is held) |
| MAN_GREEN1_RED2 | Green | Red | NEXT pressed | MAN_AMBER1_RED2 | lights (Amber, Red); timer = amber_s |
| MAN_AMBER1_RED2 | Amber | Red | phase timer expired | MAN_RED1_GREEN2 | lights (Red, Green); stop timer |
| Amber states | - | - | NEXT pressed | same | ignored and not remembered |
| any | - | - | USER pressed | same | toggle LCD row 1 view |

The user decides how long a Green lasts, but cannot shorten an Amber: Green -> Red always passes through amber_s of Amber. Entry keeps the current lights (a Green is held, an Amber finishes on time).

### 7.4 Timing adjustment mode (`fsm_tuning.c`)

```mermaid
stateDiagram-v2
    state TUNING {
        [*] --> TUNE_LIGHTS_CLEARING : a road was Green or Amber
        [*] --> TUNE_LIGHTS_ALL_RED : both roads Red
        TUNE_LIGHTS_CLEARING --> TUNE_LIGHTS_ALL_RED : phase timer (amber_s)
        --
        [*] --> TUNE_EDIT
        TUNE_EDIT --> TUNE_EDIT : NEXT / UP / DOWN
        TUNE_EDIT --> TUNE_MESSAGE : SET (valid - save, invalid - reject)
        TUNE_MESSAGE --> TUNE_EDIT : message timer (1.5 s)
    }
```

The left region (lights) and the right region (user interface) run side by side in the same task.

| Part | State | Road 1 | Road 2 | Event | Next state | Action |
|---|---|---|---|---|---|---|
| Lights | TUNE_LIGHTS_CLEARING | Amber or Red | Red or Amber | phase timer expired | TUNE_LIGHTS_ALL_RED | lights (Red, Red); stop timer |
| Lights | TUNE_LIGHTS_ALL_RED | Red | Red | - | - | - |
| UI | TUNE_EDIT | - | - | NEXT | TUNE_EDIT | next field Red -> Green -> Amber |
| UI | TUNE_EDIT | - | - | UP / DOWN (or held) | TUNE_EDIT | copy +1 / -1, kept in 1..99 |
| UI | TUNE_EDIT | - | - | SET, valid | TUNE_MESSAGE | copy -> global durations; "SAVED"; message timer 1.5 s |
| UI | TUNE_EDIT | - | - | SET, invalid | TUNE_MESSAGE | nothing applied; error text; message timer 1.5 s |
| UI | TUNE_MESSAGE | - | - | message timer expired | TUNE_EDIT | edit screen with the copy |
| UI | TUNE_MESSAGE | - | - | NEXT / UP / DOWN / SET | TUNE_MESSAGE | ignored |

Entry: the road that was Green turns Amber (amber_s), a running Amber keeps its timer; the copy is loaded from the global durations and the Red field is selected.

## 8. Mode transitions in detail

For every switch: (1) lights right after the switch, (2) software timers and scheduler tasks, (3) time counters, (4) LCD, (5) why the two roads are never Green together.

| Switch | (1) Lights | (2) Timers and tasks | (3) Counters | (4) LCD | (5) Never both Green |
|---|---|---|---|---|---|
| Reset -> INIT | Pins Off during CubeMX init (microseconds), then Red/Red in `app_init()` before the tick starts | Scheduler started; 6 tasks added (section 9); phase timer = 2 s | Durations = defaults | Start-up screen | Red/Red |
| INIT -> AUTO | Red/Red -> AUTO_RED1_GREEN2 (only road 2 turns Green) | `fsm_automatic_run` added; button events cleared; phase timer = green_s | Phase countdown starts | `AUTO   1R 2G  05` / environment | One road changes, the other stays Red |
| AUTO -> MANUAL | Unchanged at the switch. Green: held. Amber: finishes, then the next Green is held | `fsm_manual_run` added, `fsm_automatic_run` deleted; buttons cleared; message timer stopped; phase timer stopped in a Green state, kept in an Amber state | Green countdown dropped; Amber countdown kept | `MANUAL 1R 2G`, row 1 unchanged | Same pair as before; manual mode only moves through Amber |
| MANUAL -> TUNING | The Green road turns Amber for amber_s, then Red/Red. An Amber already running finishes, then Red/Red | `fsm_tuning_run` added, `fsm_manual_run` deleted; buttons cleared; phase timer = amber_s (or kept), stopped at all-Red | Edit copy = current durations | `TUNE  Edit RED` / `>R08  G05  A03` | Green -> Amber -> Red; all-Red while editing |
| TUNING -> AUTO | All-Red -> AUTO_RED1_GREEN2. If the clearing Amber is still running: AUTO continues that Amber state, then the next Green | `fsm_automatic_run` added, `fsm_tuning_run` deleted; buttons cleared; message timer stopped; phase timer = green_s (or the Amber timer kept) | New durations from this first phase; an unsaved copy is discarded | AUTO screen | From all-Red only one road turns Green |
| any -> FAULT | Red/Red (forced by the traffic module) | Mode task deleted; timers stopped; no new task | - | `SAFETY FAULT` / `Reset the board`; LED2 on | Only Red/Red is accepted until reset |

Edge cases required by the guide:

- **Switching while a light is Amber:** the phase timer is not touched, so the Amber always lasts exactly amber_s in total, whatever mode comes next (host test: switch at every 70 ms of a full cycle, into every mode).
- **Pressing buttons repeatedly:** every press gives exactly one event; a press that is not used in the current mode is dropped at the next mode switch; NEXT during Amber is ignored and not queued; MODE pressed quickly several times walks through the modes one per press, and each switch keeps the rules above.
- **Invalid durations:** rejected with a message, never applied (section 5).

## 9. Scheduler tasks

| Task | Delay (ticks) | Period (ticks / ms) | Worst-case run time (estimate) | Description |
|---|---|---|---|---|
| `button_read` | 1 | 1 / 10 | < 20 us | Sample and debounce the 5 buttons |
| `software_timer_run` | 1 | 1 / 10 | < 5 us | Count down the software timers |
| `fsm_mode_run` | 1 | 1 / 10 | < 20 us (a switch: < 50 us) | Mode switching |
| `fsm_automatic_run` / `fsm_manual_run` / `fsm_tuning_run` | 0 (added on a switch) | 1 / 10 | < 100 us | The active mode; only one exists at a time |
| `lcd_update` | 5 | 2 / 20 | about 3.6 ms (40 I2C bytes) | One init step, or one changed 8-character segment |
| `dht20_task_measure` | 50 | 200 / 2000 | < 0.5 ms | Status check or measure command |
| `dht20_task_trigger` (one-shot) | 2 | 0 | < 0.5 ms | Measure command 20 ms after the status check |
| `dht20_task_read` (one-shot) | 10 (retry 2) | 0 | < 1 ms (9 bytes) | Read the result 100 ms after the command |
| `dht20_task_reg_init` (one-shot chain) | 2 | 0 | < 0.5 ms | Register init, only if the sensor is not calibrated |
| `app_heartbeat` | 0 | 50 / 500 | < 10 us | LED1 toggle, LED2 error indicator |

- **One-shot tasks** are used by the DHT20 driver for every wait of the datasheet (20 ms, 100 ms, retries), so no task ever waits.
- **Order inside one tick:** the four 10 ms tasks are added in the order button -> software timer -> mode FSM, and the active mode FSM is added later, so FIFO keeps them in this order every tick: each FSM run sees the button events and timer flags of the same tick.
- **Offsets:** the LCD task runs on odd ticks (5, 7, ...) and the DHT20 tasks on even ticks (50, 52, 60, ...), so their I2C transfers do not fall in the same tick (Week 11 guideline). The host simulation measured at most 40 I2C bytes in one tick, about 3.6 ms at 100 kHz.
- **Capacity:** 6 permanent tasks + 1 mode task + at most 1 DHT20 one-shot + 1 extra mode task for a moment during a switch = 9 of 16 slots.
- **Load:** the 10 ms tasks take about 1 % of the CPU; the LCD and DHT20 I2C transfers take at most about 3.6 ms in one tick, so every task finishes within one tick and the scheduler never has to replay missed ticks in normal operation (`SCH_Get_Late_Ticks()` stays 0).

## 10. Safety argument: the two roads are never Green together

1. **State machines:** every state of every mode requests a pair with at least one Red road (tables in section 7). Every Green ends in an Amber state that lasts amber_s; a mode switch never shortens an Amber.
2. **Traffic module:** `traffic_set_state()` is the only function that writes the light pins. It sets both roads in one call and refuses (Green, Green), (Green, Amber) and (Amber, Green): the outputs go Red/Red and a fault is latched, the mode FSM goes to FAULT, LED2 turns on.
3. **Pins:** the write order of section 3.2 never shows an unsafe pair, even between two pin writes.
4. **Reset:** the pins are low (Off) after reset and are set to Red/Red in `app_init()`, before the scheduler starts; the first Green comes 2 s later.
5. **Tests:** the host simulation checks rules 1-3 after every pin write and every tick (section 11).

## 11. Verification of the application

Host tests run on a PC (`gcc -Wall -Wextra -Werror`, with AddressSanitizer and UndefinedBehaviorSanitizer). They compile the real firmware files with mocked HAL functions and simulated hardware: the light pins, the buttons (with contact bounce), a PCF8574 + HD44780 LCD model that decodes the I2C bytes and checks the HD44780 timing, and a DHT20 model with status, busy bit and CRC. The test code is not part of the firmware.

| Test | What is checked |
|---|---|
| Lights, exhaustive | Every safe old pair -> every safe new pair: no unsafe pin state after any single write; unsafe requests rejected and latched |
| Software timer | Rounding up, exact expiry, stop, saturation |
| Buttons | Bouncing press = 1 event, short glitch ignored, long press at 1 s then every 200 ms, lock after `button_clear_all()`, two buttons together |
| Start-up and Automatic | Red/Red for exactly 2 s; Green 5 s, Amber 3 s exact; LCD text decoded from the I2C bytes equals the expected screen |
| Manual | Green held 20 s; NEXT -> Amber -> next Green; NEXT during Amber ignored and not queued; switching in Amber keeps the Amber length; an old or held button does nothing in the new mode |
| Timing adjustment | Clearing through Amber to all-Red; editing; every error message; invalid values not applied; SAVE applies; leaving discards; long-press repeat; 1..99 limits; new Green length used by Automatic |
| Switch everywhere | A switch into every mode at 230 points of a full cycle (687 runs) |
| Random stress | 3.2 million ticks with random presses, holds, bounces, two buttons at once, sensor faults; half of the runs also with random task overruns of 20 to 310 ms |
| DHT20 | Conversion incl. -0.5 C and the limits, CRC error keeps the last value, 3 errors -> `--.-`, recovery, busy retries, register init order and timing, missing sensor |
| LCD | Init sequence, LCD plugged in later, LCD lost and found again, stuck bus recovery without waiting on BUSY |
| Fault | An unsafe request leads to FAULT, Red/Red until reset, LED2 on |
| Board-test builds | The Step 4 test gives the expected values (2 4 1 3, 150 350 550 850, ...); the Step 5 demo shows the expected counters |

Invariants checked after every tick and every pin write: no unsafe pair on the pins, Green is always followed by Amber and Amber by Red, every Amber lasts exactly amber_s (scheduled time), pins equal the logical colours, no fault, Red = Green + Amber. Result: 4 231 checks in the scenario tests plus the invariants over all ticks, 0 failures. Bugs were then inserted one at a time (19 kinds, e.g. wrong road write order, missing pair check, Amber restarted or shortened on a switch, no button clear on a switch, no debounce, timer rounding down, no CRC check, no LCD init wait, RS changed without a settle byte, no BUSY pre-check, lost minus sign): all were detected except three that do not change the behaviour (an equally safe write order, and two checks that are defensive only).

All files build with `arm-none-eabi-gcc` 13.2 and the project's HAL (`-mcpu=cortex-m3 -std=gnu11 -Wall`, also with `-Wextra -Wshadow -Wstrict-prototypes -Wmissing-prototypes`) without warnings, in all three build modes. Normal build: about 26 KB of flash at -O0 (128 KB available) and 2.5 KB of RAM.

Board tests: `docs/test_plan.md`.

## 12. Values to check on the board

| Value | Assumed | How to check | Where to change |
|---|---|---|---|
| LED2 on level | 1 = on | Scheduler test: LED2 must blink | `BOARD_LED2_ON_LEVEL` in `board_config.h` |
| PCF8574 -> LCD bit map | P0 RS, P1 RW, P2 EN, P3 backlight, P4..P7 D4..D7 | Module test: text appears on both rows after start-up | `BOARD_PCF8574_*` in `board_config.h` |
| LCD 2-line mode | 16x2 | Both rows show text | `BOARD_LCD_ROWS` |

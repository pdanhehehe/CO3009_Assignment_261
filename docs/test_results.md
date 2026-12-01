# Hardware Test Results — Step 3

- Test date: 04/11/2026
- Branch / commit with the test code: `dev` / `3b36f67`
- Test code: `Core/Src/main.c`, USER CODE blocks `PV`, `2`, `3`
- Board: LOTUS-F103 + Grove expansion shield; shield switch `3V3_VCC_5V` set to **3V3**
- Connections: traffic light 1 in slot D3–D4, traffic light 2 in slot D5–D6, button module 1 in slot D7–D8, button module 2 in slot D9–D10, DHT20 in the rightmost I2C slot, LCD in another I2C slot (connected later the same day)

## 1. Program Flashing

Chip information read from the Console (ST-LINK GDB server) when debugging:

- Device ID: 0x410
- Device name: STM32F101/F102/F103 Medium-density
- Flash size: 128 KBytes
- Voltage: 3.22 V

Checks:

- [x] LED1 (PA5) blinks; the D13 LED on the shield blinks in sync with LED1
- [x] Re-flashed 3 times in a row (Run) without errors
- [x] After unplugging and re-plugging USB, the program still runs: LED1 and D13 blink, both light modules cycle as before

LED2 (PC9) stays off the whole time. This is expected, because the test code keeps PC9 low. LED2 will be checked in Step 4 (the PC9 blinking task from the guide).

## 2. Traffic Light Modules (H4, H5)

Signal A is the lower-numbered pin of the slot (D3, D5); signal B is the other pin (D4, D6).

| combo | A | B | Light 1 (D3–D4) | Light 2 (D5–D6) |
|---|---|---|---|---|
| 0 | 0 | 0 | Off | Off |
| 1 | 0 | 1 | Amber | Amber |
| 2 | 1 | 0 | Green | Green |
| 3 | 1 | 1 | Red | Red |

## 3. Buttons (H6, H7)

Values are written as `released / pressed`. The "Key" column gives the key position label printed on the module PCB (CRW1, CRW2).

| Button | Pin | Key | No pull | Pull-up | Pull-down | Pull resistor on the module? (H7) | Level when pressed (H6) |
|---|---|---|---|---|---|---|---|
| BTN_1 (D7) | PA8 | CRW1, module in slot D7–D8 | 1 / 0 | not run | 1 / 0 | Yes, pull-up | 0 |
| BTN_2 (D8) | PA9 | CRW2, module in slot D7–D8 | 1 / 0 | not run | 1 / 0 | Yes, pull-up | 0 |
| BTN_3 (D9) | PC7 | CRW1, module in slot D9–D10 | 1 / 0 | not run | 1 / 0 | Yes, pull-up | 0 |
| BTN_4 (D10) | PB6 | CRW2, module in slot D9–D10 | 1 / 0 | not run | 1 / 0 | Yes, pull-up | 0 |
| BTN_USER | PC13 | USER (on the board) | 1 / 0 | not run | 1 / 0 | Yes, pull-up (on the board) | 0 |

Method: in the No pull run, all 5 buttons read 1 when released and 0 when pressed, so only one extra run was needed, with Pull-down (opposite to the released level). Before reading the results, `main.c` (function `MX_GPIO_Init`) was checked: all 5 button pins were set to `GPIO_PULLDOWN`.

H7 conclusion: with the internal pull-down enabled, the released level is still 1. Therefore the external pull-up (on the button modules, and on the board for the USER button) is stronger than the internal pull-down (about 40 kΩ) and sets the level that is read.

Pull mode set in the `.ioc` for the 5 button pins: No pull (the button modules and the board already have pull-up resistors; this stays valid if the shield switch is later moved to 5V).

## 4. I2C (H8)

Scan run again after the LCD was connected (same test code):

- `i2c_count` = 2
- `i2c_found[0]` = 0x21 (Live Expressions shows `33 '!'`, i.e. 33 decimal = 0x21)
- `i2c_found[1]` = 0x38 (Live Expressions shows `56 '8'`, i.e. 56 decimal = 0x38)
- DHT20: 0x38
- LCD: 0x21

## 5. LCD (H9)

- Size: 16 columns × 2 rows
- I2C chip on the back: PCF8574T. Its address range is 0x20–0x27 (0x20 + A2 A1 A0), so 0x21 means A2 = 0, A1 = 0, A0 = 1.
- At 3V3 the backlight is on. After adjusting the contrast potentiometer, a row of blocks appears on the top row only. This is the normal state of an HD44780 LCD before initialization: it starts in 1-line mode, and the second row only works after the initialization sequence sets 2-line mode.
- Conclusion: the display contrast is sufficient at 3.3 V, so the shield switch does not need to be moved to 5V for the LCD.

## 6. Notes

- The actual board is a LOTUS-F103, not the XNUCLEO-F103RB named in the guide. The chip is confirmed to be a 128 KB STM32F103 (section 1). The D13 LED blinks together with PA5, which matches the pin mapping in Figure 2 of the guide.

## 7. Step 3 Checklist from the Guide

| Checklist item | Result |
|---|---|
| LED PA5 blinks; the program can be re-flashed many times without errors | Done (section 1) |
| Light signal combination table determined for both modules | Done (section 2) |
| Logic level when pressed known for all 4 buttons and the USER button | Done: level 0 (section 3) |
| I2C scan finds 2 devices; DHT20 and LCD addresses recorded | Done: DHT20 = 0x38, LCD = 0x21 (section 4) |
## 8. Step 6 — Application (`APP_BUILD_NORMAL`)

- Default durations: Red 8 s, Green 5 s, Amber 3 s (`global_red_s = 8`, `global_green_s = 5`, `global_amber_s = 3`).
- Build mode set to `APP_BUILD_NORMAL` in `Core/Inc/app_config.h`.
- Buttons: BTN_1 = MODE, BTN_2 = NEXT, BTN_3 = UP, BTN_4 = DOWN, USER = SET.

| # | Action | Expected | Observed | Status |
|---|---|---|---|---|
| 3.1 | Reset | Both roads Red for 2 s; LCD `TRAFFIC LIGHT` / `Starting...` | Both roads Red for 2 s; LCD shows `TRAFFIC LIGHT` on row 0 and `Starting...` on row 1 | Pass |
| 3.2 | Wait in AUTO | (Red, Green) 5 s -> (Red, Amber) 3 s -> (Green, Red) 5 s -> (Amber, Red) 3 s -> repeat; LCD row 0 `AUTO   1R 2G  05` counting down; row 1 temperature and humidity | Cycle and phase timings match 5 s / 3 s; LCD row 0 counts down with ceiling rounding; row 1 displays `T: xx.xC H xx.x%` | Pass |
| 3.3 | Press USER in AUTO | Row 1 switches to `R08  G05  A03`; press again returns to temperature and humidity | Row 1 toggles between `R08  G05  A03` and environment readings as expected | Pass |
| 3.4 | Press MODE during a Green | Switches to MANUAL (`global_mode = 2`); lights stay unchanged; LCD `MANUAL 1R 2G`; Green holds | Switches to MANUAL without changing active lights; LCD shows `MANUAL 1R 2G` and holds Green | Pass |
| 3.5 | Press NEXT in MANUAL | Active Green road turns Amber for 3 s (countdown shown), then opposite road turns Green and holds | Active Green transitions to Amber for 3 s, then the other road becomes Green and holds | Pass |
| 3.6 | Press NEXT several times during Amber | Extra presses during Amber are ignored and not queued; after Amber ends, new Green holds | Extra NEXT presses during Amber are ignored; only one transition occurs after Amber finishes | Pass |
| 3.7 | Press MODE to enter TUNING | Active Green turns Amber for 3 s, then both roads Red; LCD `TUNE  Edit RED` / `>R08  G05  A03` | Green clears through 3 s Amber to both Red; LCD shows `TUNE  Edit RED` and `>R08  G05  A03` | Pass |
| 3.8 | NEXT, UP, UP, SET | Green becomes 07; LCD shows `ERR R=G+A=10 s` for 1.5 s; durations stay unchanged; returns to edit screen with `G07` | Shows `ERR R=G+A=10 s` for 1.5 s, leaves global durations unchanged, and returns to edit with `G07` | Pass |
| 3.9 | NEXT, NEXT (to Red), hold UP ~1 s, SET | Red reaches 10 (1 step on press, then repeat at 1 s / every 200 ms); LCD shows `SAVED` | Red updates to 10 with single press + hold repeat; LCD shows `SAVED` for 1.5 s | Pass |
| 3.10 | NEXT (Green), NEXT (Amber), DOWN, DOWN, SET | Amber becomes 01; LCD shows `ERR A 2..10 s` for 1.5 s; invalid value not applied | Shows `ERR A 2..10 s` for 1.5 s and does not apply `A01` | Pass |
| 3.11 | Press MODE to leave TUNING | AUTO starts at `(Red, Green)` with Green 7 s, Amber 3 s; unsaved `A01` discarded; row 1 after USER shows `R10  G07  A03` | Enters AUTO with Green 7 s and Amber 3 s; unsaved `A01` is discarded; saved `R10  G07  A03` shown after USER | Pass |
| 3.12 | In AUTO, press MODE during Amber | Switches to MANUAL; running Amber still finishes after its remaining time of 3 s, then next Green holds | Switches to MANUAL while preserving the running Amber timer; next Green holds after Amber | Pass |
| 3.13 | In MANUAL during Green, press MODE twice quickly | Switches TUNING then AUTO; Green clears through Amber; AUTO continues that Amber, then continues cycle | Transitions cleanly through TUNING to AUTO; Amber duration is preserved across switches | Pass |
| 3.14 | Hold UP, then press MODE into TUNING while holding UP | Held UP is locked out (`button_clear_all()`) until released and pressed again | Holding UP across mode switch does not change value until released and pressed again | Pass |
| 3.15 | Press MODE repeatedly and quickly | One mode transition per press; never both Green, and never Green + Amber on different roads | Every press advances one mode cleanly; safety invariants hold with no unsafe light pairs | Pass |
| 3.16 | Unplug DHT20, then plug back in | After ~6 s LCD shows `--.-` and LED2 turns on; after reconnecting, readings recover and LED2 turns off | LCD shows `--.-` with LED2 on after consecutive read failures, then recovers with LED2 off | Pass |
| 3.17 | Live Expressions check | `global_mode` (1 AUTO / 2 MANUAL / 3 TUNING), `global_red_s`, `global_green_s`, `global_amber_s`, `'scheduler.c'::sch_late_ticks` = 0 | All global mode/duration variables match expected values; `'scheduler.c'::sch_late_ticks` remains 0 | Pass |

## 9. Step 7 — Stability (30-Minute Run)

- Duration: 30 minutes in `APP_BUILD_NORMAL` (`AUTO` mode) under debugger/ST-LINK.

| # | Check | Expected | Observed | Status |
|---|---|---|---|---|
| 4.1 | Cycle timing at start vs. at 30 minutes | Consistent phase timing (Green 5 s, Amber 3 s per road) | Phase timing at 30 minutes matches the initial cycle with no noticeable drift | Pass |
| 4.2 | `'scheduler.c'::sch_late_ticks` at end | 0 | 0 | Pass |
| 4.3 | LED1 and LED2 state | LED1 toggles every 0.5 s; LED2 stays off | LED1 continues toggling every 0.5 s; LED2 stays off | Pass |
| 4.4 | LCD updates | Countdown and environment readings continue updating normally | Both LCD rows continue updating without freeze or corruption | Pass |
```[cite: 1, 2, 3, 4]

---
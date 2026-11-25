# CO3009 - Two-Road Traffic Light on XNUCLEO-F103RB

## Description

Firmware for a two-road intersection, written for the CO3009 (Microprocessors - Microcontrollers) course project. Everything runs as tasks of an O(1) cooperative scheduler with a 10 ms tick (TIM2); there is no `HAL_Delay` in the application.

- **Automatic mode:** Red - Green - Amber cycle of the two roads with the configured durations.
- **Manual mode:** the user moves to the next phase with a button; every Green -> Red change passes through a full Amber.
- **Timing adjustment mode:** Red, Green and Amber durations are edited with the buttons and shown on the LCD; invalid values are rejected (Red must equal Green + Amber).
- **Environment display:** temperature and humidity from the DHT20, read every 2 s.
- **Safety:** the two roads are never Green together, nor Green and Amber; an unsafe request turns both roads Red.

Design decisions, state machine diagrams and the analysis of every mode switch: [`docs/design.md`](docs/design.md).

## Hardware

| Device | Connection | STM32 pins |
|---|---|---|
| Board | LOTUS-F103 (STM32F103RB, used like XNUCLEO/NUCLEO-F103RB) with the Grove shield, shield switch at 3V3 | - |
| Traffic light 1 | Slot D3-D4 | PB3 (A), PB5 (B) |
| Traffic light 2 | Slot D5-D6 | PB4 (A), PB10 (B) |
| Button module 1 | Slot D7-D8 | PA8 (BTN_1), PA9 (BTN_2) |
| Button module 2 | Slot D9-D10 | PC7 (BTN_3), PB6 (BTN_4) |
| DHT20 (0x38) and LCD 16x2 with PCF8574T (0x21) | I2C slots | PB8 (SCL), PB9 (SDA), I2C1 at 100 kHz |
| LEDs / USER button | On the board | PA5 (LED1), PC9 (LED2) / PC13 |

Measured values (light signal table, button levels, I2C addresses): [`docs/test_results.md`](docs/test_results.md). All board-dependent values are in `Core/Inc/board_config.h`.

## Folder structure

```
Core/Inc, Core/Src
  main.c                 CubeMX init, TIM2 start, scheduler tick and main loop
  app.*                  start-up and the scheduler task table
  app_config.h           build mode, task periods, durations, button roles
  board_config.h         board-dependent values
  scheduler.*, sch_port.h   O(1) scheduler
  software_timer.*       software timers (10 ms task)
  button.*               buttons: debounce, press, long press
  traffic_light.*        light modules and the safety check
  led.*                  on-board LEDs
  i2c_bus.*              shared I2C1 access and recovery
  lcd.*                  16x2 LCD through PCF8574
  dht20.*                temperature and humidity sensor
  display.*              LCD screen layout
  global.*               shared variables (mode, durations)
  fsm_mode.*             mode switching
  fsm_automatic.*        automatic mode
  fsm_manual.*           manual mode
  fsm_tuning.*           timing adjustment mode
  board_test.*           board tests for Steps 4 and 5
docs/
  design.md              design decisions, state machines, tasks, verification
  test_plan.md           board test procedures and expected results
  test_results.md        board test results
Assignment_261.ioc       CubeMX configuration
```

Only `main.c` and the hardware modules (`button`, `traffic_light`, `led`, `i2c_bus`, `lcd`, `dht20`) call HAL functions.

## Build & flash

1. Open STM32CubeIDE and import the folder: File -> Open Projects from File System -> select this folder. The project was generated with CubeMX 6.3.0 and STM32Cube FW_F1 V1.8.7.
2. Project -> Build Project. The code builds without errors or warnings with the default CubeIDE settings (`-Wall`, gnu11, newlib-nano).
3. Connect the board through its STLink micro-USB port and press Run (or Debug).

The `.ioc` file is already configured (Debug = Serial Wire, TIM2 PSC 6399 / ARR 99 for 10 ms at 64 MHz, I2C1 on PB8/PB9, the pin labels above). If code is generated again from the `.ioc`, the user code in `main.c` is kept because it is inside the `USER CODE` blocks.

To run a board test instead of the application, change `APP_BUILD_MODE` in `Core/Inc/app_config.h` (see [`docs/test_plan.md`](docs/test_plan.md)).

## Usage

After reset both roads are Red for 2 s, then the automatic mode starts.

| Button | Automatic | Manual | Timing adjustment |
|---|---|---|---|
| BTN_1 (D7) MODE | -> Manual | -> Timing adjustment | -> Automatic (unsaved changes discarded) |
| BTN_2 (D8) NEXT | - | Next phase (Green -> Amber -> next Green) | Select Red / Green / Amber |
| BTN_3 (D9) UP | - | - | +1 s (hold: repeat) |
| BTN_4 (D10) DOWN | - | - | -1 s (hold: repeat) |
| USER (PC13) SET | LCD row 1: environment / durations | LCD row 1: environment / durations | Save |

LCD examples:

```
AUTO   1R 2G  05      road 1 Red, road 2 Green, 5 s left
T: 28.5C H 65.2%      temperature and humidity

TUNE  Edit GREEN      timing adjustment, editing Green
 R08 >G05  A03        Red 8 s, Green 5 s, Amber 3 s
```

Valid durations: Amber 2-10 s, Green 3-90 s, Red 5-99 s, and Red = Green + Amber. Defaults: Red 8 s, Green 5 s, Amber 3 s. During timing adjustment both roads are held Red.

LED1 blinks every 0.5 s while the scheduler runs. LED2 is on when something is wrong (safety fault, sensor error).

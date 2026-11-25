/*
 * board_config.h
 *
 * Purpose: every value that depends on the real board and modules, in one
 *          place. If a measurement changes, only this file is edited.
 *          Pins are NOT listed here: the code uses the CubeMX User Label
 *          macros from main.h (TL1_A_Pin, BTN_1_GPIO_Port, ...).
 *
 * Source of the values: Step 3 hardware test (docs/test_results.md),
 * board LOTUS-F103 with the Grove shield, shield switch at 3V3.
 * Values marked "NOT MEASURED" are common defaults: check them on the board.
 *
 * Used by: traffic_light.c, button.c, led.c, lcd.c, dht20.c, display.c.
 */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

/* ---------------- Traffic light modules ----------------------------------
 * Each colour is a 2-bit code: bit 1 = signal A, bit 0 = signal B.
 * Measured (H4, H5): AB = 00 Off, 01 Amber, 10 Green, 11 Red, both modules.
 * traffic_light.c relies on Red = 11 and Off = 00 for its glitch-free
 * write order; it checks this at compile time.                             */
#define BOARD_TL1_CODE_OFF    0x0u
#define BOARD_TL1_CODE_AMBER  0x1u
#define BOARD_TL1_CODE_GREEN  0x2u
#define BOARD_TL1_CODE_RED    0x3u

#define BOARD_TL2_CODE_OFF    0x0u
#define BOARD_TL2_CODE_AMBER  0x1u
#define BOARD_TL2_CODE_GREEN  0x2u
#define BOARD_TL2_CODE_RED    0x3u

/* ---------------- Buttons --------------------------------------------------
 * Logic level read while the button is pressed (H6: all five read 0).
 * The pull-up resistors are on the button modules and on the board (H7),
 * so the five pins are configured as "No pull" in the .ioc file.           */
#define BOARD_BTN1_PRESSED_LEVEL      0u   /* D7  - PA8  */
#define BOARD_BTN2_PRESSED_LEVEL      0u   /* D8  - PA9  */
#define BOARD_BTN3_PRESSED_LEVEL      0u   /* D9  - PC7  */
#define BOARD_BTN4_PRESSED_LEVEL      0u   /* D10 - PB6  */
#define BOARD_BTN_USER_PRESSED_LEVEL  0u   /* USER - PC13 */

/* ---------------- On-board LEDs --------------------------------------------
 * Output level that turns the LED on.
 * LED1 (PA5) blinked together with D13 in Step 3: assumed active high.
 * LED2 (PC9): NOT MEASURED - check on the board (it is off when PC9 = 0).  */
#define BOARD_LED1_ON_LEVEL  1u
#define BOARD_LED2_ON_LEVEL  1u    /* NOT MEASURED - check on the board */

/* ---------------- I2C devices (7-bit addresses, H8) ------------------------ */
#define BOARD_DHT20_ADDR  0x38u
#define BOARD_LCD_ADDR    0x21u    /* PCF8574T with A2 A1 A0 = 0 0 1 */

/* ---------------- LCD 1602 (H9) -------------------------------------------- */
#define BOARD_LCD_COLS  16u
#define BOARD_LCD_ROWS  2u

/* PCF8574 bit -> LCD pin mapping.
 * NOT MEASURED - common default (P0 = RS, P1 = RW, P2 = EN, P3 = backlight,
 * P4..P7 = D4..D7). If the LCD stays blank after start-up although the
 * backlight is on, this mapping is the first thing to check.               */
#define BOARD_PCF8574_RS  0x01u
#define BOARD_PCF8574_RW  0x02u
#define BOARD_PCF8574_EN  0x04u
#define BOARD_PCF8574_BL  0x08u
#define BOARD_PCF8574_D4  0x10u
#define BOARD_PCF8574_D5  0x20u
#define BOARD_PCF8574_D6  0x40u
#define BOARD_PCF8574_D7  0x80u

#endif /* BOARD_CONFIG_H */

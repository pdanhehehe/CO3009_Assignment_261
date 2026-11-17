/*
 * lcd.h
 *
 * Purpose: 16x2 character LCD (HD44780) behind a PCF8574 I2C expander,
 *          4-bit mode, I2C address in board_config.h.
 *
 * Design: the application writes into a RAM buffer only. The task
 *         lcd_update() sends to the LCD only the parts of the buffer that
 *         changed, one 8-character segment per run (about 3.5 ms of I2C),
 *         so every run stays well below one tick. The slow "clear display"
 *         command is used only during initialisation; lcd_clear() just
 *         fills the buffer with spaces.
 *
 * API (buffer side, fast, no I2C):
 *   lcd_clear()                     buffer = spaces, cursor = (0, 0)
 *   lcd_set_cursor(row, col)
 *   lcd_print_char(c)               text past the end of a row is dropped
 *   lcd_print_string(text)
 *   lcd_print_number(value)         signed decimal
 *   lcd_write_line(row, text)       whole row, padded with spaces
 * API (hardware side):
 *   lcd_init()                      start the initialisation sequence
 *   lcd_update()                    TASK, every 20 ms (first run >= 40 ms
 *                                   after power-up)
 *   lcd_is_ready()                  1 after the initialisation succeeded
 *
 * Initialisation (HD44780 datasheet, 4-bit): 0x3, wait >= 4.1 ms, 0x3,
 * wait >= 100 us, 0x3, 0x2, function set, display off, clear (wait
 * >= 1.53 ms), entry mode, display on. Each step is one run of the task,
 * so the waits are done by the scheduler, never by a delay loop.
 * If the LCD does not answer, the sequence restarts about 1 s later.
 *
 * Only lcd.c talks to the LCD; it uses i2c_bus.c and HAL_GetTick.
 */
#ifndef LCD_H
#define LCD_H

#include <stdint.h>

void    lcd_init(void);
void    lcd_update(void);
uint8_t lcd_is_ready(void);

void    lcd_clear(void);
void    lcd_set_cursor(uint8_t row, uint8_t col);
void    lcd_print_char(char c);
void    lcd_print_string(const char *text);
void    lcd_print_number(int32_t value);
void    lcd_write_line(uint8_t row, const char *text);

#endif /* LCD_H */

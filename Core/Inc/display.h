/*
 * display.h
 *
 * Purpose: screen layout of the 16x2 LCD. It turns the system state into
 *          text and writes it into the LCD buffer (lcd.c sends it later).
 *          Software layer: no HAL calls, only lcd_* functions.
 *
 * Screens (16 columns, positions counted from 0):
 *   lights line (row 0)   "AUTO   1R 2G  05"   mode, road 1, road 2,
 *                                              seconds left in the phase
 *                                              (rounded up)
 *   environment (row 1)   "T: 28.5C H 65.2%"   "--.-" when not valid
 *   durations   (row 1)   ">R08  G05  A03  "   '>' marks the edited value
 *   range error           "ERR A 2..10 s"
 *   sum error             "ERR R=G+A=13 s"
 *
 * API:
 *   display_init()                    environment view
 *   display_toggle_view()             row 1 of auto/manual: environment <->
 *                                     durations (USER button)
 *   display_show_text(row, text)      any fixed text, padded
 *   display_show_lights(label, show_time, remaining_ms)
 *                                     row 0; show_time = 0 hides the time
 *   display_show_info()               row 1 in the current view
 *   display_show_environment(row)
 *   display_show_durations(row, r, g, a, selected)
 *   display_show_range_error(row, field, min, max)
 *   display_show_sum_error(row, expected_red)
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

#define DISPLAY_NO_SELECTION  0xFFu

typedef enum {
    DISPLAY_VIEW_ENVIRONMENT = 0,
    DISPLAY_VIEW_DURATIONS
} display_view_t;

void display_init(void);
void display_toggle_view(void);
void display_show_text(uint8_t row, const char *text);
void display_show_lights(const char *label, uint8_t show_time, uint32_t remaining_ms);
void display_show_info(void);
void display_show_environment(uint8_t row);
void display_show_durations(uint8_t row, uint8_t red_s, uint8_t green_s,
                            uint8_t amber_s, uint8_t selected);
void display_show_range_error(uint8_t row, char field, uint8_t min_s, uint8_t max_s);
void display_show_sum_error(uint8_t row, uint16_t expected_red_s);

#endif /* DISPLAY_H */

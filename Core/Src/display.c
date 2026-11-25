/*
 * display.c
 *
 * Purpose: LCD screen layout (see display.h).
 * Called from the FSM tasks; every call only fills a 16-character line and
 * copies it into the LCD buffer (a few microseconds). No HAL calls.
 *
 * Numbers are formatted by hand (no printf): the x10 values keep their
 * sign, so -5 is printed as "-0.5" and not as "0.5".
 */
#include "display.h"
#include "lcd.h"
#include "dht20.h"
#include "traffic_light.h"
#include "global.h"
#include "board_config.h"

#define DISPLAY_COLS        BOARD_LCD_COLS
#define DISPLAY_LABEL_WIDTH 6u
#define DISPLAY_FIELD_WIDTH 5u      /* one duration field: ">R08 "        */
#define DISPLAY_X10_WIDTH   5u      /* "-40.5", " 28.5", "100.0"          */

_Static_assert(BOARD_LCD_COLS >= 16u, "display.c layout needs 16 columns");
_Static_assert(BOARD_LCD_ROWS >= 2u,  "display.c layout needs 2 rows");

static display_view_t display_view;

/* ---------------- line helpers ---------------------------------------------- */

static void display_blank(char *line)
{
    uint8_t i;

    for (i = 0u; i < DISPLAY_COLS; i++)
    {
        line[i] = ' ';
    }
    line[DISPLAY_COLS] = '\0';
}

/* Copy text at pos, at most max_len characters, never past the line end.
 * Returns the position after the text. */
static uint8_t display_put_text(char *line, uint8_t pos, const char *text, uint8_t max_len)
{
    uint8_t n = 0u;

    while ((text != 0) && (text[n] != '\0') && (n < max_len) && (pos < DISPLAY_COLS))
    {
        line[pos] = text[n];
        pos++;
        n++;
    }
    return pos;
}

/* value right-aligned in "width" characters, padded with "pad".
 * A value too large for the width is shown as all nines. */
static void display_put_uint(char *line, uint8_t pos, uint32_t value, uint8_t width, char pad)
{
    uint32_t max_value = 0u;
    uint8_t  i;

    for (i = 0u; i < width; i++)
    {
        if (max_value > ((UINT32_MAX - 9u) / 10u))
        {
            max_value = UINT32_MAX;              /* 10 digits: no limit */
            break;
        }
        max_value = (max_value * 10u) + 9u;      /* 9, 99, 999, ... */
    }
    if (value > max_value)
    {
        value = max_value;
    }

    for (i = 0u; i < width; i++)
    {
        uint8_t at = (uint8_t)(pos + width - 1u - i);

        if (at < DISPLAY_COLS)
        {
            if ((i == 0u) || (value != 0u))
            {
                line[at] = (char)('0' + (char)(value % 10u));
            }
            else
            {
                line[at] = pad;
            }
        }
        value /= 10u;
    }
}

/* Unsigned number with as many digits as needed. Returns the next position. */
static uint8_t display_put_number(char *line, uint8_t pos, uint32_t value)
{
    uint8_t  digits = 1u;
    uint32_t rest   = value;

    while (rest >= 10u)
    {
        rest /= 10u;
        digits++;
    }
    display_put_uint(line, pos, value, digits, '0');
    return (uint8_t)(pos + digits);
}

/* x10 fixed-point value with one decimal, right-aligned, e.g. "-0.5". */
static void display_put_x10(char *line, uint8_t pos, int32_t value_x10, uint8_t width)
{
    char     text[12];
    uint8_t  len = 0u;
    uint8_t  i;
    uint8_t  negative = (value_x10 < 0) ? 1u : 0u;
    uint32_t magnitude = (negative != 0u) ? (uint32_t)(-(value_x10 + 1)) + 1u
                                          : (uint32_t)value_x10;
    uint32_t whole = magnitude / 10u;

    /* built right to left */
    text[len++] = (char)('0' + (char)(magnitude % 10u));
    text[len++] = '.';
    do
    {
        text[len++] = (char)('0' + (char)(whole % 10u));
        whole /= 10u;
    } while ((whole != 0u) && (len < (sizeof(text) - 1u)));
    if (negative != 0u)
    {
        text[len++] = '-';
    }

    if (len > width)
    {
        for (i = 0u; i < width; i++)          /* does not fit: mark it */
        {
            if ((uint8_t)(pos + i) < DISPLAY_COLS)
            {
                line[pos + i] = '#';
            }
        }
        return;
    }
    for (i = 0u; i < len; i++)
    {
        uint8_t at = (uint8_t)(pos + width - 1u - i);

        if (at < DISPLAY_COLS)
        {
            line[at] = text[i];
        }
    }
}

static char display_color_char(traffic_color_t color)
{
    switch (color)
    {
    case TRAFFIC_RED:   return 'R';
    case TRAFFIC_AMBER: return 'A';
    case TRAFFIC_GREEN: return 'G';
    case TRAFFIC_OFF:   return '-';
    default:            return '?';
    }
}

/* ---------------- public ---------------------------------------------------- */

void display_init(void)
{
    display_view = DISPLAY_VIEW_ENVIRONMENT;
}

void display_toggle_view(void)
{
    display_view = (display_view == DISPLAY_VIEW_ENVIRONMENT) ? DISPLAY_VIEW_DURATIONS
                                                              : DISPLAY_VIEW_ENVIRONMENT;
}

void display_show_text(uint8_t row, const char *text)
{
    lcd_write_line(row, text);
}

/* "AUTO   1R 2G  05" */
void display_show_lights(const char *label, uint8_t show_time, uint32_t remaining_ms)
{
    char     line[DISPLAY_COLS + 1u];
    uint32_t seconds = remaining_ms / 1000u;

    if ((remaining_ms % 1000u) != 0u)
    {
        seconds++;                               /* 4.2 s left shows "05" */
    }
    display_blank(line);
    (void)display_put_text(line, 0u, label, DISPLAY_LABEL_WIDTH);
    line[7]  = '1';
    line[8]  = display_color_char(traffic_get_color(TRAFFIC_ROAD_1));
    line[10] = '2';
    line[11] = display_color_char(traffic_get_color(TRAFFIC_ROAD_2));
    if (show_time != 0u)
    {
        display_put_uint(line, 14u, seconds, 2u, '0');
    }
    lcd_write_line(0u, line);
}

/* "T: 28.5C H 65.2%" */
void display_show_environment(uint8_t row)
{
    char     line[DISPLAY_COLS + 1u];
    int16_t  temperature_x10 = 0;
    uint16_t humidity_x10    = 0u;

    display_blank(line);
    line[0] = 'T';
    line[1] = ':';
    if (dht20_get_temperature_x10(&temperature_x10) != 0u)
    {
        display_put_x10(line, 2u, (int32_t)temperature_x10, DISPLAY_X10_WIDTH);
    }
    else
    {
        (void)display_put_text(line, 2u, " --.-", DISPLAY_X10_WIDTH);
    }
    line[7] = 'C';
    line[9] = 'H';
    if (dht20_get_humidity_x10(&humidity_x10) != 0u)
    {
        display_put_x10(line, 10u, (int32_t)humidity_x10, DISPLAY_X10_WIDTH);
    }
    else
    {
        (void)display_put_text(line, 10u, " --.-", DISPLAY_X10_WIDTH);
    }
    line[15] = '%';
    lcd_write_line(row, line);
}

/* ">R08  G05  A03  " */
void display_show_durations(uint8_t row, uint8_t red_s, uint8_t green_s,
                            uint8_t amber_s, uint8_t selected)
{
    static const char letters[3] = { 'R', 'G', 'A' };
    char    line[DISPLAY_COLS + 1u];
    uint8_t values[3];
    uint8_t i;
    uint8_t pos;

    values[0] = red_s;
    values[1] = green_s;
    values[2] = amber_s;

    display_blank(line);
    for (i = 0u; i < 3u; i++)
    {
        pos = (uint8_t)(i * DISPLAY_FIELD_WIDTH);
        line[pos]      = (selected == i) ? '>' : ' ';
        line[pos + 1u] = letters[i];
        display_put_uint(line, (uint8_t)(pos + 2u), values[i], 2u, '0');
    }
    lcd_write_line(row, line);
}

void display_show_info(void)
{
    if (display_view == DISPLAY_VIEW_DURATIONS)
    {
        display_show_durations(1u, global_red_s, global_green_s, global_amber_s,
                               DISPLAY_NO_SELECTION);
    }
    else
    {
        display_show_environment(1u);
    }
}

/* "ERR A 2..10 s" */
void display_show_range_error(uint8_t row, char field, uint8_t min_s, uint8_t max_s)
{
    char    line[DISPLAY_COLS + 1u];
    uint8_t pos;

    display_blank(line);
    pos = display_put_text(line, 0u, "ERR ", 4u);
    line[pos] = field;
    pos = (uint8_t)(pos + 2u);
    pos = display_put_number(line, pos, min_s);
    pos = display_put_text(line, pos, "..", 2u);
    pos = display_put_number(line, pos, max_s);
    (void)display_put_text(line, pos, " s", 2u);
    lcd_write_line(row, line);
}

/* "ERR R=G+A=13 s" */
void display_show_sum_error(uint8_t row, uint16_t expected_red_s)
{
    char    line[DISPLAY_COLS + 1u];
    uint8_t pos;

    display_blank(line);
    pos = display_put_text(line, 0u, "ERR R=G+A=", 10u);
    pos = display_put_number(line, pos, expected_red_s);
    (void)display_put_text(line, pos, " s", 2u);
    lcd_write_line(row, line);
}

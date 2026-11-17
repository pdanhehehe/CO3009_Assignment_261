/*
 * lcd.c
 *
 * Purpose: HD44780 LCD through a PCF8574 expander (see lcd.h).
 * Task:    lcd_update(), period 2 ticks (20 ms), first run after 50 ms.
 * HAL:     HAL_GetTick only; the I2C transfers go through i2c_bus.c.
 *
 * PCF8574 byte = RS, RW (always 0 = write), EN, backlight and D4..D7
 * (bit mapping in board_config.h). One 4-bit transfer to the LCD:
 *   [data, EN = 0] (only when RS changes), [data, EN = 1], [data, EN = 0]
 * The LCD latches the data on the falling edge of EN. At 100 kHz one I2C
 * byte takes about 90 us, which is far longer than every HD44780 timing
 * (EN pulse >= 230 ns, command time 37 us), so no extra wait is needed
 * between bytes.
 */
#include "lcd.h"
#include "main.h"               /* HAL_GetTick */
#include "board_config.h"
#include "i2c_bus.h"

#define LCD_SEGMENT_CHARS    8u
#define LCD_SEGMENTS_PER_ROW (BOARD_LCD_COLS / LCD_SEGMENT_CHARS)
#define LCD_SEGMENT_COUNT    (LCD_SEGMENTS_PER_ROW * BOARD_LCD_ROWS)

#define LCD_TX_MAX           48u   /* bytes in one I2C transfer             */
#define LCD_I2C_TIMEOUT_MS    5u   /* one segment takes about 3.5 ms        */
#define LCD_INIT_GAP_MS       6u   /* real time between two init steps:
                                      >= 4.1 ms after the first 0x3 and
                                      >= 1.53 ms after "clear"; 6 because
                                      HAL_GetTick has a 1 ms resolution    */
#define LCD_INIT_STEPS        7u
#define LCD_MAX_ERRORS        3u   /* failed segment writes in a row        */
#define LCD_RETRY_RUNS       50u   /* restart the init about 1 s later      */

/* HD44780 commands */
#define LCD_CMD_CLEAR         0x01u
#define LCD_CMD_ENTRY_MODE    0x06u   /* cursor moves right, no shift       */
#define LCD_CMD_DISPLAY_OFF   0x08u
#define LCD_CMD_DISPLAY_ON    0x0Cu   /* display on, cursor off, no blink   */
#define LCD_CMD_FUNCTION_SET  0x28u   /* 4-bit bus, 2 lines, 5x8 dots       */
#define LCD_CMD_SET_DDRAM     0x80u   /* + address                          */

_Static_assert((BOARD_LCD_COLS % LCD_SEGMENT_CHARS) == 0u, "LCD width must be a multiple of 8");
_Static_assert((BOARD_LCD_ROWS >= 1u) && (BOARD_LCD_ROWS <= 2u), "lcd.c supports 1 or 2 rows");
/* worst case transfer: DDRAM command (5 bytes) + RS change (1) + 4 per char */
_Static_assert(LCD_TX_MAX >= (6u + (4u * LCD_SEGMENT_CHARS)), "LCD_TX_MAX too small");

static const uint8_t lcd_row_address[2] = { 0x00u, 0x40u };

typedef enum {
    LCD_STATE_INIT = 0,         /* running the initialisation steps */
    LCD_STATE_READY,            /* refreshing changed segments      */
    LCD_STATE_ERROR             /* waiting before a new init        */
} lcd_state_t;

static char        lcd_buffer[BOARD_LCD_ROWS][BOARD_LCD_COLS];   /* wanted text   */
static char        lcd_shadow[BOARD_LCD_ROWS][BOARD_LCD_COLS];   /* text on LCD   */
static uint8_t     lcd_cursor_row;
static uint8_t     lcd_cursor_col;

static lcd_state_t lcd_state;
static uint8_t     lcd_init_step;
static uint32_t    lcd_last_step_ms;
static uint8_t     lcd_error_count;
static uint8_t     lcd_retry_runs;
static uint8_t     lcd_next_segment;

static uint8_t     lcd_tx[LCD_TX_MAX];
static uint8_t     lcd_tx_len;
static uint8_t     lcd_tx_rs;
static uint8_t     lcd_tx_started;

/* ---------------- I2C byte stream ------------------------------------------- */

static uint8_t lcd_expander_byte(uint8_t nibble, uint8_t rs)
{
    uint8_t b = BOARD_PCF8574_BL;            /* backlight on, RW = 0 */

    if (rs != 0u)              { b |= BOARD_PCF8574_RS; }
    if ((nibble & 0x1u) != 0u) { b |= BOARD_PCF8574_D4; }
    if ((nibble & 0x2u) != 0u) { b |= BOARD_PCF8574_D5; }
    if ((nibble & 0x4u) != 0u) { b |= BOARD_PCF8574_D6; }
    if ((nibble & 0x8u) != 0u) { b |= BOARD_PCF8574_D7; }
    return b;
}

static void lcd_tx_begin(void)
{
    lcd_tx_len     = 0u;
    lcd_tx_started = 0u;
    lcd_tx_rs      = 0u;
}

static void lcd_tx_nibble(uint8_t nibble, uint8_t rs)
{
    uint8_t b = lcd_expander_byte(nibble, rs);

    if (((lcd_tx_started == 0u) || (rs != lcd_tx_rs)) && (lcd_tx_len < LCD_TX_MAX))
    {
        lcd_tx[lcd_tx_len++] = b;            /* RS and data settle, EN low */
    }
    if ((uint8_t)(lcd_tx_len + 2u) <= LCD_TX_MAX)
    {
        lcd_tx[lcd_tx_len++] = (uint8_t)(b | BOARD_PCF8574_EN);   /* EN high */
        lcd_tx[lcd_tx_len++] = b;                                 /* EN low: latch */
    }
    lcd_tx_started = 1u;
    lcd_tx_rs = rs;
}

static void lcd_tx_byte(uint8_t value, uint8_t rs)
{
    lcd_tx_nibble((uint8_t)(value >> 4), rs);
    lcd_tx_nibble((uint8_t)(value & 0x0Fu), rs);
}

static uint8_t lcd_tx_send(void)
{
    return i2c_bus_write(BOARD_LCD_ADDR, lcd_tx, lcd_tx_len, LCD_I2C_TIMEOUT_MS);
}

/* ---------------- Hardware side -------------------------------------------- */

static uint8_t lcd_run_init_step(uint8_t step)
{
    lcd_tx_begin();
    switch (step)
    {
    case 0u:
        lcd_tx[lcd_tx_len++] = BOARD_PCF8574_BL;   /* all lines low: EN low, no command */
        lcd_tx_nibble(0x3u, 0u);                   /* 8-bit mode, #1 (then >= 4.1 ms)  */
        break;
    case 1u:
        lcd_tx_nibble(0x3u, 0u);                   /* #2 (then >= 100 us)              */
        break;
    case 2u:
        lcd_tx_nibble(0x3u, 0u);                   /* #3                               */
        break;
    case 3u:
        lcd_tx_nibble(0x2u, 0u);                   /* switch to 4-bit mode             */
        break;
    case 4u:
        lcd_tx_byte(LCD_CMD_FUNCTION_SET, 0u);
        lcd_tx_byte(LCD_CMD_DISPLAY_OFF, 0u);
        break;
    case 5u:
        lcd_tx_byte(LCD_CMD_CLEAR, 0u);            /* then >= 1.53 ms                  */
        break;
    case 6u:
        lcd_tx_byte(LCD_CMD_ENTRY_MODE, 0u);
        lcd_tx_byte(LCD_CMD_DISPLAY_ON, 0u);
        break;
    default:
        break;
    }
    if (lcd_tx_len == 0u)
    {
        return I2C_BUS_FAIL;
    }
    return lcd_tx_send();
}

static void lcd_enter_error(void)
{
    lcd_state      = LCD_STATE_ERROR;
    lcd_retry_runs = LCD_RETRY_RUNS;
}

static void lcd_shadow_fill(char c)
{
    uint8_t r;
    uint8_t col;

    for (r = 0u; r < BOARD_LCD_ROWS; r++)
    {
        for (col = 0u; col < BOARD_LCD_COLS; col++)
        {
            lcd_shadow[r][col] = c;
        }
    }
}

/* Send the next segment whose text differs from the LCD, if any. */
static void lcd_flush_one_segment(void)
{
    uint8_t n;
    uint8_t i;
    uint8_t seg;
    uint8_t row;
    uint8_t col;
    uint8_t differs;

    for (n = 0u; n < LCD_SEGMENT_COUNT; n++)
    {
        seg = (uint8_t)((lcd_next_segment + n) % LCD_SEGMENT_COUNT);
        row = (uint8_t)(seg / LCD_SEGMENTS_PER_ROW);
        col = (uint8_t)((seg % LCD_SEGMENTS_PER_ROW) * LCD_SEGMENT_CHARS);

        differs = 0u;
        for (i = 0u; i < LCD_SEGMENT_CHARS; i++)
        {
            if (lcd_buffer[row][col + i] != lcd_shadow[row][col + i])
            {
                differs = 1u;
            }
        }
        if (differs == 0u)
        {
            continue;
        }

        lcd_tx_begin();
        lcd_tx_byte((uint8_t)(LCD_CMD_SET_DDRAM | (uint8_t)(lcd_row_address[row] + col)), 0u);
        for (i = 0u; i < LCD_SEGMENT_CHARS; i++)
        {
            lcd_tx_byte((uint8_t)lcd_buffer[row][col + i], 1u);
        }

        if (lcd_tx_send() == I2C_BUS_OK)
        {
            for (i = 0u; i < LCD_SEGMENT_CHARS; i++)
            {
                lcd_shadow[row][col + i] = lcd_buffer[row][col + i];
            }
            lcd_error_count  = 0u;
            lcd_next_segment = (uint8_t)((seg + 1u) % LCD_SEGMENT_COUNT);
        }
        else
        {
            lcd_error_count++;
            if (lcd_error_count >= LCD_MAX_ERRORS)
            {
                lcd_enter_error();
            }
        }
        return;                              /* at most one segment per run */
    }
}

void lcd_update(void)
{
    switch (lcd_state)
    {
    case LCD_STATE_INIT:
        /* Catch-up guard: after an overrun this task may run twice in a row;
         * the LCD still needs its real waiting time between two steps. */
        if ((lcd_init_step > 0u) &&
            ((uint32_t)(HAL_GetTick() - lcd_last_step_ms) < LCD_INIT_GAP_MS))
        {
            break;
        }
        if (lcd_run_init_step(lcd_init_step) != I2C_BUS_OK)
        {
            lcd_enter_error();
            break;
        }
        lcd_last_step_ms = HAL_GetTick();
        lcd_init_step++;
        if (lcd_init_step >= LCD_INIT_STEPS)
        {
            lcd_shadow_fill(' ');            /* "clear" left the LCD blank */
            lcd_error_count  = 0u;
            lcd_next_segment = 0u;
            lcd_state        = LCD_STATE_READY;
        }
        break;

    case LCD_STATE_READY:
        lcd_flush_one_segment();
        break;

    case LCD_STATE_ERROR:
        if (lcd_retry_runs > 0u)
        {
            lcd_retry_runs--;
        }
        if (lcd_retry_runs == 0u)
        {
            lcd_init_step = 0u;
            lcd_state     = LCD_STATE_INIT;
        }
        break;

    default:
        lcd_enter_error();
        break;
    }
}

uint8_t lcd_is_ready(void)
{
    return (lcd_state == LCD_STATE_READY) ? 1u : 0u;
}

void lcd_init(void)
{
    lcd_clear();
    lcd_shadow_fill('\0');                   /* unknown content */
    lcd_state        = LCD_STATE_INIT;
    lcd_init_step    = 0u;
    lcd_last_step_ms = 0u;
    lcd_error_count  = 0u;
    lcd_retry_runs   = 0u;
    lcd_next_segment = 0u;
}

/* ---------------- Buffer side ---------------------------------------------- */

static char lcd_printable(char c)
{
    unsigned char u = (unsigned char)c;

    return ((u >= 0x20u) && (u <= 0x7Eu)) ? c : '?';
}

void lcd_clear(void)
{
    uint8_t r;
    uint8_t col;

    for (r = 0u; r < BOARD_LCD_ROWS; r++)
    {
        for (col = 0u; col < BOARD_LCD_COLS; col++)
        {
            lcd_buffer[r][col] = ' ';
        }
    }
    lcd_cursor_row = 0u;
    lcd_cursor_col = 0u;
}

void lcd_set_cursor(uint8_t row, uint8_t col)
{
    if ((row < BOARD_LCD_ROWS) && (col < BOARD_LCD_COLS))
    {
        lcd_cursor_row = row;
        lcd_cursor_col = col;
    }
}

void lcd_print_char(char c)
{
    if ((lcd_cursor_row < BOARD_LCD_ROWS) && (lcd_cursor_col < BOARD_LCD_COLS))
    {
        lcd_buffer[lcd_cursor_row][lcd_cursor_col] = lcd_printable(c);
        lcd_cursor_col++;
    }
}

void lcd_print_string(const char *text)
{
    if (text == 0)
    {
        return;
    }
    while (*text != '\0')
    {
        lcd_print_char(*text);
        text++;
    }
}

void lcd_print_number(int32_t value)
{
    char     digits[10];
    uint8_t  count = 0u;
    uint32_t magnitude;

    if (value < 0)
    {
        lcd_print_char('-');
        magnitude = (uint32_t)(-(value + 1)) + 1u;   /* also works for INT32_MIN */
    }
    else
    {
        magnitude = (uint32_t)value;
    }
    do
    {
        digits[count] = (char)('0' + (char)(magnitude % 10u));
        count++;
        magnitude /= 10u;
    } while ((magnitude != 0u) && (count < sizeof(digits)));

    while (count > 0u)
    {
        count--;
        lcd_print_char(digits[count]);
    }
}

void lcd_write_line(uint8_t row, const char *text)
{
    uint8_t col;

    if (row >= BOARD_LCD_ROWS)
    {
        return;
    }
    for (col = 0u; col < BOARD_LCD_COLS; col++)
    {
        if ((text != 0) && (*text != '\0'))
        {
            lcd_buffer[row][col] = lcd_printable(*text);
            text++;
        }
        else
        {
            lcd_buffer[row][col] = ' ';
        }
    }
}

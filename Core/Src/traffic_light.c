/*
 * traffic_light.c
 *
 * Purpose: drives the two traffic light modules and enforces the safety
 *          rule (see traffic_light.h).
 * HAL:     HAL_GPIO_WritePin (this is a hardware module).
 *
 * Glitch-free writing
 * -------------------
 * A road has two signals, A and B, so changing a colour may take two pin
 * writes. Between them the module shows a third code for about a
 * microsecond. Two rules make sure this in-between code is never unsafe:
 *
 * 1) Inside one road: first set the signals that go 0 -> 1, then clear the
 *    signals that go 1 -> 0. When A and B are on the same GPIO port (true
 *    on this board), each step is one register write, so the in-between
 *    code is (old | new): the old colour, the new colour, or Red (code 11).
 *    If the ports differ, the single "Green" bit is never left alone on
 *    the way (set the other bit first, clear the Green bit first).
 *
 * 2) Between the two roads: a road that is leaving Green is written first;
 *    a road that is becoming Green is written last. So while one road is
 *    being written, the other one is never Green unless the written road
 *    ends Red or Off.
 *
 * The host tests replay every safe old/new pair and check every
 * intermediate pin state.
 */
#include "traffic_light.h"
#include "main.h"               /* HAL, TLx_A / TLx_B labels */
#include "board_config.h"

#define TRAFFIC_SIG_A  0x2u     /* bit 1 of a colour code */
#define TRAFFIC_SIG_B  0x1u     /* bit 0 of a colour code */

/* The write order above needs Red = both signals, Off = no signal, and
 * Green/Amber = one signal each. */
_Static_assert((BOARD_TL1_CODE_RED == 0x3u) && (BOARD_TL1_CODE_OFF == 0x0u) &&
               ((BOARD_TL1_CODE_GREEN ^ BOARD_TL1_CODE_AMBER) == 0x3u),
               "traffic_light.c: unexpected colour codes for road 1");
_Static_assert((BOARD_TL2_CODE_RED == 0x3u) && (BOARD_TL2_CODE_OFF == 0x0u) &&
               ((BOARD_TL2_CODE_GREEN ^ BOARD_TL2_CODE_AMBER) == 0x3u),
               "traffic_light.c: unexpected colour codes for road 2");

typedef struct {
    GPIO_TypeDef *port_a;
    uint16_t      pin_a;
    GPIO_TypeDef *port_b;
    uint16_t      pin_b;
    uint8_t       code[TRAFFIC_COLOR_COUNT];   /* indexed by traffic_color_t */
} traffic_hw_t;

static const traffic_hw_t traffic_hw[TRAFFIC_ROAD_COUNT] = {
    { TL1_A_GPIO_Port, TL1_A_Pin, TL1_B_GPIO_Port, TL1_B_Pin,
      { BOARD_TL1_CODE_OFF, BOARD_TL1_CODE_RED, BOARD_TL1_CODE_AMBER, BOARD_TL1_CODE_GREEN } },
    { TL2_A_GPIO_Port, TL2_A_Pin, TL2_B_GPIO_Port, TL2_B_Pin,
      { BOARD_TL2_CODE_OFF, BOARD_TL2_CODE_RED, BOARD_TL2_CODE_AMBER, BOARD_TL2_CODE_GREEN } }
};

static traffic_color_t traffic_color[TRAFFIC_ROAD_COUNT];   /* shown now */
static uint8_t         traffic_fault;

static void traffic_write_pin(GPIO_TypeDef *port, uint16_t pin, uint8_t high)
{
    HAL_GPIO_WritePin(port, pin, (high != 0u) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* Write the signals in "bits" of one road to "high". */
static void traffic_write_signals(const traffic_hw_t *hw, uint8_t bits, uint8_t high)
{
    uint8_t green_bit = hw->code[TRAFFIC_GREEN];          /* A or B */
    uint8_t first;
    uint8_t second;

    if (bits == 0u)
    {
        return;
    }
    if ((bits == (TRAFFIC_SIG_A | TRAFFIC_SIG_B)) && (hw->port_a == hw->port_b))
    {
        /* Same port: both signals change in one register write */
        HAL_GPIO_WritePin(hw->port_a, (uint16_t)(hw->pin_a | hw->pin_b),
                          (high != 0u) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        return;
    }

    /* One pin at a time: never leave the Green bit alone on the way.
     * Setting: the other bit first. Clearing: the Green bit first. */
    if (high != 0u)
    {
        first  = (uint8_t)(green_bit ^ (TRAFFIC_SIG_A | TRAFFIC_SIG_B));
        second = green_bit;
    }
    else
    {
        first  = green_bit;
        second = (uint8_t)(green_bit ^ (TRAFFIC_SIG_A | TRAFFIC_SIG_B));
    }
    if ((bits & first) != 0u)
    {
        if (first == TRAFFIC_SIG_A) { traffic_write_pin(hw->port_a, hw->pin_a, high); }
        else                        { traffic_write_pin(hw->port_b, hw->pin_b, high); }
    }
    if ((bits & second) != 0u)
    {
        if (second == TRAFFIC_SIG_A) { traffic_write_pin(hw->port_a, hw->pin_a, high); }
        else                         { traffic_write_pin(hw->port_b, hw->pin_b, high); }
    }
}

/* Change one road: set the new signals first, then clear the old ones. */
static void traffic_write_road(traffic_road_t road, traffic_color_t color)
{
    const traffic_hw_t *hw = &traffic_hw[road];
    uint8_t old_code = hw->code[traffic_color[road]];
    uint8_t new_code = hw->code[color];

    traffic_write_signals(hw, (uint8_t)(new_code & (uint8_t)~old_code), 1u);
    traffic_write_signals(hw, (uint8_t)(old_code & (uint8_t)~new_code), 0u);
    traffic_color[road] = color;
}

uint8_t traffic_is_safe_pair(traffic_color_t road1, traffic_color_t road2)
{
    if (((uint32_t)road1 >= (uint32_t)TRAFFIC_COLOR_COUNT) ||
        ((uint32_t)road2 >= (uint32_t)TRAFFIC_COLOR_COUNT))
    {
        return 0u;                          /* not a colour */
    }
    if ((road1 == TRAFFIC_GREEN) && ((road2 == TRAFFIC_GREEN) || (road2 == TRAFFIC_AMBER)))
    {
        return 0u;
    }
    if ((road2 == TRAFFIC_GREEN) && (road1 == TRAFFIC_AMBER))
    {
        return 0u;
    }
    return 1u;
}

uint8_t traffic_set_state(traffic_color_t road1, traffic_color_t road2)
{
    uint8_t result = TRAFFIC_OK;

    if (traffic_fault != 0u)
    {
        road1  = TRAFFIC_RED;               /* fault latched: Red/Red only */
        road2  = TRAFFIC_RED;
        result = TRAFFIC_REJECTED;
    }
    else if (traffic_is_safe_pair(road1, road2) == 0u)
    {
        traffic_fault = 1u;                 /* unsafe request: never applied */
        road1  = TRAFFIC_RED;
        road2  = TRAFFIC_RED;
        result = TRAFFIC_REJECTED;
    }
    else
    {
        /* safe request */
    }

    /* Write order between the roads (rule 2 in the header comment) */
    if (((traffic_color[TRAFFIC_ROAD_2] == TRAFFIC_GREEN) && (road2 != TRAFFIC_GREEN)) ||
        (road1 == TRAFFIC_GREEN))
    {
        traffic_write_road(TRAFFIC_ROAD_2, road2);
        traffic_write_road(TRAFFIC_ROAD_1, road1);
    }
    else
    {
        traffic_write_road(TRAFFIC_ROAD_1, road1);
        traffic_write_road(TRAFFIC_ROAD_2, road2);
    }
    return result;
}

traffic_color_t traffic_get_color(traffic_road_t road)
{
    if ((uint32_t)road >= (uint32_t)TRAFFIC_ROAD_COUNT)
    {
        return TRAFFIC_RED;
    }
    return traffic_color[road];
}

uint8_t traffic_is_fault(void)
{
    return traffic_fault;
}

void traffic_init(void)
{
    uint8_t r;

    /* Start from a known output: all signals low = Off (as after reset) */
    for (r = 0u; r < (uint8_t)TRAFFIC_ROAD_COUNT; r++)
    {
        traffic_write_pin(traffic_hw[r].port_a, traffic_hw[r].pin_a, 0u);
        traffic_write_pin(traffic_hw[r].port_b, traffic_hw[r].pin_b, 0u);
        traffic_color[r] = TRAFFIC_OFF;
    }
    traffic_fault = 0u;
    (void)traffic_set_state(TRAFFIC_RED, TRAFFIC_RED);
}

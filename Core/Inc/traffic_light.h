/*
 * traffic_light.h
 *
 * Purpose: the two traffic light modules (road 1 on D3-D4, road 2 on
 *          D5-D6). This module is the only place that drives their pins.
 *
 * Safety rule enforced here: the pairs (Green, Green), (Green, Amber) and
 * (Amber, Green) never appear on the outputs.
 *   - traffic_set_state() is the ONLY function that changes the lights, and
 *     it always sets both roads together.
 *   - An unsafe request is not applied: both roads go Red, the fault flag is
 *     latched, and every later request is also answered with Red/Red until
 *     the board is reset.
 *   - The pins are written in an order that never shows an unsafe pair,
 *     not even for the microsecond between two pin writes (see the .c file).
 *
 * The other rule, "Green -> Red always passes through Amber for a defined
 * time", is guaranteed by the state machines (fsm_*.c) and checked by the
 * host tests at every tick.
 *
 * API:
 *   traffic_init()                      both roads Red, fault cleared
 *   traffic_set_state(road1, road2)     returns TRAFFIC_OK or TRAFFIC_REJECTED
 *   traffic_get_color(road)             colour shown now
 *   traffic_is_safe_pair(road1, road2)  1 if the pair is allowed
 *   traffic_is_fault()                  1 after an unsafe request
 */
#ifndef TRAFFIC_LIGHT_H
#define TRAFFIC_LIGHT_H

#include <stdint.h>

typedef enum {
    TRAFFIC_OFF = 0,
    TRAFFIC_RED,
    TRAFFIC_AMBER,
    TRAFFIC_GREEN,
    TRAFFIC_COLOR_COUNT
} traffic_color_t;

typedef enum {
    TRAFFIC_ROAD_1 = 0,
    TRAFFIC_ROAD_2,
    TRAFFIC_ROAD_COUNT
} traffic_road_t;

#define TRAFFIC_OK        1u
#define TRAFFIC_REJECTED  0u

void            traffic_init(void);
uint8_t         traffic_set_state(traffic_color_t road1, traffic_color_t road2);
traffic_color_t traffic_get_color(traffic_road_t road);
uint8_t         traffic_is_safe_pair(traffic_color_t road1, traffic_color_t road2);
uint8_t         traffic_is_fault(void);

#endif /* TRAFFIC_LIGHT_H */

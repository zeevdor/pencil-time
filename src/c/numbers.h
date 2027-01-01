#pragma once
#include <pebble.h>

// The numbers of the analog dial, already at their place. Two bits for each pixel, from paper to dark,
// and each row starts at a new byte.
typedef struct {
    GRect area;
    uint16_t first_byte;
} DialNumber;

extern const DialNumber DIAL_NUMBERS[12];
extern const uint8_t DIAL_NUMBER_DATA[];

#pragma once
#include "pencil.h"

typedef struct {
    GColor paper;
    PencilColors pencil;
    bool is_dark;
    const PencilColors *heart;      // NULL if it would not stand out, then it is drawn like the rest
    GColor shadow;      // Of the hands, there is none on black
} ColorChoice;

// The order must match the options in src/pkjs/config.js
#define COLORS_COUNT 8
extern const ColorChoice COLORS[COLORS_COUNT];

const PencilColors *steps_colors(bool is_dark);
const PencilColors *battery_colors(bool is_low, bool is_dark);
// By intensity. NULL in the normal range, and without a heart rate.
const PencilColors *heart_rate_colors(int heart_rate, int age, bool is_dark);
const PencilColors *temperature_colors(int degrees, bool is_fahrenheit, bool is_dark);

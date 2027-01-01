#pragma once
#include <pebble.h>

// The drawing is kept in a bitmap, so a stroke only has to be drawn once.
bool pencil_init(GSize size);
void pencil_deinit(void);
typedef enum {
    PENCIL_MAIN,
    PENCIL_BATTERY,
    PENCIL_HEART,
    PENCIL_TEMPERATURE,
    PENCIL_STEPS,
    PENCIL_COUNT    // The palette has room for 5
} PencilId;

// Light, medium and dark. New colors work at any time, nothing is redrawn.
typedef struct { GColor shades[3]; } PencilColors;
void pencil_set_paper(GColor paper);
void pencil_set_colors(PencilId pencil, const PencilColors *colors);

void pencil_draw_paper(GContext *ctx, GPoint origin);
void pencil_erase(GRect area);    // The x and the width must be even

// A line being drawn. Coordinates and lengths are in 1/16 px.
typedef struct {
    PencilId pencil;
    int16_t half_width;
    int32_t length;     // Whole stroke, for the taper at both ends
    int32_t position;   // Distance from the start of the stroke
    int32_t phase;      // Varies the pressure from stroke to stroke
} PencilLine;

#define PENCIL_UNIT 16
#define PENCIL_TAPER (14 * PENCIL_UNIT)   // A stroke is thinner this close to its ends

int32_t pencil_distance(GPoint from, GPoint to);
void pencil_line_segment(PencilLine *line, GPoint from, GPoint to);

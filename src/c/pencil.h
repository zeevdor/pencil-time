#pragma once
#include <pebble.h>

// The drawing is kept in a bitmap, so a stroke only has to be drawn once.
bool pencil_init(GSize size);
void pencil_deinit(void);
typedef enum {
    PENCIL_MAIN,
    PENCIL_BATTERY,
    PENCIL_HEART,
    PENCIL_STEPS,
    PENCIL_HEART_RATE,      // Its number
    PENCIL_TEMPERATURE,
    PENCIL_SHADOW,
    PENCIL_COUNT
} PencilId;

// Light, medium and dark. Only the main pencil and the temperature have room for three different
// ones. For the others medium and dark are the same, and the shadow is a single color.
typedef struct { GColor shades[3]; } PencilColors;
void pencil_set_paper(GColor paper);
// New colors also change what is already drawn. With NULL the pencil draws like the main one from
// now on, and that needs a new drawing, both when it starts and when it ends.
void pencil_set_colors(PencilId pencil, const PencilColors *colors);

void pencil_draw_paper(GContext *ctx, GPoint origin);
void pencil_erase(GRect area);    // The x and the width must be even

// Copies a part of the drawing, two pixels in a byte, and puts it back. The x and the width must be even.
void pencil_save(GRect area, uint8_t *copy);
void pencil_restore(GRect area, const uint8_t *copy);

// Fills a shape with an even tone from 1 to 3, or erases it with 0. Points are in 1/16 px.
// A shadow falls only on empty paper.
void pencil_fill(const GPoint *points, int num_points, PencilId pencil, int level, bool is_shadow);
// Draws pixels of 2 bits each, 0 stays as it is. Each row starts at a new byte.
void pencil_draw_pixels(GRect area, const uint8_t *pixels);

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

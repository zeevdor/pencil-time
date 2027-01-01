#pragma once
#include <pebble.h>
#include "handwriting.h"
#include "pencil.h"

// Handwriting and small drawings, used by both faces

// In glyph units
#define LETTER_GAP (GLYPH_HEIGHT * 16 / 100)
#define WORD_GAP (GLYPH_HEIGHT * 40 / 100)

// A glyph on the paper. Positions are in 1/16 px, scales in 1/16 px per 1024 glyph units.
typedef struct {
    const Glyph *glyph;
    GPoint origin;
    int32_t scale_x;
    int32_t scale_y;
    int16_t half_width;
    PencilId pencil;
} PlacedGlyph;

#define TEXT_HALF_WIDTH 34      // In 1/16 px

GPoint glyph_point(const PlacedGlyph *placed, int index);
const Stroke *glyph_stroke(const PlacedGlyph *placed, int stroke);
PencilLine start_stroke(const PlacedGlyph *placed, int index);
void draw_glyph(const PlacedGlyph *placed);
const Glyph *find_glyph(char c, int version);      // NULL for a space

// These are in pixels
int text_width(const char *text, int height);
typedef enum { MAKE_SMALLER, MAKE_NARROWER } TooWide;
// One centered line of text
void draw_text(const char *text, int center_x, int baseline, int height, int max_width, TooWide too_wide);
// From its top left corner. The size is without the tip at the right.
void draw_battery(GPoint battery, GSize size, int percent);

// --- ICONS ---
// Everything is in glyph units
typedef struct {
    int num_points;
    int half_width;
    GPoint points[13];
} IconStroke;

typedef struct {
    int width;
    int num_strokes;
    PencilId pencil;
    bool filled;            // The strokes are shapes, not lines, so their ends don't get thinner
    IconStroke strokes[9];
} Icon;

#define SHOES_TOP 426         // Above and below the baseline
#define SHOES_BOTTOM 19
extern const Icon SHOE_PRINTS;
extern const Icon HEART;

void draw_icon(const Icon *icon, GPoint origin, int32_t scale);
// Only some of its strokes
void draw_icon_strokes(const Icon *icon, int first, int end, GPoint origin, int32_t scale);

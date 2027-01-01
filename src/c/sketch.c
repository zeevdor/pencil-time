#include "sketch.h"

// --- GLYPHS ---
GPoint glyph_point(const PlacedGlyph *placed, int index) {
    return GPoint(placed->origin.x + POINTS[index][0] * placed->scale_x / 1024,
                  placed->origin.y + POINTS[index][1] * placed->scale_y / 1024);
}

const Stroke *glyph_stroke(const PlacedGlyph *placed, int stroke) {
    return &STROKES[placed->glyph->first_stroke + stroke];
}

PencilLine start_stroke(const PlacedGlyph *placed, int index) {
    const Stroke *stroke = glyph_stroke(placed, index);
    PencilLine line = {
        .pencil = placed->pencil,
        .half_width = placed->half_width,
        .phase = (placed->glyph->first_stroke + index) * 9973 % TRIG_MAX_ANGLE
    };
    for (int i = 1; i < stroke->num_points; i++) {
        line.length += pencil_distance(glyph_point(placed, stroke->first_point + i - 1),
                                       glyph_point(placed, stroke->first_point + i));
    }
    return line;
}

void draw_glyph(const PlacedGlyph *placed) {
    for (int s = 0; s < placed->glyph->num_strokes; s++) {
        const Stroke *stroke = glyph_stroke(placed, s);
        PencilLine line = start_stroke(placed, s);
        for (int i = 1; i < stroke->num_points; i++) {
            pencil_line_segment(&line, glyph_point(placed, stroke->first_point + i - 1),
                                glyph_point(placed, stroke->first_point + i));
        }
    }
}

const Glyph *find_glyph(char c, int version) {
    if (c >= '0' && c <= '9') {
        return &GLYPHS[(c - '0') * DIGIT_VERSIONS + version % DIGIT_VERSIONS];
    }
    const char *letter = c ? strchr(LETTERS, c) : NULL;
    return letter ? &GLYPHS[10 * DIGIT_VERSIONS + (letter - LETTERS) * LETTER_VERSIONS + version % LETTER_VERSIONS] : NULL;
}

// Repeated characters get different shapes
static int text_version(const char *text, int index) {
    int version = 0;
    for (int i = 0; i < index; i++) {
        version += text[i] == text[index];
    }
    return version;
}

int text_width(const char *text, int height) {
    int32_t width = -LETTER_GAP;
    for (int i = 0; text[i]; i++) {
        const Glyph *glyph = find_glyph(text[i], text_version(text, i));
        width += glyph ? glyph->width + LETTER_GAP : WORD_GAP;
    }
    return width > 0 ? width * height / GLYPH_HEIGHT : 0;
}

void draw_text(const char *text, int center_x, int baseline, int height, int max_width, TooWide too_wide) {
    int32_t x = 0, scale = 0, scale_y = 0;
    for (int pass = 0; pass < 2; pass++) {
        // The first pass measures, the second draws
        int32_t width = x - LETTER_GAP;
        if (pass) {
            if (width <= 0) {
                return;     // Nothing to draw
            }
            int32_t fit = max_width * PENCIL_UNIT * 1024 / width;
            scale = height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
            scale_y = too_wide == MAKE_NARROWER ? scale : 0;
            scale = scale > fit ? fit : scale;
            scale_y = scale_y ? scale_y : scale;
        }
        x = 0;
        for (int i = 0; text[i]; i++) {
            const Glyph *glyph = find_glyph(text[i], text_version(text, i));
            if (!glyph) {
                x += WORD_GAP;
                continue;
            }
            if (pass) {
                GPoint origin = GPoint(center_x * PENCIL_UNIT + (x - width / 2) * scale / 1024, baseline * PENCIL_UNIT);
                PlacedGlyph placed = { glyph, origin, scale, scale_y, TEXT_HALF_WIDTH, PENCIL_MAIN };
                draw_glyph(&placed);
            }
            x += glyph->width + LETTER_GAP;
        }
    }
}

// --- ICONS ---
// Drawn for this watchface, not from the handwriting sets. Everything is in glyph units.
// A pair of shoe prints, left and right, each with a sole of two strokes and a heel
const Icon SHOE_PRINTS = { 346, 6, PENCIL_STEPS, true, {
    { 2, 72, { { 76, -267 }, { 84, -217 } } },
    { 2, 62, { { 84, -217 }, { 92, -162 } } },
    { 2, 55, { { 124, -36 }, { 96, -32 } } },
    { 2, 72, { { 270, -354 }, { 262, -304 } } },
    { 2, 62, { { 262, -304 }, { 254, -249 } } },
    { 2, 55, { { 250, -119 }, { 222, -123 } } }
} };

const Icon HEART = { 322, 2, PENCIL_HEART, false, {
    { 8, 24, { { 157, -217 }, { 133, -287 }, { 77, -308 }, { 21, -273 }, { 4, -203 }, { 35, -126 }, { 98, -56 }, { 161, -7 } } },
    { 8, 24, { { 157, -217 }, { 189, -287 }, { 245, -308 }, { 301, -273 }, { 318, -203 }, { 287, -126 }, { 224, -56 }, { 161, -7 } } }
} };

void draw_icon_strokes(const Icon *icon, int first, int end, GPoint origin, int32_t scale) {
    for (int s = first; s < end; s++) {
        const IconStroke *stroke = &icon->strokes[s];
        GPoint points[ARRAY_LENGTH(stroke->points)];
        PencilLine line = { .pencil = icon->pencil, .half_width = stroke->half_width * scale / 1024, .phase = s * 9973 % TRIG_MAX_ANGLE };
        for (int i = 0; i < stroke->num_points; i++) {
            points[i] = GPoint(origin.x + stroke->points[i].x * scale / 1024, origin.y + stroke->points[i].y * scale / 1024);
            line.length += i ? pencil_distance(points[i - 1], points[i]) : 0;
        }
        if (icon->filled) {
            line.phase = 0;
            line.position = PENCIL_TAPER;
            line.length += 2 * PENCIL_TAPER;
        }
        for (int i = 1; i < stroke->num_points; i++) {
            pencil_line_segment(&line, points[i - 1], points[i]);
        }
    }
}

void draw_icon(const Icon *icon, GPoint origin, int32_t scale) {
    draw_icon_strokes(icon, 0, icon->num_strokes, origin, scale);
}

// --- BATTERY ---
// Positions are in pixels, from the battery's top left corner
static void draw_battery_line(GPoint battery, PencilId pencil, int x1, int y1, int x2, int y2, int half_width) {
    GPoint from = GPoint((battery.x + x1) * PENCIL_UNIT, (battery.y + y1) * PENCIL_UNIT);
    GPoint to = GPoint((battery.x + x2) * PENCIL_UNIT, (battery.y + y2) * PENCIL_UNIT);
    PencilLine line = { .pencil = pencil, .half_width = half_width, .length = pencil_distance(from, to), .phase = x1 * 2000 };
    pencil_line_segment(&line, from, to);
}

void draw_battery(GPoint battery, GSize size, int percent) {
    const int w = size.w, h = size.h;
    draw_battery_line(battery, PENCIL_MAIN, 0, 1, w, 0, 24);
    draw_battery_line(battery, PENCIL_MAIN, w, 0, w + 1, h, 24);
    draw_battery_line(battery, PENCIL_MAIN, w + 1, h, 0, h, 24);
    draw_battery_line(battery, PENCIL_MAIN, 0, h + 1, 0, -1, 24);
    draw_battery_line(battery, PENCIL_MAIN, w + 4, 4, w + 4, h - 4, 26);
    // Ten shading lines, one for each 10%
    for (int i = 0; i < (percent + 5) / 10; i++) {
        int x = 4 + i * (w - 5) / 10;
        draw_battery_line(battery, PENCIL_BATTERY, x + 2, 4, x, h - 4, 32);
    }
}

#include "face.h"
#include "handwriting.h"
#include "pencil.h"

// --- LAYOUT, in pixels ---
// Each area is erased before its part is drawn again, so the areas must not overlap.
// Their x and width must be even.
typedef struct {
    int center_x;
    int text_height;            // Capitals and digits in the date

    GRect date_area;
    int date_baseline;
    int date_max_width;

    GRect time_area;
    int time_middle;
    int time_height;
    int time_max_width;         // With AM or PM, if they are after the digits
    int digit_gap;
    int colon_gap;
    int half_line_width;        // In 1/16 px

    GRect am_pm_area;           // Only if AM and PM are below the digits, empty if they are after them
    int am_pm_height;           // 0 for no AM and PM
    int am_pm_baseline;

    GRect steps_area;
    int steps_baseline;
    int steps_max_width;
    int number_height;          // Digits and icons of the steps and the heart rate
    bool has_heart_rate;

    GRect battery_area;
    GRect battery;
} FaceLayout;

#if defined(PBL_PLATFORM_EMERY)
// Pebble Time 2, 200 x 228
static const FaceLayout LAYOUT_24H = {
    .center_x = 100, .text_height = 33,
    .date_area = { { 0, 0 }, { 200, 56 } }, .date_baseline = 42, .date_max_width = 184,
    .time_area = { { 0, 56 }, { 200, 86 } }, .time_middle = 98, .time_height = 72, .time_max_width = 186,
    .digit_gap = 9, .colon_gap = 20, .half_line_width = 68,
    .steps_area = { { 0, 142 }, { 200, 56 } }, .steps_baseline = 180, .steps_max_width = 186, .number_height = 26, .has_heart_rate = true,
    .battery_area = { { 0, 198 }, { 200, 30 } }, .battery = { { 74, 202 }, { 48, 17 } }
};
// AM or PM is below the minutes, and the battery moves to its row
static const FaceLayout LAYOUT_12H = {
    .center_x = 100, .text_height = 33,
    .date_area = { { 0, 0 }, { 200, 56 } }, .date_baseline = 42, .date_max_width = 184,
    .time_area = { { 0, 56 }, { 200, 83 } }, .time_middle = 96, .time_height = 72, .time_max_width = 186,
    .digit_gap = 9, .colon_gap = 20, .half_line_width = 68,
    .am_pm_area = { { 100, 139 }, { 100, 34 } }, .am_pm_height = 25, .am_pm_baseline = 168,
    .steps_area = { { 0, 173 }, { 200, 55 } }, .steps_baseline = 207, .steps_max_width = 186, .number_height = 26, .has_heart_rate = true,
    .battery_area = { { 0, 139 }, { 100, 34 } }, .battery = { { 12, 147 }, { 48, 17 } }
};
#elif defined(PBL_PLATFORM_GABBRO)
// Pebble Round 2, 260 x 260
static const FaceLayout LAYOUT_24H = {
    .center_x = 130, .text_height = 31,
    .date_area = { { 0, 0 }, { 260, 86 } }, .date_baseline = 71, .date_max_width = 184,
    .time_area = { { 0, 86 }, { 260, 91 } }, .time_middle = 130, .time_height = 76, .time_max_width = 230,
    .digit_gap = 10, .colon_gap = 24, .half_line_width = 72,
    .steps_area = { { 0, 177 }, { 260, 47 } }, .steps_baseline = 212, .steps_max_width = 176, .number_height = 33,
    .battery_area = { { 0, 224 }, { 260, 36 } }, .battery = { { 108, 226 }, { 40, 15 } }
};
// Smaller digits, to leave room for AM or PM after them
static const FaceLayout LAYOUT_12H = {
    .center_x = 130, .text_height = 31,
    .date_area = { { 0, 0 }, { 260, 86 } }, .date_baseline = 71, .date_max_width = 184,
    .time_area = { { 0, 86 }, { 260, 91 } }, .time_middle = 130, .time_height = 61, .time_max_width = 236,
    .digit_gap = 8, .colon_gap = 19, .half_line_width = 62,
    .am_pm_height = 23,
    .steps_area = { { 0, 177 }, { 260, 47 } }, .steps_baseline = 212, .steps_max_width = 176, .number_height = 33,
    .battery_area = { { 0, 224 }, { 260, 36 } }, .battery = { { 108, 226 }, { 40, 15 } }
};
#else
#error "This watch needs its own layout"
#endif

#define TEXT_HALF_WIDTH 34      // In 1/16 px
#define AM_PM_GAP 8             // From the last digit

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
} PlacedGlyph;

#define NOT_SET -2

static const FaceLayout *s_layout = &LAYOUT_24H;
static int s_day = NOT_SET;
static int s_steps = NOT_SET;       // -1 when Health has no data
static int s_heart_rate = NOT_SET;  // 0 when there is no recent one
static int s_battery = NOT_SET;
static bool s_icons_left;

static char s_time_text[7];         // Such as 1436, or 236PM

// --- GLYPHS ---
static GPoint glyph_point(const PlacedGlyph *placed, int index) {
    return GPoint(placed->origin.x + POINTS[index][0] * placed->scale_x / 1024,
                  placed->origin.y + POINTS[index][1] * placed->scale_y / 1024);
}

static const Stroke *glyph_stroke(const PlacedGlyph *placed, int stroke) {
    return &STROKES[placed->glyph->first_stroke + stroke];
}

static PencilLine start_stroke(const PlacedGlyph *placed, int index) {
    const Stroke *stroke = glyph_stroke(placed, index);
    PencilLine line = {
        .half_width = placed->half_width,
        .phase = (placed->glyph->first_stroke + index) * 9973 % TRIG_MAX_ANGLE
    };
    for (int i = 1; i < stroke->num_points; i++) {
        line.length += pencil_distance(glyph_point(placed, stroke->first_point + i - 1),
                                       glyph_point(placed, stroke->first_point + i));
    }
    return line;
}

static void draw_glyph(const PlacedGlyph *placed) {
    for (int s = 0; s < placed->glyph->num_strokes; s++) {
        const Stroke *stroke = glyph_stroke(placed, s);
        PencilLine line = start_stroke(placed, s);
        for (int i = 1; i < stroke->num_points; i++) {
            pencil_line_segment(&line, glyph_point(placed, stroke->first_point + i - 1),
                                glyph_point(placed, stroke->first_point + i));
        }
    }
}

static const Glyph *find_glyph(char c, int version) {
    if (c >= '0' && c <= '9') {
        return &GLYPHS[(c - '0') * DIGIT_VERSIONS + version % DIGIT_VERSIONS];
    }
    const char *letter = c ? strchr(LETTERS, c) : NULL;
    return letter ? &GLYPHS[10 * DIGIT_VERSIONS + (letter - LETTERS) * LETTER_VERSIONS + version % LETTER_VERSIONS] : NULL;
}

// Draws one centered line of text, smaller if it would not fit
static void draw_text(const char *text, int baseline, int max_width) {
    int32_t x = 0, scale = 0;
    for (int pass = 0; pass < 2; pass++) {
        // The first pass measures, the second draws
        int32_t width = x - LETTER_GAP;
        if (pass) {
            if (width <= 0) {
                return;     // Nothing to draw
            }
            int32_t fit = max_width * PENCIL_UNIT * 1024 / width;
            scale = s_layout->text_height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
            scale = scale > fit ? fit : scale;
        }
        x = 0;
        for (int i = 0; text[i]; i++) {
            int version = 0;    // Repeated characters get different shapes
            for (int j = 0; j < i; j++) {
                version += text[j] == text[i];
            }
            const Glyph *glyph = find_glyph(text[i], version);
            if (!glyph) {
                x += WORD_GAP;
                continue;
            }
            if (pass) {
                GPoint origin = GPoint(s_layout->center_x * PENCIL_UNIT + (x - width / 2) * scale / 1024, baseline * PENCIL_UNIT);
                PlacedGlyph placed = { glyph, origin, scale, scale, TEXT_HALF_WIDTH };
                draw_glyph(&placed);
            }
            x += glyph->width + LETTER_GAP;
        }
    }
}

// --- ICONS ---
// Drawn for this watchface, not from the handwriting sets. Everything is in glyph units.
typedef struct {
    int num_points;
    int half_width;
    GPoint points[8];
} IconStroke;

typedef struct {
    int width;
    int num_strokes;
    bool filled;            // The strokes are shapes, not lines, so their ends don't get thinner
    IconStroke strokes[6];
} Icon;

// A pair of shoe prints, each with a sole of two strokes and a heel
static const Icon SHOE_PRINTS = { 346, 6, true, {
    { 2, 72, { { 76, -267 }, { 84, -217 } } },
    { 2, 62, { { 84, -217 }, { 92, -162 } } },
    { 2, 55, { { 124, -36 }, { 96, -32 } } },
    { 2, 72, { { 270, -354 }, { 262, -304 } } },
    { 2, 62, { { 262, -304 }, { 254, -249 } } },
    { 2, 55, { { 250, -119 }, { 222, -123 } } }
} };

static const Icon HEART = { 322, 2, false, {
    { 8, 24, { { 157, -217 }, { 133, -287 }, { 77, -308 }, { 21, -273 }, { 4, -203 }, { 35, -126 }, { 98, -56 }, { 161, -7 } } },
    { 8, 24, { { 157, -217 }, { 189, -287 }, { 245, -308 }, { 301, -273 }, { 318, -203 }, { 287, -126 }, { 224, -56 }, { 161, -7 } } }
} };

static void draw_icon(const Icon *icon, GPoint origin, int32_t scale) {
    for (int s = 0; s < icon->num_strokes; s++) {
        const IconStroke *stroke = &icon->strokes[s];
        GPoint points[ARRAY_LENGTH(stroke->points)];
        PencilLine line = { .half_width = stroke->half_width * scale / 1024, .phase = s * 9973 % TRIG_MAX_ANGLE };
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

// --- NUMBERS WITH ICONS ---
#define DASH_WIDTH (GLYPH_HEIGHT * 36 / 100)
#define NUMBER_DIGIT_GAP 3      // These gaps are in pixels
#define NUMBER_ICON_GAP 6
#define NUMBER_GROUP_GAP 16     // Much wider, so that each icon belongs to its own number

// Width of the digits only, in glyph units
static int32_t number_width(const char *text) {
    int32_t width = 0;
    for (int i = 0; text[i]; i++) {
        width += text[i] == '-' ? DASH_WIDTH : find_glyph(text[i], i)->width;
    }
    return width;
}

// Returns the right side of the number. All positions are in 1/16 px.
static int32_t draw_number(const char *text, GPoint origin, int32_t scale_x, int32_t scale_y) {
    for (int i = 0; text[i]; i++) {
        origin.x += i ? NUMBER_DIGIT_GAP * PENCIL_UNIT : 0;
        if (text[i] == '-') {
            int32_t length = DASH_WIDTH * scale_x / 1024;
            GPoint from = GPoint(origin.x, origin.y - GLYPH_HEIGHT * 40 / 100 * scale_y / 1024);
            GPoint to = GPoint(from.x + length, from.y - 8);
            PencilLine line = { .half_width = TEXT_HALF_WIDTH, .length = pencil_distance(from, to) };
            pencil_line_segment(&line, from, to);
            origin.x += length;
        } else {
            PlacedGlyph placed = { find_glyph(text[i], i), origin, scale_x, scale_y, TEXT_HALF_WIDTH };
            draw_glyph(&placed);
            origin.x += placed.glyph->width * scale_x / 1024;
        }
    }
    return origin.x;
}

// Returns the right side of both
static int32_t draw_number_and_icon(const char *text, const Icon *icon, GPoint origin, int32_t scale_x, int32_t scale_y) {
    int32_t icon_width = icon->width * scale_y / 1024;
    if (s_icons_left) {
        draw_icon(icon, origin, scale_y);
        origin.x += icon_width + NUMBER_ICON_GAP * PENCIL_UNIT;
        return draw_number(text, origin, scale_x, scale_y);
    }
    origin.x = draw_number(text, origin, scale_x, scale_y) + NUMBER_ICON_GAP * PENCIL_UNIT;
    draw_icon(icon, origin, scale_y);
    return origin.x + icon_width;
}

static void draw_steps_and_heart_rate(void) {
    char steps[12] = "--", heart_rate[12] = "--";
    if (s_steps >= 0) {
        snprintf(steps, sizeof(steps), "%d", s_steps);
    }
    if (s_heart_rate > 0) {
        snprintf(heart_rate, sizeof(heart_rate), "%d", s_heart_rate);
    }

    // The icons and the height stay the same, long numbers are made narrower
    int32_t scale_y = s_layout->number_height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
    int gaps = (strlen(steps) - 1) * NUMBER_DIGIT_GAP + NUMBER_ICON_GAP;
    int32_t icons_width = SHOE_PRINTS.width;
    int32_t digits_width = number_width(steps);
    if (s_layout->has_heart_rate) {
        gaps += NUMBER_GROUP_GAP + (strlen(heart_rate) - 1) * NUMBER_DIGIT_GAP + NUMBER_ICON_GAP;
        icons_width += HEART.width;
        digits_width += number_width(heart_rate);
    }
    int32_t fixed_width = icons_width * scale_y / 1024 + gaps * PENCIL_UNIT;
    int32_t scale_x = (s_layout->steps_max_width * PENCIL_UNIT - fixed_width) * 1024 / digits_width;
    scale_x = scale_x > scale_y ? scale_y : scale_x;

    GPoint pen = GPoint(s_layout->center_x * PENCIL_UNIT - (fixed_width + digits_width * scale_x / 1024) / 2,
                        s_layout->steps_baseline * PENCIL_UNIT);
    pen.x = draw_number_and_icon(steps, &SHOE_PRINTS, pen, scale_x, scale_y);
    if (s_layout->has_heart_rate) {
        pen.x += NUMBER_GROUP_GAP * PENCIL_UNIT;
        draw_number_and_icon(heart_rate, &HEART, pen, scale_x, scale_y);
    }
}

// --- DATE, STEPS AND BATTERY ---
void face_set_date(const struct tm *time) {
    static const char DAYS[][4] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char MONTHS[][4] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    int day = time->tm_year * 366 + time->tm_yday;
    if (day == s_day) {
        return;
    }
    s_day = day;
    char text[16];
    snprintf(text, sizeof(text), "%s %d %s", DAYS[time->tm_wday], time->tm_mday, MONTHS[time->tm_mon]);
    pencil_erase(s_layout->date_area);
    draw_text(text, s_layout->date_baseline, s_layout->date_max_width);
}

// Offsets from the battery's top left corner, in pixels
static void draw_battery_line(PencilId pencil, int x1, int y1, int x2, int y2, int half_width) {
    GPoint from = GPoint((s_layout->battery.origin.x + x1) * PENCIL_UNIT, (s_layout->battery.origin.y + y1) * PENCIL_UNIT);
    GPoint to = GPoint((s_layout->battery.origin.x + x2) * PENCIL_UNIT, (s_layout->battery.origin.y + y2) * PENCIL_UNIT);
    PencilLine line = { .pencil = pencil, .half_width = half_width, .length = pencil_distance(from, to), .phase = x1 * 2000 };
    pencil_line_segment(&line, from, to);
}

static void draw_steps_and_battery(void) {
    if (s_steps == NOT_SET || s_battery == NOT_SET) {
        return;     // At launch, wait until both are known and draw once
    }
    pencil_erase(s_layout->steps_area);
    pencil_erase(s_layout->battery_area);
    draw_steps_and_heart_rate();

    const int w = s_layout->battery.size.w, h = s_layout->battery.size.h;
    draw_battery_line(PENCIL_MAIN, 0, 1, w, 0, 24);
    draw_battery_line(PENCIL_MAIN, w, 0, w + 1, h, 24);
    draw_battery_line(PENCIL_MAIN, w + 1, h, 0, h, 24);
    draw_battery_line(PENCIL_MAIN, 0, h + 1, 0, -1, 24);
    draw_battery_line(PENCIL_MAIN, w + 4, 4, w + 4, h - 4, 26);
    // Ten shading lines, one for each 10%
    for (int i = 0; i < (s_battery + 5) / 10; i++) {
        int x = 4 + i * (w - 5) / 10;
        draw_battery_line(PENCIL_BATTERY, x + 2, 4, x, h - 4, 32);
    }
}

void face_set_health(int steps, int heart_rate) {
    if (steps != s_steps || heart_rate != s_heart_rate) {
        s_steps = steps;
        s_heart_rate = heart_rate;
        draw_steps_and_battery();
    }
}

void face_set_battery(int percent) {
    if (percent != s_battery) {
        s_battery = percent;
        draw_steps_and_battery();
    }
}

void face_set_icons_left(bool icons_left) {
    if (icons_left != s_icons_left) {
        s_icons_left = icons_left;
        draw_steps_and_battery();
    }
}

void face_set_24h(bool is_24h) {
    const FaceLayout *layout = is_24h ? &LAYOUT_24H : &LAYOUT_12H;
    if (layout == s_layout) {
        return;
    }
    s_layout = layout;
    // Everything may move. The date and the time are drawn when they are set again.
    s_day = NOT_SET;
    s_time_text[0] = '\0';
    draw_steps_and_battery();
}

// --- TIME ---
void face_set_time(const struct tm *time) {
    bool is_24h = s_layout == &LAYOUT_24H;
    int hour = time->tm_hour;
    if (!is_24h) {
        hour = hour % 12 ? hour % 12 : 12;
    }
    char digits[5];
    snprintf(digits, sizeof(digits), is_24h ? "%02d%02d" : "%d%02d", hour, time->tm_min);
    const char *am_pm = is_24h ? "" : time->tm_hour < 12 ? "AM" : "PM";
    char text[sizeof(s_time_text)];
    snprintf(text, sizeof(text), "%s%s", digits, am_pm);
    if (strcmp(text, s_time_text) == 0) {
        return;
    }
    strcpy(s_time_text, text);

    // Each digit keeps its shape until it changes, and no shape appears twice.
    int count = strlen(digits);
    int seeds[4] = { time->tm_yday, time->tm_yday + time->tm_hour, time->tm_hour * 6 + time->tm_min / 10,
                     time->tm_hour * 60 + time->tm_min };
    const Glyph *glyphs[4];
    int32_t natural_width = 0;
    for (int i = 0; i < count; i++) {
        int version = seeds[i + 4 - count] * 7 + i * 3;
        bool taken;
        do {
            glyphs[i] = find_glyph(digits[i], version++);
            taken = false;
            for (int j = 0; j < i; j++) {
                taken |= glyphs[j] == glyphs[i];
            }
        } while (taken);
        natural_width += glyphs[i]->width;
    }

    // Everything but the digits has a fixed width. All widths from here are in 1/16 px.
    int32_t gaps_width = ((count - 2) * s_layout->digit_gap + s_layout->colon_gap) * PENCIL_UNIT;
    int32_t letter_scale = s_layout->am_pm_height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
    int32_t letters_width = 0;
    for (int i = 0; am_pm[i]; i++) {
        letters_width += (find_glyph(am_pm[i], 0)->width + (i ? LETTER_GAP : 0)) * letter_scale / 1024;
    }
    bool letters_below = s_layout->am_pm_area.size.h > 0;
    int32_t fixed_width = gaps_width;
    if (am_pm[0] && !letters_below) {
        fixed_width += AM_PM_GAP * PENCIL_UNIT + letters_width;
    }

    // Wide digits are made narrower, so that the height is always the same
    int32_t scale_y = s_layout->time_height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
    int32_t scale_x = (s_layout->time_max_width * PENCIL_UNIT - fixed_width) * 1024 / natural_width;
    scale_x = scale_x > scale_y ? scale_y : scale_x;
    int32_t x = s_layout->center_x * PENCIL_UNIT - (natural_width * scale_x / 1024 + fixed_width) / 2;
    int32_t top = s_layout->time_middle * PENCIL_UNIT - s_layout->time_height * PENCIL_UNIT / 2;
    int32_t baseline = top + s_layout->time_height * PENCIL_UNIT;

    pencil_erase(s_layout->time_area);
    for (int i = 0; i < count; i++) {
        PlacedGlyph placed = { glyphs[i], GPoint(x, baseline), scale_x, scale_y, s_layout->half_line_width };
        draw_glyph(&placed);
        x += glyphs[i]->width * scale_x / 1024;
        if (i == count - 3) {
            for (int dot = 0; dot < 2; dot++) {
                GPoint middle = GPoint(x + s_layout->colon_gap * PENCIL_UNIT / 2,
                                       (s_layout->time_middle + (dot ? 16 : -11) * s_layout->time_height / 76) * PENCIL_UNIT);
                GPoint from = GPoint(middle.x - 16, middle.y - 8), to = GPoint(middle.x + 16, middle.y + 16);
                PencilLine line = { .half_width = s_layout->half_line_width + 20, .length = pencil_distance(from, to),
                                    .phase = TRIG_MAX_ANGLE / 4 };
                pencil_line_segment(&line, from, to);
            }
            x += s_layout->colon_gap * PENCIL_UNIT;
        } else if (i < count - 1) {
            x += s_layout->digit_gap * PENCIL_UNIT;
        }
    }

    // AM or PM is after the digits, or below them and lined up with their right side
    if (letters_below) {
        pencil_erase(s_layout->am_pm_area);
        x -= letters_width;
        baseline = s_layout->am_pm_baseline * PENCIL_UNIT;
    } else {
        x += AM_PM_GAP * PENCIL_UNIT;
    }
    for (int i = 0; am_pm[i]; i++) {
        x += i ? LETTER_GAP * letter_scale / 1024 : 0;
        PlacedGlyph placed = { find_glyph(am_pm[i], 0), GPoint(x, baseline), letter_scale, letter_scale, TEXT_HALF_WIDTH };
        draw_glyph(&placed);
        x += placed.glyph->width * letter_scale / 1024;
    }
}

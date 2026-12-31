#include "face.h"
#include "handwriting.h"
#include "pencil.h"

// --- LAYOUT, in pixels ---
#define CENTER_X 130

#define DATE_BASELINE 71
#define DATE_MAX_WIDTH 184
#define DATE_BOTTOM 86          // The date's rows end and the time's rows start

#define TIME_MIDDLE 130
#define AM_PM_HEIGHT 23
#define AM_PM_GAP 8             // From the last digit
#define TIME_BOTTOM 177         // The time's rows end and the steps' rows start

#define STEPS_BASELINE 212
#define STEPS_MAX_WIDTH 176
#define STEPS_BOTTOM 260

#define TEXT_HEIGHT 31          // Capitals and digits in the date and the steps
#define TEXT_HALF_WIDTH 34      // In 1/16 px

#define BATTERY_LEFT 108
#define BATTERY_TOP 226
#define BATTERY_WIDTH 40
#define BATTERY_HEIGHT 15

typedef struct {
    int height;
    int max_width;              // With AM or PM
    int digit_gap;
    int colon_gap;
    int half_line_width;        // In 1/16 px
} TimeLayout;

static const TimeLayout LAYOUT_24H = { 76, 230, 10, 24, 72 };
static const TimeLayout LAYOUT_12H = { 61, 236, 8, 19, 62 };   // Smaller, to leave room for AM or PM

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

static bool s_is_24h;
static int s_day = NOT_SET;
static int s_steps = NOT_SET;       // -1 when Health has no data
static int s_battery = NOT_SET;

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
            scale = TEXT_HEIGHT * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
            scale = scale > fit ? fit : scale;
        }
        x = 0;
        for (int i = 0; text[i]; i++) {
            int version = 0;    // Repeated characters get different shapes
            for (int j = 0; j < i; j++) {
                version += text[j] == text[i];
            }
            const Glyph *glyph = find_glyph(text[i], version);
            if (!glyph && text[i] != '-') {
                x += WORD_GAP;
                continue;
            }
            if (pass) {
                GPoint origin = GPoint(CENTER_X * PENCIL_UNIT + (x - width / 2) * scale / 1024, baseline * PENCIL_UNIT);
                if (glyph) {
                    PlacedGlyph placed = { glyph, origin, scale, scale, TEXT_HALF_WIDTH };
                    draw_glyph(&placed);
                } else {
                    GPoint from = GPoint(origin.x, origin.y - 12 * PENCIL_UNIT);
                    GPoint to = GPoint(from.x + 9 * PENCIL_UNIT, from.y - 8);
                    PencilLine line = { .half_width = TEXT_HALF_WIDTH, .length = pencil_distance(from, to) };
                    pencil_line_segment(&line, from, to);
                }
            }
            x += (glyph ? glyph->width : GLYPH_HEIGHT * 30 / 100) + LETTER_GAP;
        }
    }
}

// --- DATE, STEPS AND BATTERY ---
void face_set_24h(bool is_24h) {
    s_is_24h = is_24h;
}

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
    pencil_erase_rows(0, DATE_BOTTOM);
    draw_text(text, DATE_BASELINE, DATE_MAX_WIDTH);
}

// Offsets from the battery's top left corner, in pixels
static void draw_battery_line(PencilId pencil, int x1, int y1, int x2, int y2, int half_width) {
    GPoint from = GPoint((BATTERY_LEFT + x1) * PENCIL_UNIT, (BATTERY_TOP + y1) * PENCIL_UNIT);
    GPoint to = GPoint((BATTERY_LEFT + x2) * PENCIL_UNIT, (BATTERY_TOP + y2) * PENCIL_UNIT);
    PencilLine line = { .pencil = pencil, .half_width = half_width, .length = pencil_distance(from, to), .phase = x1 * 2000 };
    pencil_line_segment(&line, from, to);
}

static void draw_steps_and_battery(void) {
    if (s_steps == NOT_SET || s_battery == NOT_SET) {
        return;     // At launch, wait until both are known and draw once
    }
    pencil_erase_rows(TIME_BOTTOM, STEPS_BOTTOM);
    char text[20];
    if (s_steps >= 0) {
        snprintf(text, sizeof(text), "%d steps", s_steps);
    } else {
        strcpy(text, "-- steps");
    }
    draw_text(text, STEPS_BASELINE, STEPS_MAX_WIDTH);

    const int w = BATTERY_WIDTH, h = BATTERY_HEIGHT;
    draw_battery_line(PENCIL_MAIN, 0, 1, w, 0, 24);
    draw_battery_line(PENCIL_MAIN, w, 0, w + 1, h, 24);
    draw_battery_line(PENCIL_MAIN, w + 1, h, 0, h, 24);
    draw_battery_line(PENCIL_MAIN, 0, h + 1, 0, -1, 24);
    draw_battery_line(PENCIL_MAIN, w + 4, 4, w + 4, 11, 26);
    // Ten shading lines, one for each 10%
    for (int i = 0; i < (s_battery + 5) / 10; i++) {
        int x = 4 + i * 7 / 2;
        draw_battery_line(PENCIL_BATTERY, x + 2, 4, x, h - 4, 32);
    }
}

void face_set_steps(int steps) {
    if (steps != s_steps) {
        s_steps = steps;
        draw_steps_and_battery();
    }
}

void face_set_battery(int percent) {
    if (percent != s_battery) {
        s_battery = percent;
        draw_steps_and_battery();
    }
}

// --- TIME ---
void face_set_time(const struct tm *time) {
    int hour = time->tm_hour;
    if (!s_is_24h) {
        hour = hour % 12 ? hour % 12 : 12;
    }
    char digits[5];
    snprintf(digits, sizeof(digits), s_is_24h ? "%02d%02d" : "%d%02d", hour, time->tm_min);
    const char *am_pm = s_is_24h ? "" : time->tm_hour < 12 ? "AM" : "PM";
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
    const TimeLayout *layout = s_is_24h ? &LAYOUT_24H : &LAYOUT_12H;
    int32_t fixed_width = ((count - 2) * layout->digit_gap + layout->colon_gap) * PENCIL_UNIT;
    int32_t letter_scale = AM_PM_HEIGHT * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
    for (int i = 0; am_pm[i]; i++) {
        fixed_width += i ? LETTER_GAP * letter_scale / 1024 : AM_PM_GAP * PENCIL_UNIT;
        fixed_width += find_glyph(am_pm[i], 0)->width * letter_scale / 1024;
    }

    // Wide digits are made narrower, so that the height is always the same
    int32_t scale_y = layout->height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
    int32_t scale_x = (layout->max_width * PENCIL_UNIT - fixed_width) * 1024 / natural_width;
    scale_x = scale_x > scale_y ? scale_y : scale_x;
    int32_t x = CENTER_X * PENCIL_UNIT - (natural_width * scale_x / 1024 + fixed_width) / 2;
    int32_t top = TIME_MIDDLE * PENCIL_UNIT - layout->height * PENCIL_UNIT / 2;
    int32_t baseline = top + layout->height * PENCIL_UNIT;

    pencil_erase_rows(DATE_BOTTOM, TIME_BOTTOM);
    for (int i = 0; i < count; i++) {
        PlacedGlyph placed = { glyphs[i], GPoint(x, baseline), scale_x, scale_y, layout->half_line_width };
        draw_glyph(&placed);
        x += glyphs[i]->width * scale_x / 1024;
        if (i == count - 3) {
            for (int dot = 0; dot < 2; dot++) {
                GPoint middle = GPoint(x + layout->colon_gap * PENCIL_UNIT / 2,
                                       (TIME_MIDDLE + (dot ? 16 : -11) * layout->height / LAYOUT_24H.height) * PENCIL_UNIT);
                GPoint from = GPoint(middle.x - 16, middle.y - 8), to = GPoint(middle.x + 16, middle.y + 16);
                PencilLine line = { .half_width = layout->half_line_width + 20, .length = pencil_distance(from, to),
                                    .phase = TRIG_MAX_ANGLE / 4 };
                pencil_line_segment(&line, from, to);
            }
            x += layout->colon_gap * PENCIL_UNIT;
        } else if (i < count - 1) {
            x += layout->digit_gap * PENCIL_UNIT;
        }
    }
    for (int i = 0; am_pm[i]; i++) {
        x += i ? LETTER_GAP * letter_scale / 1024 : AM_PM_GAP * PENCIL_UNIT;
        PlacedGlyph placed = { find_glyph(am_pm[i], 0), GPoint(x, baseline), letter_scale, letter_scale, TEXT_HALF_WIDTH };
        draw_glyph(&placed);
        x += placed.glyph->width * letter_scale / 1024;
    }
}

#include "analog.h"
#include "numbers.h"
#include "sketch.h"

// --- LAYOUT, in pixels ---
#if defined(PBL_PLATFORM_EMERY)
#define CENTER_X 100
#define CENTER_Y 101
#define MARKS_RADIUS 98
#define HOUR_MARK 10
#define MINUTE_MARK 5
#define HOUR_HAND 54
#define MINUTE_HAND 86
#define HAND_SIZE 78                // In % of the Round 2's, for all but the length
#define CHANGING_AREA GRect(0, 0, 200, 228)     // The hands and all texts
#elif defined(PBL_PLATFORM_GABBRO)
#define CENTER_X 130
#define CENTER_Y 130
#define MARKS_RADIUS 128
#define HOUR_MARK 13
#define MINUTE_MARK 7
#define HOUR_HAND 72
#define MINUTE_HAND 112
#define HAND_SIZE 100
#define CHANGING_AREA GRect(10, 10, 240, 240)   // The hands and all texts
#endif

#define CENTER GPoint(CENTER_X * PENCIL_UNIT, CENTER_Y * PENCIL_UNIT)
#define HAND_PX(size) ((size) * PENCIL_UNIT * HAND_SIZE / 1000)     // From 1/10 px to 1/16 px

static uint8_t *s_dial;             // The empty dial under them, NULL if there is no memory for it
static FaceDetails s_show;
static int s_battery;
static int s_steps;
static int s_heart_rate;
static int s_temperature = NO_TEMPERATURE;
static int s_minute = -1;           // On the screen, since the start of the year
static bool s_changed;

// --- HANDS ---
typedef struct {
    int length;
    int half_width;     // At its widest point, before the tip
    int32_t angle;
} Hand;

#define TAIL HAND_PX(170)
#define HUB HAND_PX(80)

static int32_t scaled(int32_t value, int32_t ratio) {
    return value * ratio / TRIG_MAX_RATIO;
}

// From the middle of the dial, along the hand and to its right
static GPoint hand_point(int32_t angle, int along, int right) {
    int32_t sin = sin_lookup(angle), cos = cos_lookup(angle);
    return GPoint(CENTER.x + scaled(along, sin) + scaled(right, cos), CENTER.y - scaled(along, cos) + scaled(right, sin));
}

static void draw_line(const GPoint *points, int num_points, int half_width) {
    PencilLine line = { .half_width = half_width, .phase = (points[0].x * 7 + points[0].y * 13) % TRIG_MAX_ANGLE };
    for (int i = 1; i < num_points; i++) {
        line.length += pencil_distance(points[i - 1], points[i]);
    }
    for (int i = 1; i < num_points; i++) {
        pencil_line_segment(&line, points[i - 1], points[i]);
    }
}

// A dagger: narrow in the middle, widest at 80% and then a point, with a short tail
static void hand_outline(const Hand *hand, int margin, GPoint *points) {
    const int w = hand->half_width + margin, shoulder = hand->length * 8 / 10, tip = hand->length + margin;
    const int16_t OUTLINE[][2] = { { -TAIL, -w * 62 / 100 }, { 0, -w / 2 }, { shoulder, -w }, { tip, 0 },
                                   { shoulder, w }, { 0, w / 2 }, { -TAIL, w * 62 / 100 } };
    for (int i = 0; i < 7; i++) {
        points[i] = hand_point(hand->angle, OUTLINE[i][0], OUTLINE[i][1]);
    }
    points[7] = points[0];
}

// Leaves some empty paper around the hand, so that it stands out where it is over a number
static void clear_paper(const Hand *hand) {
    GPoint points[8];
    hand_outline(hand, 3 * PENCIL_UNIT, points);
    pencil_fill(points, 7, PENCIL_MAIN, 0, false);
}

static void draw_shadow(const Hand *hand) {
    GPoint points[8];
    hand_outline(hand, 0, points);
    for (int i = 0; i < 8; i++) {
        points[i].x += 3 * PENCIL_UNIT;
        points[i].y += 4 * PENCIL_UNIT;
    }
    pencil_fill(points, 7, PENCIL_SHADOW, 1, true);
}

static void draw_hand(const Hand *hand) {
    GPoint points[8];
    hand_outline(hand, 0, points);
    pencil_fill(points, 7, PENCIL_MAIN, 0, false);
    // The side away from the light, which comes from the upper left, is shaded
    int side = -cos_lookup(hand->angle) * 55 / 100 - sin_lookup(hand->angle) * 83 / 100 > 0 ? -1 : 1;
    int shoulder = hand->length * 8 / 10;
    for (int along = -TAIL + 2 * PENCIL_UNIT; along < hand->length * 9 / 10; along += 46) {
        int width = along < 0 ? hand->half_width * 55 / 100
            : along < shoulder ? hand->half_width / 2 + hand->half_width * along / (2 * shoulder)
            : hand->half_width * (hand->length - along) / (hand->length - shoulder);
        GPoint stroke[2] = { hand_point(hand->angle, along - PENCIL_UNIT, side * 6),
                             hand_point(hand->angle, along + width * 7 / 10, side * (width - 10)) };
        draw_line(stroke, 2, 15);
    }
    draw_line(points, 8, 24);
    GPoint ridge[2] = { hand_point(hand->angle, -TAIL, 0), hand_point(hand->angle, hand->length, 0) };
    draw_line(ridge, 2, 12);
}

static void draw_ring(int radius, int half_width, bool fill) {
    GPoint points[25];
    for (int i = 0; i < 25; i++) {
        points[i] = hand_point(i * TRIG_MAX_ANGLE / 24, radius, 0);
    }
    if (fill) {
        pencil_fill(points, 24, PENCIL_MAIN, 0, false);
    }
    draw_line(points, 25, half_width);
}

static Hand hour_hand(int minute) {
    return (Hand) { HOUR_HAND * PENCIL_UNIT, HAND_PX(92), minute % 720 * TRIG_MAX_ANGLE / 720 };
}

static Hand minute_hand(int minute) {
    return (Hand) { MINUTE_HAND * PENCIL_UNIT, HAND_PX(74), minute % 60 * TRIG_MAX_ANGLE / 60 };
}

// --- NUMBERS ---
// In pixels
#define DIGIT_GAP 2
#define DASH_GAP 5      // After a minus, and between the two of --

// Width of the digits only, in glyph units
static int32_t digits_width(const char *text) {
    int32_t width = 0;
    for (int i = 0; text[i]; i++) {
        width += find_glyph(text[i], i)->width;
    }
    return width;
}

static int gap_after(const char *text, int index) {
    return !text[index + 1] ? 0 : text[index] == '-' ? DASH_GAP : DIGIT_GAP;
}

static int gaps_width(const char *text) {
    int width = 0;
    for (int i = 0; text[i]; i++) {
        width += gap_after(text, i);
    }
    return width;
}

static int number_width(const char *text, int height, int max_width) {
    int width = digits_width(text) * height / GLYPH_HEIGHT + gaps_width(text);
    return width > max_width ? max_width : width;
}

// Narrower if it would not fit. * is the degree sign.
static void draw_number(const char *text, int left, int baseline, int height, int max_width, PencilId pencil) {
    int32_t scale_y = height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT;
    int32_t scale_x = (number_width(text, height, max_width) - gaps_width(text)) * PENCIL_UNIT * 1024 / digits_width(text);
    GPoint pen = GPoint(left * PENCIL_UNIT, baseline * PENCIL_UNIT);
    for (int i = 0; text[i]; i++) {
        PlacedGlyph placed = { find_glyph(text[i], i), pen, scale_x, scale_y, text[i] == '-' ? 38 : text[i] == '*' ? 26 : 30, pencil };
        draw_glyph(&placed);
        pen.x += placed.glyph->width * scale_x / 1024 + gap_after(text, i) * PENCIL_UNIT;
    }
}

static int icon_width(const Icon *icon, int height) {
    return icon->width * height / GLYPH_HEIGHT;
}

static void draw_icon_at(const Icon *icon, int left, int baseline, int height) {
    draw_icon(icon, GPoint(left * PENCIL_UNIT, baseline * PENCIL_UNIT), height * PENCIL_UNIT * 1024 / GLYPH_HEIGHT);
}

// --- DATE AND DETAILS ---
typedef struct {
    char day[8];        // Such as Wed 30
    char month[4];
    char steps[8];
} Texts;

static void write_texts(const struct tm *time, Texts *texts) {
    static const char DAYS[][4] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char MONTHS[][4] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    snprintf(texts->day, sizeof(texts->day), "%s %d", DAYS[time->tm_wday], time->tm_mday);
    strcpy(texts->month, MONTHS[time->tm_mon]);
    snprintf(texts->steps, sizeof(texts->steps), s_steps >= 0 ? "%d" : "--", s_steps > 99999 ? 99999 : s_steps);
}

// * is the degree sign
static void write_temperature(char *text, size_t size) {
    snprintf(text, size, s_temperature == NO_TEMPERATURE ? "--" : "%d*", s_temperature);
}

#if defined(PBL_PLATFORM_GABBRO)
// The date and the steps are two blocks of two lines. There are four places for them, and each block
// has a few forms, such as the icon above or below the steps. They stay as they are until a hand
// comes too close. Then they move opposite each other if that lasts a while, or else to the places
// and forms that stay free the longest. From there they move as soon as opposite places are free
// for long enough.
#define TEXT_HEIGHT 17
#define NUMBER_HEIGHT 18
#define BLOCK_MAX_WIDTH 57      // Between the hub and the 3 or the 9
#define LINE_TOP 2              // The second line, from the middle of the block. The first one is above, just as far.
#define LINE_BOTTOM 20
#define DESCENDER 8
#define MIN_ROOM (4 * PENCIL_UNIT)
#define SMALL_GAIN 12           // In 1/16 px, not worth a move if nothing is really free
// In minutes
#define LOOK_AHEAD 90
#define OPPOSITE_IF_MOVING 10   // They have to move anyway, so this is worth it
#define OPPOSITE_IF_FREE 17     // They could stay, so this has to last longer
#define SHORTEST_STAY 10        // Unless a hand comes too close

enum { ABOVE, RIGHT, BELOW, LEFT, PLACES_COUNT };
static const GPoint PLACES[PLACES_COUNT] = { { 0, -53 }, { 51, 0 }, { 0, 51 }, { -51, 0 } };     // From the middle of the dial
static int s_date_place = BELOW, s_steps_place = ABOVE;

#define FORMS_COUNT 4
#define SIDE_SHIFT 9            // On the left and right there is some room to move up or down
#define ICON_BELOW_SHIFT 22     // Keeps the number of the steps where it is
static int s_date_form, s_steps_form;
static int s_moved = -SHORTEST_STAY;    // When they took other places, in minutes since the start of the year

typedef struct {
    int first, second;      // Width of each line, in pixels
    int bottom;             // The second line is lower if it has a p or y
    int side_shift;         // Downwards, only on the left and right
} Block;

// Free space between a hand and a point, in 1/16 px. Below 0 if the point is under the hand.
static int point_room(const Hand *hand, int32_t sin, int32_t cos, int x, int y) {
    int along = scaled(x, sin) - scaled(y, cos), right = abs(scaled(x, cos) + scaled(y, sin));
    int shoulder = hand->length * 8 / 10;
    int width = along < 0 ? hand->half_width * 62 / 100
        : along < shoulder ? hand->half_width / 2 + hand->half_width * along / (2 * shoulder)
        : along < hand->length ? hand->half_width * (hand->length - along) / (hand->length - shoulder) : 0;
    int beyond = along > 0 ? along - hand->length : -TAIL - along;
    return beyond > right - width ? beyond : right - width;
}

static int block_room(const Block *block, GPoint place, const Hand *hand) {
    int32_t sin = sin_lookup(hand->angle), cos = cos_lookup(hand->angle);
    int room = INT16_MAX;
    // Points along the edges, because a hand can't be inside without crossing them. They are close
    // enough to notice the tip of a hand, and include the width of the pencil line.
    for (int line = 0; line < 2; line++) {
        int width = line ? block->second : block->first;
        int top = place.y + (line ? LINE_TOP : -LINE_BOTTOM), height = (line ? block->bottom : LINE_BOTTOM) - LINE_TOP;
        for (int i = 0; i <= 12; i++) {
            int x = place.x * PENCIL_UNIT + (i - 6) * (width + 3) * PENCIL_UNIT / 12;
            for (int j = 0; j <= 3; j += i % 12 ? 3 : 1) {
                int y = top * PENCIL_UNIT + j * height * PENCIL_UNIT / 3;
                int here = point_room(hand, sin, cos, x, y);
                room = here < room ? here : room;
            }
        }
    }
    return room;
}

static GPoint block_middle(const Block *block, int place) {
    bool is_side = place == LEFT || place == RIGHT;
    return GPoint(PLACES[place].x, PLACES[place].y + (is_side ? block->side_shift : 0));
}

static int room_at(const Block *block, int place, int minute) {
    Hand hour = hour_hand(minute), other = minute_hand(minute);
    GPoint middle = block_middle(block, place);
    int by_hour = block_room(block, middle, &hour), by_minute = block_room(block, middle, &other);
    return by_hour < by_minute ? by_hour : by_minute;
}

// How good it is: the minutes it stays free, or the missing space (below 0) if it is not free now.
// The room is the one at this minute.
static int rate(const Block *block, int place, int minute, int room) {
    if (room < MIN_ROOM) {
        return room - MIN_ROOM;
    }
    int minutes = 1;
    while (minutes < LOOK_AHEAD && room_at(block, place, minute + minutes) >= MIN_ROOM) {
        minutes++;
    }
    return minutes;
}

// The best form for a place, and how good that is. If two are as good, the one with more room now.
static int rate_place(const Block *forms, int place, int minute, int *best_form) {
    int best = 0, best_room = 0;
    for (int form = 0; form < FORMS_COUNT; form++) {
        int room = room_at(&forms[form], place, minute), rating = rate(&forms[form], place, minute, room);
        if (form == 0 || rating > best || (rating == best && room > best_room)) {
            best = rating;
            *best_form = form;
            best_room = room;
        }
    }
    return best;
}

typedef struct { int date_place, date_form, steps_place, steps_form; } Choice;

static void take(const Choice *choice, int minute) {
    if (choice->date_place != s_date_place || choice->steps_place != s_steps_place) {
        s_moved = minute;
    }
    s_date_place = choice->date_place;
    s_date_form = choice->date_form;
    s_steps_place = choice->steps_place;
    s_steps_form = choice->steps_form;
}

// Moves them opposite each other, if that stays free for some minutes
static bool move_opposite(const Block *date, const Block *steps, int minute, int minutes) {
    Choice pairs[2] = { { .date_place = BELOW, .steps_place = ABOVE }, { .date_place = RIGHT, .steps_place = LEFT } };
    int best = -1, best_rating = minutes - 1;
    for (int i = 0; i < 2; i++) {
        int rating = rate_place(date, pairs[i].date_place, minute, &pairs[i].date_form);
        if (rating <= best_rating) {
            continue;
        }
        int steps_rating = rate_place(steps, pairs[i].steps_place, minute, &pairs[i].steps_form);
        rating = steps_rating < rating ? steps_rating : rating;
        if (rating > best_rating) {
            best = i;
            best_rating = rating;
        }
    }
    if (best >= 0) {
        take(&pairs[best], minute);
    }
    return best >= 0;
}

// Opposite each other, the steps are always above or on the left
static bool is_allowed(int date_place, int steps_place) {
    return date_place != steps_place && !(date_place == ABOVE && steps_place == BELOW) &&
        !(date_place == LEFT && steps_place == RIGHT);
}

static void choose_places(const Block *date, const Block *steps, int minute) {
    int room = room_at(&date[s_date_form], s_date_place, minute);
    if (s_show.steps) {
        int steps_room = room_at(&steps[s_steps_form], s_steps_place, minute);
        room = steps_room < room ? steps_room : room;
    }
    bool can_stay = !s_show.steps || is_allowed(s_date_place, s_steps_place);
    if (can_stay && room >= MIN_ROOM) {
        bool is_opposite = abs(s_date_place - s_steps_place) == 2;
        if (s_show.steps && !is_opposite && abs(minute - s_moved) >= SHORTEST_STAY) {
            move_opposite(date, steps, minute, OPPOSITE_IF_FREE);
        }
        return;
    }
    if (s_show.steps && move_opposite(date, steps, minute, OPPOSITE_IF_MOVING)) {
        return;
    }
    int date_forms[PLACES_COUNT], steps_forms[PLACES_COUNT], date_ratings[PLACES_COUNT], steps_ratings[PLACES_COUNT];
    for (int place = 0; place < PLACES_COUNT; place++) {
        date_ratings[place] = rate_place(date, place, minute, &date_forms[place]);
        if (s_show.steps) {
            steps_ratings[place] = rate_place(steps, place, minute, &steps_forms[place]);
        }
    }
    int best = INT16_MIN, best_date = s_date_place, best_steps = s_steps_place;
    for (int d = 0; d < PLACES_COUNT; d++) {
        for (int s = 0; s < PLACES_COUNT; s++) {
            if (s_show.steps ? !is_allowed(d, s) : s != s_steps_place) {
                continue;
            }
            int rating = s_show.steps && steps_ratings[s] < date_ratings[d] ? steps_ratings[s] : date_ratings[d];
            // If it makes no difference, one of them stays
            rating = rating * 4 + (d == s_date_place) + (s == s_steps_place);
            if (rating > best) {
                best = rating;
                best_date = d;
                best_steps = s;
            }
        }
    }
    if (can_stay && best < 0 && (room - MIN_ROOM + SMALL_GAIN) * 4 >= best) {
        return;
    }
    Choice choice = { best_date, date_forms[best_date], best_steps, s_show.steps ? steps_forms[best_steps] : s_steps_form };
    take(&choice, minute);
}

// --- TEMPERATURE ---
// It is short, so it has places of its own: also the four between the others. It can shift a little
// in each of them. It takes the one with the most space, and moves when a hand or a text comes too
// close, or when another one is clearly better.
#define DIAGONAL 41             // From the middle of the dial
#define SHIFT_STEP 5
#define SHIFT_STEPS 2           // In each direction
#define GOOD_STAY 12            // In minutes
#define SHORT_STAY 5            // Better than nothing
#define ENOUGH_SPACE (14 * PENCIL_UNIT)     // More doesn't count
#define BETTER (3 * PENCIL_UNIT)            // Worth a move
#define FAR_FROM_TEXTS (30 * PENCIL_UNIT)   // Counts a little, for the larger empty areas
#define HUB_SPACE 9             // Radius, with its line
#define MAX_LINES 4

static const GPoint TEMPERATURE_PLACES[] = {
    { -DIAGONAL, -DIAGONAL }, { DIAGONAL, -DIAGONAL }, { DIAGONAL, DIAGONAL }, { -DIAGONAL, DIAGONAL },
    { 0, -51 }, { 0, 49 }, { -51, 0 }, { 51, 0 }
};
static GPoint s_temperature_middle;     // From the middle of the dial, where it is never free at first

typedef struct {
    GRect lines[MAX_LINES];
    int count;
} Lines;

static void add_block(Lines *lines, const Block *block, int place) {
    GPoint middle = block_middle(block, place);
    int x = CENTER_X + middle.x, y = CENTER_Y + middle.y;
    lines->lines[lines->count++] = GRect(x - block->first / 2 - 1, y - LINE_BOTTOM, block->first + 2, LINE_BOTTOM - LINE_TOP);
    lines->lines[lines->count++] = GRect(x - block->second / 2 - 1, y + LINE_TOP, block->second + 2, block->bottom - LINE_TOP);
}

// Where the date and the steps are
static Lines all_lines(const Block *date, const Block *steps) {
    Lines lines = { .count = 0 };
    add_block(&lines, &date[s_date_form], s_date_place);
    if (s_show.steps) {
        add_block(&lines, &steps[s_steps_form], s_steps_place);
    }
    return lines;
}

// Where they will be in the next minutes, starting with the next one
static void look_ahead(const Block *date, const Block *steps, int minute, Lines *next) {
    Choice now = { s_date_place, s_date_form, s_steps_place, s_steps_form };
    int moved = s_moved;
    for (int i = 0; i < GOOD_STAY - 1; i++) {
        choose_places(date, steps, minute + 1 + i);
        next[i] = all_lines(date, steps);
    }
    take(&now, minute);
    s_moved = moved;
}

static GRect temperature_area(GPoint middle, int width) {
    return GRect(CENTER_X + middle.x - width / 2 - 1, CENTER_Y + middle.y - NUMBER_HEIGHT / 2, width + 2, NUMBER_HEIGHT);
}

// In 1/16 px, 0 if they overlap
static int space_between(GRect a, GRect b) {
    int x = a.origin.x > b.origin.x ? a.origin.x - b.origin.x - b.size.w : b.origin.x - a.origin.x - a.size.w;
    int y = a.origin.y > b.origin.y ? a.origin.y - b.origin.y - b.size.h : b.origin.y - a.origin.y - a.size.h;
    return pencil_distance(GPointZero, GPoint(x > 0 ? x * PENCIL_UNIT : 0, y > 0 ? y * PENCIL_UNIT : 0));
}

// To both hands, below 0 if one is over it
static int space_to_hands(GRect area, int minute) {
    Hand hands[2] = { hour_hand(minute), minute_hand(minute) };
    int space = INT16_MAX;
    for (int h = 0; h < 2; h++) {
        int32_t sin = sin_lookup(hands[h].angle), cos = cos_lookup(hands[h].angle);
        for (int i = 0; i <= 8; i++) {
            int x = (area.origin.x - CENTER_X) * PENCIL_UNIT + area.size.w * PENCIL_UNIT * i / 8;
            for (int j = 0; j <= 4; j += i % 8 ? 4 : 1) {
                int y = (area.origin.y - CENTER_Y) * PENCIL_UNIT + area.size.h * PENCIL_UNIT * j / 4;
                int here = point_room(&hands[h], sin, cos, x, y);
                space = here < space ? here : space;
            }
        }
    }
    return space;
}

static int space_to_texts(GRect area, const Lines *lines) {
    int space = FAR_FROM_TEXTS;
    for (int i = 0; i < lines->count; i++) {
        int here = space_between(area, lines->lines[i]);
        space = here < space ? here : space;
    }
    return space;
}

// How good an area is now, below 0 if it is not free
static int rate_area(GRect area, const Lines *lines, int minute) {
    int to_texts = space_to_texts(area, lines);
    int space = to_texts < ENOUGH_SPACE ? to_texts : ENOUGH_SPACE;
    GRect hub = GRect(CENTER_X - HUB_SPACE, CENTER_Y - HUB_SPACE, 2 * HUB_SPACE, 2 * HUB_SPACE);
    for (int i = -1; i < 12 && space >= MIN_ROOM; i++) {
        int here = space_between(area, i < 0 ? hub : DIAL_NUMBERS[i].area);
        space = here < space ? here : space;
    }
    if (space >= MIN_ROOM) {
        int here = space_to_hands(area, minute);
        space = here < space ? here : space;
    }
    return space < MIN_ROOM ? -1 : space + to_texts / 10;
}

// Returns false if there is no free place now
static bool place_temperature(const Block *date, const Block *steps, int width, int minute) {
    static Lines next[GOOD_STAY - 1];   // Too large for the stack
    bool is_next_known = false;         // It takes a while and is rarely needed
    const Lines lines = all_lines(date, steps);
    enum { GOOD = 2048, SHORT = 1024 };     // Above all ratings
    int now = rate_area(temperature_area(s_temperature_middle, width), &lines, minute);
    // While it can stay, only a good place is worth a move
    int best = now < 0 ? -1 : GOOD + now + BETTER - 1;
    GPoint best_middle = s_temperature_middle;
    for (unsigned place = 0; place < ARRAY_LENGTH(TEMPERATURE_PLACES); place++) {
        for (int shift = 0; shift < (2 * SHIFT_STEPS + 1) * (2 * SHIFT_STEPS + 1); shift++) {
            GPoint middle = TEMPERATURE_PLACES[place];
            middle.x += (shift % (2 * SHIFT_STEPS + 1) - SHIFT_STEPS) * SHIFT_STEP;
            middle.y += (shift / (2 * SHIFT_STEPS + 1) - SHIFT_STEPS) * SHIFT_STEP;
            GRect area = temperature_area(middle, width);
            int rating = rate_area(area, &lines, minute);
            if (rating < 0 || GOOD + rating <= best) {
                continue;
            }
            if (!is_next_known) {
                look_ahead(date, steps, minute, next);
                is_next_known = true;
            }
            int minutes = 1;
            while (minutes < GOOD_STAY && space_to_texts(area, &next[minutes - 1]) >= MIN_ROOM &&
                   space_to_hands(area, minute + minutes) >= MIN_ROOM) {
                minutes++;
            }
            rating += minutes == GOOD_STAY ? GOOD : minutes >= SHORT_STAY ? SHORT : 0;
            if (rating > best) {
                best = rating;
                best_middle = middle;
            }
        }
    }
    s_temperature_middle = best_middle;
    return best >= 0;
}

static int date_width(const char *text) {
    int width = text_width(text, TEXT_HEIGHT);
    return width > BLOCK_MAX_WIDTH ? BLOCK_MAX_WIDTH : width;
}

static void draw_details(const Texts *texts, int minute) {
    // Wed 30 and Sep, or Wed and 30 Sep
    char weekday[4] = { texts->day[0], texts->day[1], texts->day[2], '\0' }, day_and_month[8];
    snprintf(day_and_month, sizeof(day_and_month), "%s %s", texts->day + 4, texts->month);
    bool has_descender = strpbrk(texts->month, "py") != NULL;
    int bottom = LINE_BOTTOM + (has_descender ? DESCENDER : 0);
    Block long_first = { date_width(texts->day), date_width(texts->month), bottom, 0 };
    Block short_first = { date_width(weekday), date_width(day_and_month), bottom, 0 };
    Block date[FORMS_COUNT] = { long_first, short_first, long_first, short_first };
    date[2].side_shift = -SIDE_SHIFT;
    date[3].side_shift = has_descender ? SIDE_SHIFT - 6 : SIDE_SHIFT;   // Not into the 4 or 8

    int icon = icon_width(&SHOE_PRINTS, NUMBER_HEIGHT), number = number_width(texts->steps, NUMBER_HEIGHT, BLOCK_MAX_WIDTH);
    const Block steps[FORMS_COUNT] = {
        { icon, number, LINE_BOTTOM, 0 },
        { number, icon, LINE_BOTTOM, ICON_BELOW_SHIFT },
        { icon, number, LINE_BOTTOM, -SIDE_SHIFT },
        { number, icon, LINE_BOTTOM, ICON_BELOW_SHIFT - SIDE_SHIFT }
    };
    choose_places(date, steps, minute);

    bool is_flipped = s_date_form % 2;
    GPoint middle = block_middle(&date[s_date_form], s_date_place);
    int x = CENTER_X + middle.x, y = CENTER_Y + middle.y;
    draw_text(is_flipped ? weekday : texts->day, x, y - LINE_TOP, TEXT_HEIGHT, BLOCK_MAX_WIDTH, MAKE_NARROWER);
    draw_text(is_flipped ? day_and_month : texts->month, x, y + LINE_BOTTOM, TEXT_HEIGHT, BLOCK_MAX_WIDTH, MAKE_NARROWER);
    if (s_show.steps) {
        is_flipped = s_steps_form % 2;
        middle = block_middle(&steps[s_steps_form], s_steps_place);
        x = CENTER_X + middle.x;
        y = CENTER_Y + middle.y;
        draw_icon_at(&SHOE_PRINTS, x - icon / 2, is_flipped ? y + LINE_BOTTOM + 1 : y - LINE_TOP - 1, NUMBER_HEIGHT);
        draw_number(texts->steps, x - number / 2, is_flipped ? y - LINE_TOP : y + LINE_BOTTOM, NUMBER_HEIGHT, BLOCK_MAX_WIDTH, PENCIL_MAIN);
    }

    if (s_show.weather) {
        char temperature[8];
        write_temperature(temperature, sizeof(temperature));
        int width = number_width(temperature, NUMBER_HEIGHT, BLOCK_MAX_WIDTH);
        if (place_temperature(date, steps, width, minute)) {
            draw_number(temperature, CENTER_X + s_temperature_middle.x - width / 2, CENTER_Y + s_temperature_middle.y + NUMBER_HEIGHT / 2,
                        NUMBER_HEIGHT, BLOCK_MAX_WIDTH, PENCIL_TEMPERATURE);
        }
    }
}
#else
#define CORNER_HEIGHT 18        // Temperature and heart rate
#define CORNER_MAX_WIDTH 42
#define HEART_HEIGHT 15
#define LINE_BASELINE 222       // The last line
#define WEEKDAY_BASELINE 199
#define MARGIN 4

// A left aligned text
static void draw_text_at(const char *text, int left, int baseline, int height, int max_width) {
    int width = text_width(text, height);
    width = width > max_width ? max_width : width;
    draw_text(text, left + width / 2, baseline, height, max_width, MAKE_NARROWER);
}

// Everything is in the corners around the dial
static void draw_details(const Texts *texts, int minute) {
    char text[16];
    if (s_show.weather) {
        write_temperature(text, sizeof(text));
        draw_number(text, 3, CORNER_HEIGHT + 2, CORNER_HEIGHT, CORNER_MAX_WIDTH, PENCIL_TEMPERATURE);
    }
    if (s_show.heart_rate) {
        snprintf(text, sizeof(text), s_heart_rate > 0 ? "%d" : "--", s_heart_rate);
        int left = 197 - number_width(text, CORNER_HEIGHT, CORNER_MAX_WIDTH);
        draw_number(text, left, CORNER_HEIGHT + 2, CORNER_HEIGHT, CORNER_MAX_WIDTH, PENCIL_HEART_RATE);
        draw_icon_at(&HEART, left - 4 - icon_width(&HEART, HEART_HEIGHT), HEART_HEIGHT, HEART_HEIGHT);    // High, above the minute marks
    }
    if (s_show.steps) {
        // The weekday and the battery are in the corners above the last line
        char weekday[4] = { texts->day[0], texts->day[1], texts->day[2], '\0' };
        draw_text_at(weekday, MARGIN, WEEKDAY_BASELINE, 17, 46);
        snprintf(text, sizeof(text), "%s %s", texts->day + 4, texts->month);
        draw_text_at(text, MARGIN, LINE_BASELINE, 19, 88);
        int left = 197 - icon_width(&SHOE_PRINTS, 19);
        draw_icon_at(&SHOE_PRINTS, left, LINE_BASELINE, 19);
        draw_number(texts->steps, left - 4 - number_width(texts->steps, 18, 72), LINE_BASELINE, 18, 72, PENCIL_MAIN);
        if (s_show.battery) {
            draw_battery(GPoint(157, 186), GSize(34, 12), s_battery);
        }
        return;
    }
    // One line is enough
    snprintf(text, sizeof(text), "%s %s", texts->day, texts->month);
    if (s_show.battery) {
        draw_text_at(text, MARGIN, LINE_BASELINE, 19, 120);
        draw_battery(GPoint(142, 206), GSize(48, 17), s_battery);
    } else {
        draw_text(text, CENTER_X, LINE_BASELINE, 19, 190, MAKE_NARROWER);
    }
}
#endif

// --- DIAL ---
static void draw_dial(void) {
    pencil_erase(GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
    for (int i = 0; i < 60; i++) {
        bool is_hour = i % 5 == 0;
        int32_t angle = i * TRIG_MAX_ANGLE / 60;
        GPoint mark[2] = { hand_point(angle, MARKS_RADIUS * PENCIL_UNIT, 0),
                           hand_point(angle, (MARKS_RADIUS - (is_hour ? HOUR_MARK : MINUTE_MARK)) * PENCIL_UNIT, 0) };
        draw_line(mark, 2, is_hour ? 30 : 15);
    }
    for (int i = 0; i < 12; i++) {
        pencil_draw_pixels(DIAL_NUMBERS[i].area, DIAL_NUMBER_DATA + DIAL_NUMBERS[i].first_byte);
    }
}

void analog_start(void) {
    s_minute = -1;
    draw_dial();
    GRect area = CHANGING_AREA;
    if (!s_dial) {
        s_dial = malloc(area.size.w / 2 * area.size.h);
    }
    if (s_dial) {
        pencil_save(area, s_dial);
    }
}

void analog_stop(void) {
    free(s_dial);
    s_dial = NULL;
}

void analog_show_details(FaceDetails show) {
    s_changed |= memcmp(&show, &s_show, sizeof(show)) != 0;
    s_show = show;
}

void analog_set_health(int steps, int heart_rate) {
    s_changed |= steps != s_steps || heart_rate != s_heart_rate;
    s_steps = steps;
    s_heart_rate = heart_rate;
}

void analog_set_temperature(int degrees) {
    s_changed |= degrees != s_temperature;
    s_temperature = degrees;
}

void analog_set_battery(int percent) {
    s_changed |= percent != s_battery;
    s_battery = percent;
}

void analog_set_time(const struct tm *time) {
    int minute = (time->tm_yday * 24 + time->tm_hour) * 60 + time->tm_min;
    if (minute == s_minute && !s_changed) {
        return;
    }
    s_minute = minute;
    s_changed = false;
    if (s_dial) {
        pencil_restore(CHANGING_AREA, s_dial);
    } else {
        draw_dial();
    }
    Texts texts;
    write_texts(time, &texts);
    draw_details(&texts, minute);

    Hand hour = hour_hand(minute), other = minute_hand(minute);
    clear_paper(&hour);
    clear_paper(&other);
    draw_shadow(&hour);
    draw_shadow(&other);
    draw_hand(&hour);
    draw_hand(&other);
    draw_ring(HUB, 20, true);
    draw_ring(HUB / 2, 17, false);
}

#include "pencil.h"
#include "handwriting.h"

// Darker pixels have higher levels: paper, light gray, dark gray, black
#define LEVELS 3
#define ONE 1024    // Fixed point for ink amounts

static GBitmap *s_paper;
// The paper is the first one. Used by the bitmap, so a new color shows at the next draw.
static GColor s_palette[16];
// Where the light, medium and dark shade of each pencil are in it
static const uint8_t PLACES_OF[PENCIL_COUNT][LEVELS] = {
    [PENCIL_MAIN] = { 1, 2, 3 },
    [PENCIL_BATTERY] = { 4, 5, 5 },
    [PENCIL_HEART] = { 6, 7, 7 },
    [PENCIL_STEPS] = { 8, 9, 9 },
    [PENCIL_HEART_RATE] = { 10, 11, 11 },
    [PENCIL_TEMPERATURE] = { 12, 13, 14 },
    [PENCIL_SHADOW] = { 15, 15, 15 }
};
static const uint8_t LEVEL_OF[16] = { 0, 1, 2, 3, 1, 3, 1, 3, 1, 3, 1, 3, 1, 2, 3, 1 };
static bool s_is_like_main[PENCIL_COUNT];
static GSize s_size;

// How much ink each grain height needs to reach each level
static int16_t s_ink_needed[16][LEVELS];

bool pencil_init(GSize size) {
    s_size = size;
    s_paper = gbitmap_create_blank_with_palette(size, GBitmapFormat4BitPalette, s_palette, false);
    if (!s_paper) {
        return false;
    }
    pencil_erase(GRect(0, 0, size.w, size.h));

    static const int16_t LEVEL_INK[LEVELS] = { 160, 368, 576 };
    // (grain / 16) ^ 1.6 * 0.43, the high spots of the paper take less graphite
    static const int16_t GRAIN_INK[16] = { 2, 10, 23, 39, 58, 79, 104, 130, 159, 190, 223, 258, 295, 334, 375, 417 };
    for (int g = 0; g < 16; g++) {
        for (int l = 0; l < LEVELS; l++) {
            s_ink_needed[g][l] = LEVEL_INK[l] + GRAIN_INK[g];
        }
    }
    return true;
}

void pencil_deinit(void) {
    if (s_paper) {
        gbitmap_destroy(s_paper);
        s_paper = NULL;
    }
}

void pencil_set_paper(GColor paper) {
    s_palette[0] = paper;
}

void pencil_set_colors(PencilId pencil, const PencilColors *colors) {
    s_is_like_main[pencil] = !colors;
    for (int l = 0; colors && l < LEVELS; l++) {
        s_palette[PLACES_OF[pencil][l]] = colors->shades[l];
    }
}

static const uint8_t *places_of(PencilId pencil) {
    return PLACES_OF[s_is_like_main[pencil] ? PENCIL_MAIN : pencil];
}

void pencil_draw_paper(GContext *ctx, GPoint origin) {
    if (s_paper) {
        graphics_context_set_compositing_mode(ctx, GCompOpAssign);
        graphics_draw_bitmap_in_rect(ctx, s_paper, GRect(origin.x, origin.y, s_size.w, s_size.h));
    }
}

void pencil_erase(GRect area) {
    if (!s_paper) {
        return;
    }
    grect_clip(&area, &GRect(0, 0, s_size.w, s_size.h));
    if (area.size.w <= 0 || area.size.h <= 0) {
        return;
    }
    int stride = gbitmap_get_bytes_per_row(s_paper);
    uint8_t *data = gbitmap_get_data(s_paper);
    // Two pixels in a byte
    for (int y = area.origin.y; y < area.origin.y + area.size.h; y++) {
        memset(data + y * stride + area.origin.x / 2, 0, area.size.w / 2);
    }
}

static void set_pixel(int x, int y, int color) {
    if (x < 0 || y < 0 || x >= s_size.w || y >= s_size.h) {
        return;
    }
    uint8_t *byte = gbitmap_get_data(s_paper) + y * gbitmap_get_bytes_per_row(s_paper) + x / 2;
    int shift = x & 1 ? 0 : 4;
    *byte = (*byte & ~(15 << shift)) | (color << shift);
}

static bool is_empty(int x, int y) {
    return x < 0 || y < 0 || x >= s_size.w || y >= s_size.h ||
        !(gbitmap_get_data(s_paper)[y * gbitmap_get_bytes_per_row(s_paper) + x / 2] >> (x & 1 ? 0 : 4) & 15);
}

void pencil_save(GRect area, uint8_t *copy) {
    if (!s_paper) {
        return;
    }
    int stride = gbitmap_get_bytes_per_row(s_paper);
    for (int y = 0; y < area.size.h; y++) {
        memcpy(copy + y * area.size.w / 2, gbitmap_get_data(s_paper) + (area.origin.y + y) * stride + area.origin.x / 2, area.size.w / 2);
    }
}

void pencil_restore(GRect area, const uint8_t *copy) {
    if (!s_paper) {
        return;
    }
    int stride = gbitmap_get_bytes_per_row(s_paper);
    for (int y = 0; y < area.size.h; y++) {
        memcpy(gbitmap_get_data(s_paper) + (area.origin.y + y) * stride + area.origin.x / 2, copy + y * area.size.w / 2, area.size.w / 2);
    }
}

void pencil_fill(const GPoint *points, int num_points, PencilId pencil, int level, bool is_shadow) {
    if (!s_paper) {
        return;
    }
    int top = points[0].y, bottom = points[0].y;
    for (int i = 1; i < num_points; i++) {
        top = points[i].y < top ? points[i].y : top;
        bottom = points[i].y > bottom ? points[i].y : bottom;
    }
    int color = level ? places_of(pencil)[level - 1] : 0;
    for (int y = top / PENCIL_UNIT; y <= bottom / PENCIL_UNIT; y++) {
        // Each row is filled as one piece, so a hole or a deep bay in the shape would be filled too
        int at = y * PENCIL_UNIT, left = INT16_MAX, right = INT16_MIN;
        for (int i = 0; i < num_points; i++) {
            GPoint a = points[i], b = points[(i + 1) % num_points];
            if ((a.y > at) != (b.y > at)) {
                int x = a.x + (b.x - a.x) * (at - a.y) / (b.y - a.y);
                left = x < left ? x : left;
                right = x > right ? x : right;
            }
        }
        for (int x = (left + PENCIL_UNIT - 1) / PENCIL_UNIT; x * PENCIL_UNIT <= right; x++) {
            if (!is_shadow || is_empty(x, y)) {
                set_pixel(x, y, color);
            }
        }
    }
}

void pencil_draw_pixels(GRect area, const uint8_t *pixels) {
    if (!s_paper) {
        return;
    }
    int stride = (area.size.w + 3) / 4;
    for (int y = 0; y < area.size.h; y++) {
        for (int x = 0; x < area.size.w; x++) {
            int level = pixels[y * stride + x / 4] >> (6 - x % 4 * 2) & 3;
            if (level) {
                set_pixel(area.origin.x + x, area.origin.y + y, PLACES_OF[PENCIL_MAIN][level - 1]);
            }
        }
    }
}

static int32_t square_root(int32_t value) {
    int32_t root = 0;
    for (int32_t bit = 1 << 15; bit; bit >>= 1) {
        int32_t next = root + bit;
        if (next <= value / next) {
            root = next;
        }
    }
    return root;
}

int32_t pencil_distance(GPoint from, GPoint to) {
    int32_t dx = to.x - from.x, dy = to.y - from.y;
    return square_root(dx * dx + dy * dy);
}

// One round touch of the pencil. Ink fades out over the last 1.8 px of the edge,
// and the paper grain decides how dark each pixel gets.
static void touch(PencilId pencil, int cx, int cy, int half_width, int pressure) {
    const uint8_t *places = places_of(pencil);
    int32_t limits[16][LEVELS];
    const int reach = half_width + 13;
    // 29 / pressure, rounded up. With 20 bits the result is the same as a real division.
    const int32_t edge_per_ink = ((29 << 20) + pressure - 1) / pressure;
    for (int g = 0; g < 16; g++) {
        for (int l = 0; l < LEVELS; l++) {
            int r = reach - ((s_ink_needed[g][l] * edge_per_ink) >> 20);
            limits[g][l] = (s_ink_needed[g][l] <= pressure && r > 0) ? r * r : -1;
        }
    }

    int left = (cx - reach) / PENCIL_UNIT, right = (cx + reach) / PENCIL_UNIT + 1;
    int top = (cy - reach) / PENCIL_UNIT, bottom = (cy + reach) / PENCIL_UNIT + 1;
    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right >= s_size.w ? s_size.w - 1 : right;
    bottom = bottom >= s_size.h ? s_size.h - 1 : bottom;

    uint8_t *data = gbitmap_get_data(s_paper);
    int stride = gbitmap_get_bytes_per_row(s_paper);
    for (int y = top; y <= bottom; y++) {
        int dy = y * PENCIL_UNIT - cy;
        uint8_t *row = data + y * stride;
        const uint8_t *grain = GRAIN + (y & (GRAIN_SIZE - 1)) * GRAIN_SIZE;
        for (int x = left; x <= right; x++) {
            int dx = x * PENCIL_UNIT - cx;
            int32_t d = dx * dx + dy * dy;
            const int32_t *limit = limits[grain[x & (GRAIN_SIZE - 1)]];
            int level = d <= limit[2] ? 3 : d <= limit[1] ? 2 : d <= limit[0] ? 1 : 0;
            int shift = x & 1 ? 0 : 4;
            // A pixel is a place in the palette, and only gets darker
            if (level > LEVEL_OF[(row[x >> 1] >> shift) & 15]) {
                row[x >> 1] = (row[x >> 1] & ~(15 << shift)) | (places[level - 1] << shift);
            }
        }
    }
}

void pencil_line_segment(PencilLine *line, GPoint from, GPoint to) {
    if (!s_paper) {
        return;
    }
    int32_t length = pencil_distance(from, to);
    int steps = length / PENCIL_UNIT + 1;
    for (int i = 0; i <= steps; i++) {
        int32_t at = line->position + length * i / steps;
        // The pressure rises and falls along the stroke, and is lighter at the ends
        int32_t wave = sin_lookup((at * 6 / 10 * (TRIG_MAX_ANGLE / 1024) + line->phase) % TRIG_MAX_ANGLE);
        int pressure = ONE * 86 / 100 + ONE * 14 / 100 * wave / TRIG_MAX_RATIO;
        int32_t end = at < line->length - at ? at : line->length - at;
        int taper = ONE * 65 / 100 + (end > 0 ? end : 0) * ONE / PENCIL_TAPER;
        taper = taper > ONE ? ONE : taper;
        touch(line->pencil, from.x + (to.x - from.x) * i / steps, from.y + (to.y - from.y) * i / steps,
              line->half_width * pressure / ONE * taper / ONE, pressure);
    }
    line->position += length;
}

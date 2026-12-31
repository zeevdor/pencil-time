#include <pebble.h>
#include "face.h"
#include "pencil.h"

#define PERSIST_COLORS 1
#define PERSIST_TIME_FORMAT 2
#define PERSIST_ICON_POSITION 3

// The values must match the options in src/pkjs/config.js
typedef enum {
    TIME_FORMAT_WATCH,      // Same as the watch's own setting
    TIME_FORMAT_12H,
    TIME_FORMAT_24H,
    TIME_FORMAT_COUNT
} TimeFormat;

typedef enum {
    ICON_POSITION_RIGHT,
    ICON_POSITION_LEFT
} IconPosition;

#define LOW_BATTERY 20     // From here down the battery is red

typedef struct {
    PencilColors pencil;
    bool is_dark;
} ColorChoice;

// The order must match the options in src/pkjs/config.js
static const ColorChoice COLORS[] = {
    // Black on white
    { { { { GColorWhiteARGB8 }, { GColorLightGrayARGB8 }, { GColorDarkGrayARGB8 }, { GColorBlackARGB8 } } }, false },
    // Blue on white
    { { { { GColorWhiteARGB8 }, { GColorBabyBlueEyesARGB8 }, { GColorLibertyARGB8 }, { GColorDukeBlueARGB8 } } }, false },
    // Red on white
    { { { { GColorWhiteARGB8 }, { GColorMelonARGB8 }, { GColorSunsetOrangeARGB8 }, { GColorDarkCandyAppleRedARGB8 } } }, false },
    // Green on white
    { { { { GColorWhiteARGB8 }, { GColorMintGreenARGB8 }, { GColorMayGreenARGB8 }, { GColorDarkGreenARGB8 } } }, false },
    // Black on light yellow
    { { { { GColorPastelYellowARGB8 }, { GColorBrassARGB8 }, { GColorArmyGreenARGB8 }, { GColorBlackARGB8 } } }, false },
    // Dark blue on light yellow
    { { { { GColorPastelYellowARGB8 }, { GColorLibertyARGB8 }, { GColorDukeBlueARGB8 }, { GColorOxfordBlueARGB8 } } }, false },
    // White on black
    { { { { GColorBlackARGB8 }, { GColorDarkGrayARGB8 }, { GColorLightGrayARGB8 }, { GColorWhiteARGB8 } } }, true },
    // White on dark blue
    { { { { GColorOxfordBlueARGB8 }, { GColorLibertyARGB8 }, { GColorBabyBlueEyesARGB8 }, { GColorWhiteARGB8 } } }, true }
};

// The battery's shading. The first shade is never drawn, it is the paper.
static const PencilColors GREEN_ON_LIGHT = { { { GColorWhiteARGB8 }, { GColorMayGreenARGB8 }, { GColorIslamicGreenARGB8 }, { GColorIslamicGreenARGB8 } } };
static const PencilColors RED_ON_LIGHT = { { { GColorWhiteARGB8 }, { GColorSunsetOrangeARGB8 }, { GColorRedARGB8 }, { GColorRedARGB8 } } };
static const PencilColors GREEN_ON_DARK = { { { GColorBlackARGB8 }, { GColorIslamicGreenARGB8 }, { GColorGreenARGB8 }, { GColorGreenARGB8 } } };
static const PencilColors RED_ON_DARK = { { { GColorBlackARGB8 }, { GColorRedARGB8 }, { GColorSunsetOrangeARGB8 }, { GColorSunsetOrangeARGB8 } } };

static Window *s_window;
static Layer *s_layer;
static int s_colors;
static bool s_battery_low;
static int s_time_format;
static int s_icon_position;

static void redraw(void) {
    if (s_layer) {
        layer_mark_dirty(s_layer);
    }
}

// --- COLORS ---
static void apply_colors(void) {
    const ColorChoice *choice = &COLORS[s_colors];
    pencil_set_colors(PENCIL_MAIN, &choice->pencil);
    if (s_battery_low) {
        pencil_set_colors(PENCIL_BATTERY, choice->is_dark ? &RED_ON_DARK : &RED_ON_LIGHT);
    } else {
        pencil_set_colors(PENCIL_BATTERY, choice->is_dark ? &GREEN_ON_DARK : &GREEN_ON_LIGHT);
    }
    window_set_background_color(s_window, choice->pencil.shades[0]);
    redraw();
}

// An unknown choice becomes the first one
static void set_colors(int index) {
    s_colors = index >= 0 && index < (int)ARRAY_LENGTH(COLORS) ? index : 0;
    apply_colors();
}

// --- EVENTS ---
static void update_health(void) {
    time_t now = time(NULL);
    // Not from the start of today, because just after midnight that would be an empty period
    HealthServiceAccessibilityMask mask = health_service_metric_accessible(HealthMetricStepCount, now - SECONDS_PER_HOUR, now);
    bool available = mask & HealthServiceAccessibilityMaskAvailable;
    int steps = available ? (int)health_service_sum_today(HealthMetricStepCount) : -1;
    int heart_rate = 0;
#if defined(PBL_PLATFORM_EMERY)
    // The watch's own latest reading, at most 15 minutes old. Asks for no extra measurements.
    heart_rate = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
#endif
    face_set_health(steps, heart_rate);
}

static void tick_handler(struct tm *time, TimeUnits units_changed) {
    face_set_24h(s_time_format == TIME_FORMAT_WATCH ? clock_is_24h_style() : s_time_format == TIME_FORMAT_24H);
    update_health();
    face_set_date(time);
    face_set_time(time);
    redraw();
}

static void show_now(void) {
    time_t now = time(NULL);
    tick_handler(localtime(&now), MINUTE_UNIT);
}

static void battery_handler(BatteryChargeState state) {
    face_set_battery(state.charge_percent);
    s_battery_low = state.charge_percent <= LOW_BATTERY;
    apply_colors();
}

// --- SETTINGS ---
// An unknown choice becomes the first one
static void set_time_format(int format) {
    s_time_format = format >= 0 && format < TIME_FORMAT_COUNT ? format : TIME_FORMAT_WATCH;
}

// The settings page sends each choice as text
static int read_choice(const Tuple *tuple) {
    return tuple->type == TUPLE_CSTRING ? atoi(tuple->value->cstring) : tuple->value->int32;
}

// An unknown choice becomes the first one
static void set_icon_position(int position) {
    s_icon_position = position == ICON_POSITION_LEFT ? ICON_POSITION_LEFT : ICON_POSITION_RIGHT;
    face_set_icons_left(s_icon_position == ICON_POSITION_LEFT);
    redraw();
}

static void settings_received(DictionaryIterator *message, void *context) {
    Tuple *colors = dict_find(message, MESSAGE_KEY_COLORS);
    if (colors) {
        set_colors(read_choice(colors));
        persist_write_int(PERSIST_COLORS, s_colors);
    }
    Tuple *time_format = dict_find(message, MESSAGE_KEY_TIME_FORMAT);
    if (time_format) {
        set_time_format(read_choice(time_format));
        persist_write_int(PERSIST_TIME_FORMAT, s_time_format);
        show_now();
    }
    Tuple *icon_position = dict_find(message, MESSAGE_KEY_ICON_POSITION);
    if (icon_position) {
        set_icon_position(read_choice(icon_position));
        persist_write_int(PERSIST_ICON_POSITION, s_icon_position);
    }
}

static void draw_layer(Layer *layer, GContext *ctx) {
    pencil_draw_paper(ctx, GPointZero);
}

// --- APP LIFECYCLE ---
static void window_load(Window *window) {
    Layer *root = window_get_root_layer(window);
    GRect bounds = layer_get_bounds(root);
    if (!pencil_init(bounds.size)) {
        APP_LOG(APP_LOG_LEVEL_ERROR, "Not enough memory for the drawing");
        return;
    }
    s_layer = layer_create(bounds);
    layer_set_update_proc(s_layer, draw_layer);
    layer_add_child(root, s_layer);

    set_colors(persist_read_int(PERSIST_COLORS));   // 0 if nothing is saved
    battery_handler(battery_state_service_peek());
    set_time_format(persist_read_int(PERSIST_TIME_FORMAT));
    set_icon_position(persist_read_int(PERSIST_ICON_POSITION));
    show_now();
    tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
    battery_state_service_subscribe(battery_handler);
}

static void window_unload(Window *window) {
    tick_timer_service_unsubscribe();
    battery_state_service_unsubscribe();
    if (s_layer) {
        layer_destroy(s_layer);
        s_layer = NULL;
    }
    pencil_deinit();
}

int main(void) {
    s_window = window_create();
    if (!s_window) {
        return 1;
    }
    window_set_window_handlers(s_window, (WindowHandlers) { .load = window_load, .unload = window_unload });

    app_message_register_inbox_received(settings_received);
    app_message_open(128, 0);   // Three short settings from the phone, nothing is sent back

    window_stack_push(s_window, true);

    app_event_loop();
    window_destroy(s_window);
    return 0;
}

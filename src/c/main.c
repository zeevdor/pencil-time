#include <pebble.h>
#include "face.h"
#include "pencil.h"

#define PERSIST_COLORS 1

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

static void settings_received(DictionaryIterator *message, void *context) {
    Tuple *colors = dict_find(message, MESSAGE_KEY_COLORS);
    if (!colors) {
        return;
    }
    // The settings page sends the choice as text
    int index = colors->type == TUPLE_CSTRING ? atoi(colors->value->cstring) : colors->value->int32;
    set_colors(index);
    persist_write_int(PERSIST_COLORS, s_colors);
}

// --- EVENTS ---
static void update_steps(void) {
    time_t now = time(NULL);
    HealthServiceAccessibilityMask mask = health_service_metric_accessible(HealthMetricStepCount, time_start_of_today(), now);
    bool available = mask & HealthServiceAccessibilityMaskAvailable;
    face_set_steps(available ? (int)health_service_sum_today(HealthMetricStepCount) : -1);
}

static void tick_handler(struct tm *time, TimeUnits units_changed) {
    update_steps();
    face_set_date(time);
    face_set_time(time);
    redraw();
}

static void battery_handler(BatteryChargeState state) {
    face_set_battery(state.charge_percent);
    s_battery_low = state.charge_percent <= LOW_BATTERY;
    apply_colors();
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
    time_t now = time(NULL);
    tick_handler(localtime(&now), MINUTE_UNIT);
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
    app_message_open(128, 0);   // One short setting from the phone, nothing is sent back

    window_stack_push(s_window, true);

    app_event_loop();
    window_destroy(s_window);
    return 0;
}

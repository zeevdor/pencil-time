#include <pebble.h>
#include "colors.h"
#include "face.h"
#include "pencil.h"

#define PERSIST_COLORS 1
#define PERSIST_TIME_FORMAT 2
#define PERSIST_ICON_POSITION 3
#define PERSIST_SHOW_WEATHER 4
#define PERSIST_WEATHER 5
#define PERSIST_SINGLE_COLOR 6
#define PERSIST_SHOW_STEPS 7
#define PERSIST_SHOW_HEART_RATE 8
#define PERSIST_SHOW_BATTERY 9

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

#define WEATHER_MAX_AGE (3 * SECONDS_PER_HOUR)     // The phone sends it at least once an hour

#define LOW_BATTERY 20     // From here down the battery is red

static Window *s_window;
static Layer *s_layer;
static int s_colors;
static bool s_single_color;     // Only the battery keeps its own colors
static bool s_battery_low;
static int s_time_format;
static int s_icon_position;

typedef struct {
    int32_t degrees;
    bool is_fahrenheit;
    int8_t weather;
    time_t received;    // 0 if there is none
} WeatherReport;
static WeatherReport s_weather;

static FaceDetails s_show;

static void redraw(void) {
    if (s_layer) {
        layer_mark_dirty(s_layer);
    }
}

static bool has_current_weather(void) {
    // Not from the future either, in case the watch's time was changed
    int age = time(NULL) - s_weather.received;
    return age >= 0 && age < WEATHER_MAX_AGE;
}

// --- COLORS ---
static void apply_colors(void) {
    const ColorChoice *choice = &COLORS[s_colors];
    const PencilColors *temperature = NULL, *heart = NULL, *steps = NULL;     // NULL is the same as the rest
    if (!s_single_color) {
        if (has_current_weather()) {
            temperature = temperature_colors(s_weather.degrees, s_weather.is_fahrenheit, choice->is_dark);
        }
        heart = choice->heart;
        steps = steps_colors(choice->is_dark);
    }
    pencil_set_paper(choice->paper);
    pencil_set_colors(PENCIL_MAIN, &choice->pencil);
    pencil_set_colors(PENCIL_BATTERY, battery_colors(s_battery_low, choice->is_dark));
    pencil_set_colors(PENCIL_TEMPERATURE, temperature ? temperature : &choice->pencil);
    pencil_set_colors(PENCIL_HEART, heart ? heart : &choice->pencil);
    pencil_set_colors(PENCIL_STEPS, steps ? steps : &choice->pencil);
    window_set_background_color(s_window, choice->paper);
    redraw();
}

// An unknown choice becomes the first one
static void set_colors(int index) {
    s_colors = index >= 0 && index < COLORS_COUNT ? index : 0;
    apply_colors();
}

// --- EVENTS ---
// Reads only what is shown
static void update_health(void) {
    int steps = -1, heart_rate = 0;
    if (s_show.steps) {
        time_t now = time(NULL);
        // Not from the start of today, because just after midnight that would be an empty period
        HealthServiceAccessibilityMask mask = health_service_metric_accessible(HealthMetricStepCount, now - SECONDS_PER_HOUR, now);
        if (mask & HealthServiceAccessibilityMaskAvailable) {
            steps = (int)health_service_sum_today(HealthMetricStepCount);
        }
    }
    if (s_show.heart_rate) {
        // The watch's own latest reading, at most 15 minutes old. Asks for no extra measurements.
        heart_rate = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
    }
    face_set_health(steps, heart_rate);
}

static void update_weather(void) {
    face_set_weather(has_current_weather() ? (int)s_weather.degrees : NO_TEMPERATURE, s_weather.is_fahrenheit ? 'F' : 'C',
                     s_weather.weather);
    apply_colors();     // The temperature's color depends on it
}

static void tick_handler(struct tm *time, TimeUnits units_changed) {
    face_set_24h(s_time_format == TIME_FORMAT_WATCH ? clock_is_24h_style() : s_time_format == TIME_FORMAT_24H);
    face_show_details(s_show);
    update_health();
    if (s_show.weather) {
        update_weather();
    }
    face_draw_details();
    face_set_date(time);
    face_set_time(time);
    redraw();
}

static void show_now(void) {
    time_t now = time(NULL);
    tick_handler(localtime(&now), MINUTE_UNIT);
}

static void update_battery(BatteryChargeState state) {
    face_set_battery(state.charge_percent);
    s_battery_low = state.charge_percent <= LOW_BATTERY;
    apply_colors();
}

static void battery_handler(BatteryChargeState state) {
    update_battery(state);
    show_now();
}

// Follows the battery only while it is shown. Call show_now after it.
static void watch_battery(void) {
    battery_state_service_unsubscribe();
    if (s_show.battery) {
        update_battery(battery_state_service_peek());
        battery_state_service_subscribe(battery_handler);
    }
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
}

// Reads and saves an on/off setting. Returns false if it is not in the message.
static bool read_switch(DictionaryIterator *message, uint32_t key, uint32_t persist_key, bool *is_on) {
    Tuple *tuple = dict_find(message, key);
    if (tuple) {
        *is_on = read_choice(tuple) != 0;
        persist_write_bool(persist_key, *is_on);
    }
    return tuple != NULL;
}

static bool saved_switch(uint32_t persist_key, bool default_value) {
    return persist_exists(persist_key) ? persist_read_bool(persist_key) : default_value;
}

// Settings and weather
static void message_received(DictionaryIterator *message, void *context) {
    bool needs_show = false;    // The settings page sends all of them together, so draw once at the end
    Tuple *colors = dict_find(message, MESSAGE_KEY_COLORS);
    if (colors) {
        set_colors(read_choice(colors));
        persist_write_int(PERSIST_COLORS, s_colors);
    }
    if (read_switch(message, MESSAGE_KEY_SINGLE_COLOR, PERSIST_SINGLE_COLOR, &s_single_color)) {
        apply_colors();
    }
    Tuple *time_format = dict_find(message, MESSAGE_KEY_TIME_FORMAT);
    if (time_format) {
        set_time_format(read_choice(time_format));
        persist_write_int(PERSIST_TIME_FORMAT, s_time_format);
        needs_show = true;
    }
    Tuple *icon_position = dict_find(message, MESSAGE_KEY_ICON_POSITION);
    if (icon_position) {
        set_icon_position(read_choice(icon_position));
        persist_write_int(PERSIST_ICON_POSITION, s_icon_position);
        needs_show = true;
    }
    // All of them have to run
    bool is_changed = read_switch(message, MESSAGE_KEY_SHOW_STEPS, PERSIST_SHOW_STEPS, &s_show.steps);
#if defined(PBL_PLATFORM_EMERY)
    is_changed |= read_switch(message, MESSAGE_KEY_SHOW_HEART_RATE, PERSIST_SHOW_HEART_RATE, &s_show.heart_rate);
#endif
    is_changed |= read_switch(message, MESSAGE_KEY_SHOW_BATTERY, PERSIST_SHOW_BATTERY, &s_show.battery);
    is_changed |= read_switch(message, MESSAGE_KEY_SHOW_WEATHER, PERSIST_SHOW_WEATHER, &s_show.weather);
    if (is_changed) {
        watch_battery();
        needs_show = true;
    }
    Tuple *temperature = dict_find(message, MESSAGE_KEY_TEMPERATURE);
    Tuple *is_fahrenheit = dict_find(message, MESSAGE_KEY_TEMPERATURE_IS_FAHRENHEIT);
    if (temperature && is_fahrenheit) {
        // Any other change is shown at the next minute, together with the time
        bool is_urgent = !has_current_weather() || s_weather.is_fahrenheit != (read_choice(is_fahrenheit) != 0);
        Tuple *weather = dict_find(message, MESSAGE_KEY_WEATHER);
        int number = weather ? read_choice(weather) : WEATHER_UNKNOWN;
        s_weather = (WeatherReport) { read_choice(temperature), read_choice(is_fahrenheit) != 0,
            number > 0 && number < WEATHER_COUNT ? number : WEATHER_UNKNOWN, time(NULL) };
        persist_write_data(PERSIST_WEATHER, &s_weather, sizeof(s_weather));
        needs_show |= is_urgent && s_show.weather;
    }
    if (needs_show) {
        show_now();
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

    s_single_color = saved_switch(PERSIST_SINGLE_COLOR, false);
    set_colors(persist_read_int(PERSIST_COLORS));   // 0 if nothing is saved
    set_time_format(persist_read_int(PERSIST_TIME_FORMAT));
    set_icon_position(persist_read_int(PERSIST_ICON_POSITION));
    s_show = (FaceDetails) {
        .steps = saved_switch(PERSIST_SHOW_STEPS, true),
#if defined(PBL_PLATFORM_EMERY)
        .heart_rate = saved_switch(PERSIST_SHOW_HEART_RATE, true),
#endif
        .battery = saved_switch(PERSIST_SHOW_BATTERY, true),
        .weather = saved_switch(PERSIST_SHOW_WEATHER, false)
    };
    persist_read_data(PERSIST_WEATHER, &s_weather, sizeof(s_weather));    // Stays empty if nothing is saved
    watch_battery();
    show_now();
    tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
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

    app_message_register_inbox_received(message_received);
    app_message_open(256, 0);   // A few short values from the phone, nothing is sent back

    window_stack_push(s_window, true);

    app_event_loop();
    window_destroy(s_window);
    return 0;
}

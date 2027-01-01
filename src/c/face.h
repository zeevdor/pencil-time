#pragma once
#include <pebble.h>

// The digital face. Call this before it is shown instead of the analog one, it erases everything.
void face_start(void);

// Each part is redrawn only if it changed.
// Set the format first, then what is shown and its values in any order. Then draw the details,
// and set the date and the time last.
void face_set_24h(bool is_24h);
// The order must match WEATHER in src/pkjs/weather.js
typedef enum {
    WEATHER_UNKNOWN,
    WEATHER_SUN,
    WEATHER_MOON,       // A clear sky at night
    WEATHER_PARTLY_CLOUDY,
    WEATHER_CLOUDY,
    WEATHER_LIGHT_RAIN,
    WEATHER_HEAVY_RAIN,
    WEATHER_LIGHT_SNOW,
    WEATHER_HEAVY_SNOW,
    WEATHER_RAIN_AND_SNOW,
    WEATHER_COUNT
} Weather;

// Only the Round 2 shows the weather as an icon.
// What is not shown leaves no hole, the rest is moved. Nothing is shown at first.
typedef struct {
    bool steps;
    bool heart_rate;    // The Round 2 has no sensor for it
    bool battery;
    bool weather;
} FaceDetails;
void face_show_details(FaceDetails show);

#define NO_TEMPERATURE -1000    // Draws --
// The unit is C or F
void face_set_weather(int degrees, char unit, Weather weather);
// The icons are on the right of their numbers unless this is set
void face_set_icons_left(bool icons_left);
void face_set_date(const struct tm *time);
// Steps are below 0 when Health has no data, the heart rate is 0 when there is no recent one.
// Only the Pebble Time 2 shows the heart rate, the Round 2 has no sensor for it.
void face_set_health(int steps, int heart_rate);
void face_set_battery(int percent);
// Draws the steps, heart rate, battery and weather together, if any of them changed
void face_draw_details(void);

typedef enum {
    DRAW_AT_ONCE,
    WRITE_CHANGED,      // Only the digits that changed
    WRITE_ALL
} TimeDrawing;
// If digits have to be written, call face_write_more every FRAME_TIME until it returns false.
// The shoe prints walk meanwhile.
#define FRAME_TIME 70   // In milliseconds
void face_set_time(const struct tm *time, TimeDrawing drawing);
bool face_write_more(void);

#pragma once
#include <pebble.h>

// Each part is redrawn only if it changed.
// Set the format first. A change redraws the steps and the battery, set the date and the time after it.
void face_set_24h(bool is_24h);
// The icons are on the right of their numbers unless this is set
void face_set_icons_left(bool icons_left);
void face_set_date(const struct tm *time);
// Steps are below 0 when Health has no data, the heart rate is 0 when there is no recent one.
// Only the Pebble Time 2 shows the heart rate, the Round 2 has no sensor for it.
void face_set_health(int steps, int heart_rate);
void face_set_battery(int percent);
void face_set_time(const struct tm *time);

#pragma once
#include <pebble.h>

// Each part is redrawn only if it changed.
// Set the format before the time. AM or PM shows in 12 hour format.
void face_set_24h(bool is_24h);
void face_set_date(const struct tm *time);
void face_set_steps(int steps);     // Below 0 when Health has no data
void face_set_battery(int percent);
void face_set_time(const struct tm *time);

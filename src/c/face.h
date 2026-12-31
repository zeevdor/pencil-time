#pragma once
#include <pebble.h>

// Each part is redrawn only if it changed.
void face_set_date(const struct tm *time);
void face_set_steps(int steps);     // Below 0 when Health has no data
void face_set_battery(int percent);
void face_set_time(const struct tm *time);

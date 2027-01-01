#pragma once
#include <pebble.h>
#include "face.h"

// The analog face. It always shows the date. The Round 2 has room for the steps and the
// temperature too, the Pebble Time 2 for all details.
// Call analog_start before it is shown instead of the digital one, it erases everything.
void analog_start(void);
void analog_stop(void);         // Frees its memory

// The same values as for the digital face
void analog_show_details(FaceDetails show);
void analog_set_health(int steps, int heart_rate);
void analog_set_temperature(int degrees);
void analog_set_battery(int percent);
// Set the rest first. Draws everything if something changed.
void analog_set_time(const struct tm *time);

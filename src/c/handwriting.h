// Made by tools/make_handwriting.py from two open handwriting sets, both CC BY 4.0.
// Digits: writer 36 of "Pen-Based Recognition of Handwritten Digits", E. Alpaydin and F. Alimoglu.
// Letters: writer 35 of "UJI Pen Characters (Version 2)", F. Prat, M. J. Castro, D. Llorens, A. Marzal and J. M. Vilar.
// Changes: strokes scaled, smoothed and reduced to fewer points.
#pragma once
#include <pebble.h>

// y is 0 on the baseline and -400 at the top of digits and capitals
#define GLYPH_HEIGHT 400
#define DIGIT_VERSIONS 10
#define LETTER_VERSIONS 2
#define GRAIN_SIZE 64      // A power of 2

typedef struct { uint16_t first_point; uint16_t num_points; } Stroke;
typedef struct { uint16_t first_stroke; uint8_t num_strokes; int16_t width; } Glyph;

extern const char LETTERS[];

// 10 versions of each digit from 0 to 9, then 2 of each letter in LETTERS
extern const Glyph GLYPHS[];
extern const Stroke STROKES[];
extern const int16_t POINTS[][2];

// Paper grain from 0 to 15, repeats without a seam
extern const uint8_t GRAIN[GRAIN_SIZE * GRAIN_SIZE];

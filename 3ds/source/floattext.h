// Short words floating up over the top-screen field: a move bonus at its cell, an event's name, the Earthquake.
// Platform-free (host-tested); fieldview.c draws them. A word rises FLOAT_RISE px and fades over FLOAT_LIFE frames.
#ifndef HOLDFAST_FLOATTEXT_H
#define HOLDFAST_FLOATTEXT_H

#include <stdint.h>

#define FLOAT_LIFE 60       // frames from start to gone
#define FLOAT_RISE 16.0f    // pixels risen by then
#define FLOAT_MAX 4         // live at once: the oldest gives way
#define FLOAT_ALPHA 0.85f   // the most opaque a word gets (so a tile under it still reads)

// x: centre of the word; y: where its top is at start. color: 0xRRGGBB. start may be a few frames ahead (nothing shows before it).
typedef struct { char text[24]; float x, y; uint32_t start; uint32_t color; } FloatText;
typedef struct { FloatText t[FLOAT_MAX]; int n; } FloatTexts;

void floattext_clear(FloatTexts *f);
void floattext_push(FloatTexts *f, const char *text, float x, float y, uint32_t color, uint32_t frame);   // at most 4 live; the oldest gives way
void floattext_step(FloatTexts *f, uint32_t frame);   // drops the words that are over (frame - start >= FLOAT_LIFE)
float floattext_alpha(const FloatText *t, uint32_t frame);   // 0 before start and from start + FLOAT_LIFE; FLOAT_ALPHA for the first 36 frames, then fading linearly over the last 24
float floattext_y(const FloatText *t, uint32_t frame);       // y at that frame: rises FLOAT_RISE over the life
int floattext_find(const FloatTexts *f, const char *text);   // index of a live word with this text, or -1

#endif

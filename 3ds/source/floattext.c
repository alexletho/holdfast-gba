#include "floattext.h"
#include <string.h>
#include <stdio.h>

void floattext_clear(FloatTexts *f) { f->n = 0; }

void floattext_push(FloatTexts *f, const char *text, float x, float y, uint32_t color, uint32_t frame) {
    if (f->n >= FLOAT_MAX) {
        memmove(f->t, f->t + 1, (FLOAT_MAX - 1) * sizeof f->t[0]);
        f->n = FLOAT_MAX - 1;
    }
    FloatText *t = &f->t[f->n++];
    snprintf(t->text, sizeof t->text, "%s", text);
    t->x = x; t->y = y; t->start = frame; t->color = color;
}

void floattext_step(FloatTexts *f, uint32_t frame) {
    int k = 0;
    for (int i = 0; i < f->n; i++)
        if (frame < f->t[i].start || frame - f->t[i].start < FLOAT_LIFE) f->t[k++] = f->t[i];
    f->n = k;
}

float floattext_alpha(const FloatText *t, uint32_t frame) {
    if (frame < t->start || frame - t->start >= FLOAT_LIFE) return 0.0f;
    float u = (float)(frame - t->start) / FLOAT_LIFE;
    if (u < 0.6f) return FLOAT_ALPHA;   // holds for 36 frames, then fades out over the last 24
    return FLOAT_ALPHA * (1.0f - u) / 0.4f;
}

float floattext_y(const FloatText *t, uint32_t frame) {
    if (frame <= t->start) return t->y;
    uint32_t d = frame - t->start;
    if (d > FLOAT_LIFE) d = FLOAT_LIFE;
    return t->y - FLOAT_RISE * (float)d / FLOAT_LIFE;
}

int floattext_find(const FloatTexts *f, const char *text) {
    for (int i = 0; i < f->n; i++) if (!strcmp(f->t[i].text, text)) return i;
    return -1;
}

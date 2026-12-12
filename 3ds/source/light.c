#include "light.h"
#include <stddef.h>
#include "game.h"
#include <math.h>

void light_reset(Light *l, bool night) { l->night = night; l->since = 0; l->fixed = 1; }

float light_level(const Light *l, uint32_t frame) {
    if (l->fixed) return l->night ? 1.0f : 0.0f;
    int32_t t = (int32_t)(frame - l->since);
    if (t < 0) t = 0;
    float v;
    if (l->night) v = (float)t / LIGHT_NIGHT_FRAMES;
    else v = 1.0f - (float)t / LIGHT_DAY_FRAMES;
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

void light_set(Light *l, bool night, uint32_t frame) {
    if ((bool)l->night == night && !l->fixed) return;
    if ((bool)l->night == night) { l->fixed = 1; return; }   // (a fixed light already is in that state)
    float v = light_level(l, frame);
    // Start the new curve at the current level: the fade back is not a jump.
    uint32_t t = (uint32_t)lroundf(night ? v * LIGHT_NIGHT_FRAMES : (1.0f - v) * LIGHT_DAY_FRAMES);
    l->night = night; l->since = frame - t; l->fixed = 0;
}

static int lerp_i(int a, int b, float t) { return (int)lroundf((float)a + (float)(b - a) * t); }

uint32_t light_tint(float level) {
    if (level < 0) level = 0; else if (level > 1) level = 1;
    const float knee = 0.35f;
    int r, g, b, a;
    if (level <= knee) { r = 255; g = 150; b = 60; a = lerp_i(0, 70, level / knee); }   // a warm orange coming on
    else {
        float t = (level - knee) / (1.0f - knee);
        r = lerp_i(255, 40, t); g = lerp_i(150, 50, t); b = lerp_i(60, 120, t); a = lerp_i(70, 90, t);   // and into night blue
    }
    return (uint32_t)r | (uint32_t)g << 8 | (uint32_t)b << 16 | (uint32_t)a << 24;
}

float light_glow_alpha(uint32_t frame, uint32_t seed, bool idleFull) {
    if (!idleFull) return 0.6f;
    float ph = (float)(seed * 2654435761u >> 8 & 0xFFFF) * (6.2831853f / 65536.0f);
    float f = (float)(frame % 100000);   // keeps sinf's argument small on a long session
    return 0.6f + 0.12f * sinf(f * 0.045f + ph) + 0.06f * sinf(f * 0.11f + 2.0f * ph);
}

float light_cat_glow_alpha(uint32_t shotFrame, uint32_t frame) {
    if (!shotFrame || frame < shotFrame) return 0.0f;
    uint32_t age = frame - shotFrame;
    if (age >= LIGHT_CAT_GLOW_FRAMES) return 0.0f;
    return 0.7f * (1.0f - (float)age / LIGHT_CAT_GLOW_FRAMES);
}

uint32_t light_family_color(uint8_t kind) {
    static const uint32_t COL[4] = {0xFFE890u, 0xFFB050u, 0xE8D8B0u, 0xB8E8FFu};   // as the shots' (fxfeed.c)
    return COL[kind < 4 ? kind : 0];
}

// The side scenery's lantern (Scenery.swift draws it at x 206, glass about y 78..132 in 275-unit strip coordinates, 0.32 px each).
static const LightSpot LANTERNS[] = {{66.0f, 33.5f, 1}};
const LightSpot *light_lanterns(int *n) { *n = (int)(sizeof LANTERNS / sizeof LANTERNS[0]); return LANTERNS; }

// Where the Festival lanterns hang: two on the left wall (clear of the side lantern at x 66), three over the bookshelf.
static const LightSpot FESTIVAL_LANTERNS[] = {{16.0f, 14.0f, 11}, {40.0f, 10.0f, 12}, {336.0f, 12.0f, 13}, {362.0f, 9.0f, 14}, {388.0f, 13.0f, 15}};
const LightSpot *light_event_lanterns(uint8_t event, int *n) {
    if (event != EVT_FESTIVAL) { *n = 0; return NULL; }
    *n = (int)(sizeof FESTIVAL_LANTERNS / sizeof FESTIVAL_LANTERNS[0]);
    return FESTIVAL_LANTERNS;
}

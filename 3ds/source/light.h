// Day, dusk and night as one number: how dark the room is (0 day ... 1 night), and what the field looks like at that
// level (the tint's colour, the lanterns' and the cats' glows). Platform-free: pure functions of the frame number.
#ifndef HOLDFAST_LIGHT_H
#define HOLDFAST_LIGHT_H

#include <stdbool.h>
#include <stdint.h>

#define LIGHT_NIGHT_FRAMES 90   // dusk -> night: 1.5 s
#define LIGHT_DAY_FRAMES 45     // dawn: 0.75 s
#define LIGHT_CAT_GLOW_FRAMES 20   // a cat that fired this recently glows

// night: the target state; since: the frame it changed (moved back so that a mid-fade switch starts from the current
// level); fixed: set by light_reset, the level is exactly night ? 1 : 0 until the next light_set.
typedef struct { uint8_t night; uint32_t since; uint8_t fixed; } Light;

void  light_reset(Light *l, bool night);                  // no transition to watch (new game, Continue, title): the level is exact from now on
void  light_set(Light *l, bool night, uint32_t frame);    // no-op if already in that state
float light_level(const Light *l, uint32_t frame);        // 0 day ... 1 night, linear: 90 frames to night, 45 to day
// The overlay colour at that level, packed as citro2d's C2D_Color32 does (r | g << 8 | b << 16 | a << 24). Night is the
// milestone 2 tint (40, 50, 120, alpha 90); on the way, dusk passes through a warm orange. Alpha 0 at level 0.
uint32_t light_tint(float level);
#define LIGHT_R(c) ((int)((c) & 0xFF))
#define LIGHT_G(c) ((int)(((c) >> 8) & 0xFF))
#define LIGHT_B(c) ((int)(((c) >> 16) & 0xFF))
#define LIGHT_A(c) ((int)(((c) >> 24) & 0xFF))

// A lantern's glow strength at night, 0..1 (scaled by the light level by the caller). Steady unless idleFull, when it
// flickers slowly; `seed` gives each lantern its own phase.
float light_glow_alpha(uint32_t frame, uint32_t seed, bool idleFull);
// A cat's glow after a shot at `shotFrame` (0: never): fades over LIGHT_CAT_GLOW_FRAMES, 0 outside them.
float light_cat_glow_alpha(uint32_t shotFrame, uint32_t frame);
uint32_t light_family_color(uint8_t kind);   // the glow's colour, 0xRRGGBB, per cat family (Tower, Gun, Archer, Ice)

// The lanterns drawn in the top screen's own pixels: where each hangs (its lit glass) and its flicker seed.
typedef struct { float x, y; uint32_t seed; } LightSpot;
const LightSpot *light_lanterns(int *n);
// The Festival's paper lanterns, hung on the side rooms' walls (fieldview draws the sprites and these glow like the others, at
// night): only while the Festival runs, so a caller adds them to light_lanterns' list for that event. NULL and 0 otherwise.
const LightSpot *light_event_lanterns(uint8_t event, int *n);

#endif

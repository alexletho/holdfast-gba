// Draws the effects layer (fx.h) with citro2d from the fx atlas, romfs:/gfx/fx.t3x.
#ifndef HOLDFAST_FXVIEW_H
#define HOLDFAST_FXVIEW_H

#include <stdint.h>
#include "fx.h"

void fxview_init(void);   // after romfsInit and C2D_Init
void fxview_exit(void);
// Live particles with minPrio <= prio <= maxPrio, offset by (dx, dy): rotated, size s0 -> s1 and alpha a0 -> a1 over their life.
// `add` particles blend additively (the blend is restored after).
void fxview_draw_particles(const Fx *fx, uint32_t frame, float dx, float dy, uint8_t minPrio, uint8_t maxPrio);
// The live flipbooks at their current frame.
void fxview_draw_flips(const Fx *fx, uint32_t frame, float dx, float dy);
// Soft round glows, additive: fxview_glow_begin(), any number of fxview_glow() (centre x, y; size 1 = the glow sprite at half
// its pixels; colour 0xRRGGBB; alpha 0..1), then fxview_glow_end() restores normal blending.
void fxview_glow_begin(void);
void fxview_glow(float x, float y, float scale, uint32_t rgb, float alpha);
void fxview_glow_end(void);
// Event props (the weather's non-particle layers): fog mist, the moon, a banner, a floor crack, a paper lantern. Drawn at the
// centre x, y at `scale` x the half-size art, turned by rot (radians), faded to alpha; mix 0 keeps the art's own colours,
// 1 paints it rgb (0xRRGGBB), between blends the two.
enum { FXV_FOG, FXV_MOON, FXV_BANNER, FXV_CRACK, FXV_LANTERN, FXV_COUNT };
void fxview_prop(int which, float x, float y, float scale, float rot, uint32_t rgb, float alpha, float mix);
// A full top-screen rectangle (flashes, tints): colour 0xRRGGBB, alpha 0..1.
void fxview_overlay(uint32_t color, float alpha);

#endif

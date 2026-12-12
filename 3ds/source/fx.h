// The effects layer's platform-free core: a fixed particle pool with priority give-way, a ring of flipbook
// animations, and screen shake. Everything is a pure function of the frame number and a seed (host-tested).
#ifndef HOLDFAST_FX_H
#define HOLDFAST_FX_H

#include <stdbool.h>
#include <stdint.h>

#define FX_CAP 600    // the particle limit: the one knob for trimming after a console run
#define FX_FLIPS 64
#define FX_FLASH_MAX 0.5f   // the Rat King burst's white flash: its strongest alpha

enum { FXP_SPARK, FXP_DUST, FXP_COIN, FXP_SNOW, FXP_CONFETTI, FXP_RAIN, FXP_FIREFLY, FXP_LEAF, FXP_GLOW, FXP_STAR, FXP_HEART, FXP_RING, FXP_MUZZLE, FXP_COUNT };
enum { FXPRIO_WEATHER, FXPRIO_DECOR, FXPRIO_FLIP, FXPRIO_GLOW };   // gives way first -> last
enum { FXF_POOF, FXF_SPLASH, FXF_MERGE, FXF_CHEST, FXF_DUST, FXF_COUNT };

typedef struct { float x, y, vx, vy, ax, ay, rot, vrot, s0, s1, a0, a1; uint32_t start; uint16_t life; uint8_t kind, prio, add; uint16_t tag; uint32_t color; } Particle;   // tag: the caller's mark (fxfeed: which trigger a day effect is for)
typedef struct { float x, y, scale, rot; uint32_t start; uint8_t kind, frames, frameLen, live; uint32_t tint; uint16_t tag; } Flip;   // tag: the caller's mark (fxfeed: the piece a merge flash is for)
typedef struct { Particle p[FX_CAP]; int n; Flip f[FX_FLIPS]; float shakeAmp; uint32_t shakeStart; uint16_t shakeLen;
               float flashAmp; uint32_t flashStart; uint16_t flashLen;
               int cnt[4]; int cursor; } Fx;   // cnt: live particles per priority; cursor: where the next eviction scan starts

uint32_t fx_hash(uint32_t x);                                    // integer hash for seeds (the same function as puppet.c's)
float fx_rand(uint32_t *seed);                                   // 0..1, advances seed
void fx_reset(Fx *fx);
// A new particle (defaults filled in, start = frame). A full pool gives way: the lowest live priority goes first (about the
// oldest of it), as long as that priority is <= the new one's; NULL only when every live particle outranks the new one.
Particle *fx_spawn(Fx *fx, uint8_t kind, uint8_t prio, uint32_t frame);
void fx_burst(Fx *fx, uint8_t kind, uint8_t prio, int count, float x, float y, float speed, uint32_t seed, uint32_t frame);
// The same burst with its particles' colour, additive flag, gravity and tag set on each slot as it is allocated (a full pool
// reuses slots anywhere in the array, so a caller cannot find them afterwards).
void fx_burst_styled(Fx *fx, uint8_t kind, uint8_t prio, int count, float x, float y, float speed, uint32_t seed, uint32_t frame,
                     uint32_t color, bool add, float ay, uint16_t tag);
// A flipbook: frames/frameLen come from a per-kind table. A full ring replaces its oldest.
Flip *fx_flip(Fx *fx, uint8_t kind, float x, float y, uint32_t frame, uint32_t seed);
int  fx_flip_frame(const Flip *f, uint32_t frame);              // -1 once finished
void fx_step(Fx *fx, uint32_t frame);                            // integrate one frame, drop expired, compact
void fx_shake(Fx *fx, float amp, int frames, uint32_t frame);    // keeps the stronger of current and new; amp clamped to 4
void fx_shake_offset(const Fx *fx, uint32_t frame, float *dx, float *dy);   // decays to 0 over its length

void fx_flash(Fx *fx, float amp, int frames, uint32_t frame);     // a white flash fading linearly to 0; amp clamped to 0.5
float fx_flash_alpha(const Fx *fx, uint32_t frame);                 // its overlay alpha now, 0 when none
// The shake in whole screen pixels (what the field is drawn with): the rounded offset, but a live shake never rounds to
// nothing: it moves the screen 1 px along one axis, so a small shake (the Rat King's step) always shows.
void fx_shake_pixels(const Fx *fx, uint32_t frame, int *dx, int *dy);

#endif

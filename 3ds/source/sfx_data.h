// The GBA's sound-effect note tables (sfx_data.c), shared with the synth.
#ifndef HOLDFAST_SFX_DATA_H
#define HOLDFAST_SFX_DATA_H

#include <stdint.h>
#include "sfx.h"

// One note: pitch (Hz; for noise: (shift << 4) | divider, higher shift = deeper), length in frames,
// volume 0-15, fade speed 0-7 (0 = hold, 1 = fastest), pitch slide in Hz per frame.
typedef struct { uint16_t pitch; uint8_t frames, vol, fade; int8_t slide; } Note;
typedef struct { uint8_t ch; const Note *notes; } Part;
typedef struct { uint8_t prio; Part a, b; uint8_t echo; } Effect;   // echo: delay in frames for an echo of part a (0 = none)

extern const Effect EFFECTS[SFX_COUNT];
extern const uint8_t SFX_WAVE[16];   // one sine-like cycle, 32 four-bit samples, high nibble first

#endif

// The GBA's music tables (music_data.c), shared with the synth. Types as in source/music.c, with stdint names.
#ifndef HOLDFAST_MUSIC_DATA_H
#define HOLDFAST_MUSIC_DATA_H

#include <stdint.h>
#include "music.h"

typedef struct { uint8_t note, len; } Step;   // MIDI note (0 = rest), length in steps
enum { ENV_PLUCK, ENV_LEAD, ENV_BASS };
enum { W_SINE, W_TRI };
typedef struct { const Step *steps; uint8_t wave, env, vol; } Track;
typedef struct { uint8_t stepFrames; Track t[3]; } Song;

extern const Song SONGS[MUS_COUNT];
extern const uint32_t PITCH[12];    // Q32 phase steps per sample at the GBA's 10512 Hz, MIDI 60..71
extern const int8_t SINE_ROM[256];

#endif

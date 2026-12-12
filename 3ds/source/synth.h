// Platform-free synth: the GBA's four DMG sound-effect voices (two 50% squares, a sine-like wave voice,
// the LFSR noise voice) and its three-voice background music (Direct Sound A), rendered as 32 kHz stereo.
// Ports source/sfx.c and source/music.c: same notes, envelopes, slides, echo, vibrato, priorities, tempo and fades.
// No malloc, no platform calls; audio.c (Task 3) drives it.
#ifndef HOLDFAST_SYNTH_H
#define HOLDFAST_SYNTH_H

#include <stdbool.h>
#include <stdint.h>
#include "sfx_data.h"
#include "music_data.h"

#define SYNTH_RATE 32000   // samples per second per channel

// One DMG channel as the hardware would hold it (what the GBA code writes to the sound registers).
typedef struct {
    float phase;       // 0..1 through the cycle (square, wave)
    float freq;        // Hz the hardware frequency register works out to (square, wave)
    float nfreq, nphase;   // noise: LFSR clock in Hz, and its fractional position
    int vol;           // square/noise: envelope level 0-15; wave: 0-4 (0 off, 1 = 25% ... 4 = 100%)
    int fade;          // envelope step = fade/64 s; 0 = hold
    int envAcc;        // envelope clock, in 1/64 s units scaled by the sample rate
    uint16_t lfsr;
    float last;        // noise: current output level (+1/-1)
    float amp;         // declicked output gain 0..1, ramps toward the level the volume asks for
} SynthChan;

// The sequencer's view of a channel (as sfx.c's Voice): the playing note list and its counters.
typedef struct {
    const Note *note;
    uint8_t left, prio, level, fadeTick, wait, quiet, age;
    uint16_t hz;
} SynthVoice;

// One music voice, as music.c's Voice: the step being played, frames left in it, the Q32 phase and its step at
// the output rate, the envelope level and the amplitude the sequencer asks for; `gain` is the declicked amplitude.
typedef struct {
    const Step *pos;
    uint16_t left;
    uint32_t phase, inc;
    int16_t env;
    uint8_t amp, lastStep;
    float gain;
} MusVoice;

typedef struct Synth {
    uint32_t rate;
    float rampStep;        // declick: gain change per sample (full scale in 1.5 ms)
    uint32_t tickAcc;      // 60 Hz note clock: +60 per sample, a tick every `rate`
    bool enabled;
    SynthChan chan[5];     // indexed by channel number 1..4
    SynthVoice voice[5];
    // Music (music.c's state): the song playing and the one asked for, on/off, the fade level 0..64, three voices.
    uint8_t musCur, musWant;
    bool musOn;
    int16_t musMaster;
    float musRamp;         // declick: amplitude change per sample (full scale 255 in 1.5 ms)
    MusVoice mus[3];
    int8_t wave[2][257];   // W_SINE, W_TRI; [256] repeats [0] for interpolation
} Synth;

// Bits of the synth_render_mask mask: 1 << (ch - 1) for the sfx channels 1-4, then the three music voices.
enum { SYNTH_MASK_SFX = 0xF, SYNTH_MASK_LEAD = 0x10, SYNTH_MASK_ARP = 0x20, SYNTH_MASK_BASS = 0x40, SYNTH_MASK_MUSIC = 0x70,
       SYNTH_MASK_ALL = 0x7F };

void synth_init(Synth *s, uint32_t rate);
void synth_sfx(Synth *s, int id);             // SFX_* from sfx.h; GBA priority rule
void synth_sfx_enable(Synth *s, bool on);
void synth_music(Synth *s, int song);         // MUS_* from music.h; fades over to it as music_play does (MUS_NONE fades out)
void synth_music_enable(Synth *s, bool on);   // off fades out, as music_enable
float synth_soft_limit(float x);              // the output limiter (exposed for tests): identity up to 20000, then bends toward 32500
void synth_render(Synth *s, int16_t *out, int frames);
// Test hook: as synth_render, but only the voices whose bit is set are mixed (sfx channels bits 0-3, music voices bits 4-6,
// see SYNTH_MASK_*; synth_render is SYNTH_MASK_ALL); all state still advances.
void synth_render_mask(Synth *s, int16_t *out, int frames, unsigned mask);   // interleaved stereo, frames = sample pairs; ticks the 60 Hz note clock from the sample count

#endif

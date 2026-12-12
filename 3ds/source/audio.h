// 3DS sound and music: the platform-free synth (synth.c) rendered by a thread on the second core into one NDSP
// stereo channel. The main thread only pushes commands into a lock-free queue (audioq.h) and never waits for audio.
#ifndef HOLDFAST_AUDIO_H
#define HOLDFAST_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct { uint32_t underruns; float threadMsMax, threadMsMean; uint32_t dropped; int core; } AudioStats;   // core: 2, 1 or 0 (the main core), -1 no thread

void audio_init(void);                              // never fails: without NDSP (no DSP firmware dump) the game runs silent
bool audio_available(void);                         // false: no sound (the gallery's readout says so)
void audio_sfx(uint8_t id);                         // an SFX_* id from sfx.h, as queued in Session.sfx
void audio_music(int song);                         // a MUS_* id; a repeat of the last one costs nothing
void audio_settings(bool soundOn, bool musicOn);    // music plays only when both are on (main.c's music_settings)
void audio_pause(bool paused);                      // APT suspend / sleep / HOME: stops output, freezes the music; resume carries on
AudioStats audio_stats(void);                       // the audio thread's render time per buffer (ms) and the underruns so far
#ifdef STRESS   // the stress build only
// The render times since the previous call (the stress run takes one every frame and adds them up per phase): buffers rendered, their total and their longest, in ms.
typedef struct { uint32_t count; float sumMs, maxMs; } AudioWindow;
AudioWindow audio_window_take(void);
#endif
void audio_exit(void);

#endif

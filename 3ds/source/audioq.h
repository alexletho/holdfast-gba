// The audio command queue (main thread -> audio thread) and the pausable mixer the audio thread renders with.
// Platform-free, no malloc, no locks: host-testable.
//
// AudioQ is single-producer (the main thread) single-consumer (the audio thread). Sound effects go through a ring
// and are dropped, and counted, when it is full. Everything else is "latest wins": music, the sound and music
// on/off settings, and pause/resume each live in one mailbox slot that a newer command overwrites in place, so
// they can never be lost or crowded out by a flood of sound effects. Nobody ever waits for anybody.
#ifndef HOLDFAST_AUDIOQ_H
#define HOLDFAST_AUDIOQ_H

#include <stdbool.h>
#include <stdint.h>
#include "synth.h"

enum { AQ_SFX, AQ_MUSIC, AQ_SFX_ON, AQ_MUSIC_ON, AQ_PAUSE, AQ_RESUME, AQ_KINDS };
typedef struct { uint8_t kind, arg; } AudioCmd;   // arg: SFX_* / MUS_* / 0 or 1 for the on/off kinds

#define AQ_RING 32   // sound effects that can wait (a power of two)
enum { AQS_MUSIC, AQS_SFX_ON, AQS_MUSIC_ON, AQS_PAUSE, AQ_SLOTS };

typedef struct {
    AudioCmd ring[AQ_RING];
    uint32_t head, tail;       // head: next write (producer); tail: next read (consumer); both count up
    uint32_t slot[AQ_SLOTS];   // 0 empty, else 0x100 | arg (for the pause slot, 0x200 | 1 pause, 0x200 | 0 resume)
    uint32_t dropped;          // sound effects refused because the ring was full
} AudioQ;

void audioq_init(AudioQ *q);
// Main thread. False only for a sound effect that did not fit (it is dropped and counted); the other kinds always succeed.
bool audioq_push(AudioQ *q, AudioCmd c);
// Audio thread. Takes the pending settings/music/pause first (at most one of each), then the sound effects in order.
// At most `max` commands (max >= AQ_SLOTS to be sure the latest-wins ones all come out); returns how many.
int audioq_pop_all(AudioQ *q, AudioCmd *out, int max);
uint32_t audioq_dropped(const AudioQ *q);

// The synth plus pause: the audio thread's whole state. A pause fades the output out over 256 frames (8 ms at 32 kHz,
// no click) and then renders nothing at all, so the music stands still; a resume fades in from zero and carries on.
typedef struct {
    Synth syn;
    bool paused;
    float gain;   // 0..1, ramps toward 0 when paused and toward 1 otherwise
} AudioMix;

void audiomix_init(AudioMix *m, uint32_t rate);
void audiomix_apply(AudioMix *m, AudioCmd c);   // sound effects asked for while paused are ignored
// Interleaved stereo. Returns false when it wrote silence without advancing the synth (fully paused).
bool audiomix_render(AudioMix *m, int16_t *out, int frames);


// ---- Output timing (audio.c's constants, kept here so they are tested) ----------------------------------------
// Buffers of 256 frames (8 ms at 32 kHz); NBUF exist, at most AUDIO_QUEUE_MAX wait on the DSP at once. A new sound is
// rendered behind what is already queued, so a request reaches the speaker within AUDIO_QUEUE_MAX buffers = 24 ms
// (plus about 2 ms to render it). The thread drains the command queue at every wakeup, and a request wakes it.
#define AUDIO_BUF_FRAMES 256
#define AUDIO_NBUF 4
#define AUDIO_QUEUE_MAX 3
// Pause timing (ms). A clear/add takes effect at the next DSP frame (about 4.9 ms, 5 here), the fade plays for
// AUDIO_PAUSE_FADE_MS, and the buffer is reported done a frame after that. The thread therefore waits
// AUDIO_PAUSE_WAIT_MS (more than fade + 2 DSP frames) and the APT hook waits at most AUDIO_HOOK_WAIT_MS for the thread
// (more than that, plus slack for the thread to wake): neither can hang.
#define AUDIO_DSP_FRAME_MS 5
#define AUDIO_PAUSE_FADE_MS ((AUDIO_BUF_FRAMES * 1000 + 31999) / 32000)
#define AUDIO_PAUSE_WAIT_MS 20
#define AUDIO_HOOK_WAIT_MS 30
float audio_worst_latency_ms(uint32_t rate);
int audio_to_render(int queued);   // buffers to render now when `queued` are waiting on the DSP
// Thread priority for a thread on `core` (2, 1, or 0 = the main core as a fallback) given the main thread's priority
// (a smaller number is a higher priority). Cores 2 and 1 run above the main thread; the main core runs below it, so
// rendering never takes time from the frame.
int audio_thread_prio(int core, int mainPrio);
// A linear fade from full level to silence over `frames` stereo frames (src may equal dst).
void audio_fade_out(int16_t *dst, const int16_t *src, int frames);

#endif

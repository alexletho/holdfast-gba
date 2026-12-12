// Host tool for the .cia build: renders the home-menu banner's jingle with the game's own synth (the title tune,
// MUS_DAY, as the title screen plays it) to a 16-bit stereo WAV that bannertool turns into the banner sound.
// Usage: jingle <out.wav>. Built and run by `3ds/tools/build.sh cia`.
#include <stdio.h>
#include <stdlib.h>
#include "synth.h"

#define SECONDS_X10 29   // 2.9 s: the home menu's banner sound is cut at about 3 s
#define FADE_MS 400      // fade out over the last 0.4 s so the cut is not heard

static void put32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24, f); }
static void put16(FILE *f, uint16_t v) { fputc(v & 255, f); fputc(v >> 8, f); }

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: jingle <out.wav>\n"); return 2; }
    static Synth s;
    synth_init(&s, SYNTH_RATE);
    synth_music_enable(&s, true);
    synth_music(&s, MUS_DAY);
    int frames = SYNTH_RATE * SECONDS_X10 / 10, fade = SYNTH_RATE * FADE_MS / 1000;
    int16_t *pcm = malloc(sizeof(int16_t) * 2 * (size_t)frames);
    if (!pcm) return 1;
    synth_render(&s, pcm, frames);
    for (int i = frames - fade; i < frames; i++) {
        float g = (float)(frames - i) / (float)fade;
        pcm[2 * i] = (int16_t)(pcm[2 * i] * g);
        pcm[2 * i + 1] = (int16_t)(pcm[2 * i + 1] * g);
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f) { perror(argv[1]); return 1; }
    uint32_t bytes = (uint32_t)frames * 4;
    fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 2); put32(f, SYNTH_RATE); put32(f, SYNTH_RATE * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, bytes);
    for (int i = 0; i < frames * 2; i++) put16(f, (uint16_t)pcm[i]);
    int bad = ferror(f);
    if (fclose(f) != 0 || bad) { fprintf(stderr, "could not write %s\n", argv[1]); return 1; }
    free(pcm);
    return 0;
}

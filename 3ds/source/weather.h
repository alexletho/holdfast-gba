// The weekly event's weather: what the event looks like beyond the rules (rain, lightning). Platform-free; a pure
// function of the frame number and the seed. Every event has its look: particles, props the view draws, a fog strength per row and the Full Moon's light.
#ifndef HOLDFAST_WEATHER_H
#define HOLDFAST_WEATHER_H

#include <stdbool.h>
#include <stdint.h>
#include "fx.h"
#include "game.h"

#define WEATHER_FLASH_GAP 120      // lightning: at most one flash per this many frames
#define WEATHER_FLASH_MAX 0.35f    // its white overlay's strongest alpha
#define WEATHER_RAIN_NIGHT 40      // live rain streaks at night; by day half of that

typedef struct { uint8_t event, phase; uint32_t nextFlash, flashStart, seed; } Weather;   // phase: 0 not seen yet, 1 day, 2 night (Festival's confetti at a change)

// What the view draws besides particles, per event (weather_prop): 0 none.
enum { WPROP_NONE, WPROP_FOG, WPROP_SHIMMER, WPROP_MOON, WPROP_BANNER, WPROP_CRACKS, WPROP_LANTERNS };

void weather_reset(Weather *w);
// One frame of weather: spawns this frame's particles into fx for g->event. `frame` is the frame number drawn with the result.
void weather_step(Weather *w, Fx *fx, const Game *g, bool night, bool idleFull, uint32_t frame);
float weather_flash(const Weather *w, uint32_t frame);   // 0..0.35 white overlay alpha now
uint8_t weather_prop(const Weather *w);                  // the WPROP_* of the current event (as seen by the last weather_step)
uint32_t weather_banner_color(const Weather *w);         // 0xRRGGBB of the Swarm / Iron / Rat Mob banner, 0 for other events
// Fog's strength (0..1) over a board row: exactly where the rules hide something. By day game_preview_hidden hides tonight's
// attackers, shown peeking up from the bottom of each lane (the lowest row, BH - 1; main.c's "Fog hides tonight's attackers"
// is the same row); at night the rules hide nothing on the field (the mice are all drawn), so it is 0 for every row.
float weather_fog(const Weather *w, const Game *g, int row, bool night);
float weather_moon(const Weather *w, uint32_t frame);    // 0..1 moon and blue light during Full Moon, else 0

#endif

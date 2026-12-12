// What each puppet does, frame by frame: idle, each cat family's shot, the merge pop, a chest's lid, the raw tiles'
// sway, glint and turn, a mouse's scurry, the guide's blink, bob and talk.
// Platform-free (host-tested). Every puppet gets its own random-looking timing from a seed (its tile or mouse id).
#ifndef HOLDFAST_PUPPET_H
#define HOLDFAST_PUPPET_H

#include "game.h"
#include "rig.h"

#define PUPPET_POP_FRAMES 40    // a merge pop, stars included
#define PUPPET_SHOT_FRAMES 18   // a cat's shot: the Tower Cat's paw swipe, the Gun Cat's kick, the Archer Cat's draw and release

// When this puppet's actions started (frame numbers); 0 = not playing. shotDir: the side a Gun or Archer Cat faces, the
// side it last fired (-1 left, 1 or 0 right); lookY: where its eyes glance (-1 up, 1 down, 0 ahead).
typedef struct { uint32_t pop, shot, open, flinch, cheer; int8_t shotDir, lookY; } PuppetTimes;

// Any board piece (rig_for_tile's rig). Its id seeds the blinks and idle. fullIdle: breathing, tails, ears and a
// glow pulse, a chest's glint, the raw tiles' sway and turn; otherwise the cats only blink and the rest keep still.
void puppet_tile(Pose *p, Tile t, uint32_t frame, const PuppetTimes *pt, bool fullIdle);
// A still card icon shows its puppet at frame 0, where the blink timer may have the eyes shut: force them open.
void puppet_open_eyes(Pose *p);
// A mouse of type E_GRUNT, E_RUNNER (Shrew), E_BRUTE (Rat) or E_BOSS (Rat King), walking: each type has its own gait.
// seed: its id. flash: the rules' hit flash (frames left). slowed: frosted and shivering.
void puppet_mouse(Pose *p, int type, uint32_t seed, uint32_t frame, int flash, bool slowed);

// The guide (RIG_GUIDE, Captain Whiskers): it blinks and bobs gently; talking (while a tip's text types) the mouth opens and
// closes about 7.5 times a second and the head bobs a little. seed: its own timing (blinks), so two guides are not in step.
void puppet_guide_pose(Pose *p, uint32_t frame, bool talking, uint32_t seed);

// True on the frames the Rat King's foot comes down (twice per 28-frame stride, when its body is lowest); false for every other type.
bool puppet_mouse_footfall(int type, uint32_t seed, uint32_t frame);

// Easing, 0..1 -> 0..1 (back overshoots a little past 1 first).
float ease_out_back(float u);
float ease_out_cubic(float u);

#endif

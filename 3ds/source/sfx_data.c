// The GBA's sound-effect tables, copied verbatim from source/sfx.c (the Note arrays, the pitch list and EFFECTS[]).
// Nothing under source/ may change, so the copy is mandated; 3ds/tools/check_tables.sh (run by `make test3ds`)
// fails on any drift. The only edits are the non-static EFFECTS (shared with synth.c) and the wave exported as SFX_WAVE.
#include "sfx_data.h"

// Pitches in Hz.
enum { G2 = 98, C3 = 131, E3 = 165, G3 = 196, A3 = 220, B3 = 247, C4 = 262, D4 = 294, E4 = 330, F4 = 349, G4 = 392,
       A4 = 440, B4 = 494, C5 = 523, D5 = 587, E5 = 659, F5 = 698, G5 = 784, A5 = 880, B5 = 988, C6 = 1047,
       D6 = 1175, E6 = 1319, G6 = 1568, C7 = 2093 };

#define END {0, 0, 0, 0, 0}
// ---- UI ----
static const Note n_cursor[] = {{A5, 3, 6, 1, 0}, END};
static const Note n_pick[] = {{C6, 4, 9, 1, 12}, END};
static const Note n_swap[] = {{G5, 3, 9, 0, 0}, {C6, 6, 9, 2, 0}, END};
static const Note n_nope[] = {{E4, 5, 7, 2, -3}, {C4, 8, 7, 3, -2}, END};
static const Note n_menu[] = {{E6, 3, 6, 1, 0}, END};
static const Note n_select[] = {{E5, 4, 11, 0, 0}, {A5, 10, 11, 3, 0}, END};
static const Note n_select2[] = {{C5, 4, 5, 0, 0}, {E5, 10, 5, 3, 0}, END};
static const Note n_talk[] = {{A5, 2, 5, 1, -10}, END};
static const Note n_undo[] = {{G5, 3, 9, 0, 0}, {C5, 8, 9, 3, -6}, END};
// ---- Board ----
static const Note n_match[] = {{C5, 4, 12, 0, 0}, {E5, 4, 12, 0, 0}, {G5, 8, 12, 3, 0}, END};
static const Note n_match2[] = {{G4, 4, 5, 0, 0}, {C5, 4, 5, 0, 0}, {E5, 8, 5, 3, 0}, END};
static const Note n_build[] = {{C5, 4, 13, 0, 0}, {E5, 4, 13, 0, 0}, {G5, 4, 13, 0, 0}, {C6, 18, 13, 4, 0}, END};
static const Note n_build2[] = {{G4, 4, 5, 0, 0}, {C5, 4, 5, 0, 0}, {E5, 4, 5, 0, 0}, {G5, 18, 5, 4, 0}, END};
static const Note n_upgrade[] = {{G5, 4, 14, 0, 0}, {B5, 4, 14, 0, 0}, {D6, 4, 14, 0, 0}, {G6, 22, 14, 5, 0}, END};
static const Note n_upgrade2[] = {{D5, 4, 6, 0, 0}, {G5, 4, 6, 0, 0}, {B5, 4, 6, 0, 0}, {D6, 22, 6, 5, 0}, END};
static const Note n_bonus[] = {{E6, 4, 10, 0, 0}, {G6, 12, 10, 3, 0}, END};
static const Note n_cache[] = {{C6, 3, 12, 0, 0}, {E6, 3, 12, 0, 0}, {G6, 3, 12, 0, 0}, {C7, 16, 12, 4, 0}, END};
static const Note n_cache2[] = {{0x02, 20, 4, 3, 0}, END};   // soft shimmer
static const Note n_heal[] = {{C5, 6, 11, 0, 0}, {G5, 6, 11, 0, 0}, {C6, 18, 11, 4, 0}, END};
static const Note n_heal2[] = {{E4, 6, 5, 0, 0}, {C5, 6, 5, 0, 0}, {E5, 18, 5, 4, 0}, END};
// ---- Night ----
static const Note n_night[] = {{G4, 10, 12, 0, 0}, {E4, 10, 12, 0, 0}, {C4, 10, 12, 0, 0}, {G3, 36, 12, 5, 0}, END};
static const Note n_night2[] = {{C4, 10, 5, 0, 0}, {G3, 10, 5, 0, 0}, {E3, 10, 5, 0, 0}, {C3, 36, 5, 5, 0}, END};
static const Note n_dawn[] = {{C5, 7, 12, 0, 0}, {E5, 7, 12, 0, 0}, {G5, 7, 12, 0, 0}, {C6, 26, 12, 5, 0}, END};
static const Note n_dawn2[] = {{E4, 7, 5, 0, 0}, {G4, 7, 5, 0, 0}, {C5, 7, 5, 0, 0}, {E5, 26, 5, 5, 0}, END};
static const Note n_yarn[] = {{E5, 7, 7, 2, -14}, END};              // soft "boing" as the yarn is tossed
static const Note n_arrow[] = {{0x11, 4, 6, 1, 0}, END};             // airy "thwip"
static const Note n_arrow2[] = {{A5, 3, 4, 1, 40}, END};
static const Note n_gun[] = {{0x43, 5, 9, 1, 0}, END};               // muffled "pop"
static const Note n_gun2[] = {{C3, 4, 6, 1, -6}, END};
static const Note n_shoot_big[] = {{0x43, 5, 8, 1, 0}, END};
static const Note n_die[] = {{0x34, 7, 6, 2, 0}, END};               // puff
static const Note n_squeak[] = {{C7, 4, 6, 1, -60}, END};            // tiny mouse squeak
static const Note n_hit[] = {{0x76, 24, 13, 3, 0}, END};             // thud on the wall
static const Note n_hit2[] = {{C3, 14, 9, 3, -2}, END};
static const Note n_boss[] = {{C4, 12, 13, 0, 0}, {C4, 6, 0, 0, 0}, {C4, 8, 13, 0, 0}, {G3, 40, 13, 6, -1}, END};
static const Note n_boss2[] = {{G2, 12, 7, 0, 0}, {G2, 6, 0, 0, 0}, {G2, 8, 7, 0, 0}, {C3, 40, 7, 6, 0}, END};
static const Note n_boss_die[] = {{0x86, 44, 15, 5, 0}, END};
static const Note n_boss_die2[] = {{G4, 8, 12, 0, 0}, {E4, 8, 12, 0, 0}, {C4, 8, 12, 0, 0}, {G3, 30, 12, 5, 0}, END};
// ---- Jingles ----
static const Note n_reward[] = {{C5, 6, 13, 0, 0}, {E5, 6, 13, 0, 0}, {G5, 6, 13, 0, 0}, {C6, 6, 13, 0, 0}, {E6, 6, 13, 0, 0}, {G6, 30, 13, 5, 0}, END};
static const Note n_reward2[] = {{E4, 6, 5, 0, 0}, {G4, 6, 5, 0, 0}, {C5, 6, 5, 0, 0}, {E5, 6, 5, 0, 0}, {G5, 6, 5, 0, 0}, {C6, 30, 5, 5, 0}, END};
static const Note n_gameover[] = {{G4, 14, 12, 0, 0}, {E4, 14, 12, 0, 0}, {C4, 14, 12, 0, 0}, {G3, 50, 12, 6, -1}, END};
static const Note n_gameover2[] = {{C4, 14, 5, 0, 0}, {G3, 14, 5, 0, 0}, {E3, 14, 5, 0, 0}, {C3, 50, 5, 6, 0}, END};

#define P1(c, n) {c, n}
#define NONE {0, 0}
const Effect EFFECTS[SFX_COUNT] = {
    [SFX_CURSOR] = {1, P1(3, n_cursor), NONE},      [SFX_PICK] = {2, P1(3, n_pick), NONE},
    [SFX_SWAP] = {2, P1(3, n_swap), NONE},          [SFX_NOPE] = {2, P1(2, n_nope), NONE},
    [SFX_MATCH] = {3, P1(3, n_match), P1(2, n_match2), 5},
    [SFX_BUILD] = {3, P1(3, n_build), P1(2, n_build2), 5},
    [SFX_UPGRADE] = {3, P1(3, n_upgrade), P1(2, n_upgrade2), 5},
    [SFX_BONUS] = {2, P1(1, n_bonus), NONE},
    [SFX_CACHE] = {3, P1(3, n_cache), P1(4, n_cache2), 5},
    [SFX_HEAL] = {3, P1(3, n_heal), P1(2, n_heal2), 5},
    [SFX_UNDO] = {2, P1(3, n_undo), NONE},
    [SFX_NIGHT] = {4, P1(3, n_night), P1(2, n_night2), 7},
    [SFX_DAWN] = {4, P1(3, n_dawn), P1(2, n_dawn2), 7},
    [SFX_SHOOT] = {1, P1(1, n_yarn), NONE},
    [SFX_SHOOT_BIG] = {1, P1(4, n_shoot_big), NONE},
    [SFX_ARROW] = {1, P1(4, n_arrow), P1(1, n_arrow2)},
    [SFX_GUN] = {1, P1(4, n_gun), P1(1, n_gun2)},
    [SFX_DIE] = {1, P1(4, n_die), P1(2, n_squeak)},
    [SFX_HIT] = {3, P1(4, n_hit), P1(1, n_hit2)},
    [SFX_BOSS] = {4, P1(3, n_boss), P1(2, n_boss2)},
    [SFX_BOSS_DIE] = {4, P1(4, n_boss_die), P1(3, n_boss_die2), 5},
    [SFX_TALK] = {1, P1(3, n_talk), NONE},
    [SFX_MENU] = {1, P1(3, n_menu), NONE},
    [SFX_SELECT] = {2, P1(3, n_select), P1(2, n_select2), 5},
    [SFX_REWARD] = {4, P1(3, n_reward), P1(2, n_reward2), 7},
    [SFX_GAMEOVER] = {4, P1(3, n_gameover), P1(2, n_gameover2), 7},
};

// One sine-like cycle, 32 four-bit samples (warm, no harsh edges).
const uint8_t SFX_WAVE[16] = {0x89, 0xBC, 0xDE, 0xEF, 0xFF, 0xFE, 0xED, 0xCB, 0x98, 0x64, 0x32, 0x11, 0x00, 0x01, 0x12, 0x34};

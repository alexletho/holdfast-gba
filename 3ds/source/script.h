// Screenshot-script mode (build with `make script`): replays tokens from sdmc:/3ds/Holdfast/script.txt.
// Tokens, spelled as in tests/host_run.c: wN, A B U D L R S E RT LT, shot:NAME, set:..., quit.
// Also, 3DS only: H<key> holds a key until R<key> releases it (HB ... RB), and set:event=N starts event N, set:match lays a day board for a merge, a chest, a toss and a heart, set:burst puts a Rat King at the wall, set:tips=on / off turns the coach tips on (as the title's Tips item: nothing seen yet) or off (a script run starts with tips off, so the scripts of the milestones before the coach behave as they did), set:reward / set:place / set:place=ice / set:over put the game on the reward choice (three fixed offers), on placing a Gun Cat II or an Iceberg Cat II, or on game over with some stats, set:art=N shows an art sample on the bottom screen (1 the guide idle and talking, 2 the logo, 3 the guide at 2.4x, 0 off).
// A line starting with '#' is a comment.
// In normal builds everything here is a no-op.
//
// The app calls, each frame: script_keys before session_frame, script_frame_begun right after C3D_FrameBegin,
// script_frame_ending right before C3D_FrameEnd, and script_after_frame after it.
// shot:NAME captures the next frame drawn after the token (so it shows every token before it, set: included):
// that frame's framebuffers are noted at C3D_FrameEnd and saved once the following C3D_FrameBegin has waited for
// the GPU to finish them. A shot holds the script for two frames.
#ifndef HOLDFAST_SCRIPT_H
#define HOLDFAST_SCRIPT_H

#include <stdint.h>
#include <stdbool.h>
#include "../../source/game.h"

#ifdef SCRIPT
void script_init(void);
bool script_active(void);
uint32_t script_keys(uint32_t realKeysHeld);   // the held KEY_* mask for this frame
void script_frame_begun(void);                 // right after C3D_FrameBegin: saves a finished shot
void script_frame_ending(void);                // right before C3D_FrameEnd: notes where a shot frame goes
bool script_after_frame(Game *g);              // after C3D_FrameEnd: runs the next tokens; true if a set: token changed the board
bool script_wants_quit(void);
int script_tips(void);                         // set:tips=on (1) / off (0) since the last call, else -1 (the app applies it to the session)
int script_art(void);                          // set:art=N: which art sample the bottom screen shows (0 = none)
void script_finish(void);                      // after the loop and the app's last save: writes done.txt
#else
static inline void script_init(void) {}
static inline bool script_active(void) { return false; }
static inline uint32_t script_keys(uint32_t realKeysHeld) { return realKeysHeld; }
static inline void script_frame_begun(void) {}
static inline void script_frame_ending(void) {}
static inline bool script_after_frame(Game *g) { (void)g; return false; }
static inline bool script_wants_quit(void) { return false; }
static inline int script_tips(void) { return -1; }
static inline int script_art(void) { return 0; }
static inline void script_finish(void) {}
#endif

#endif

// Host tests for the 3DS board playback (boardanim.c): the GBA's phase rules, and the session waiting for it.
#include "boardanim.h"
#include "session.h"
#include "sfx.h"
#include "puppet.h"
#include "../tests/scenarios.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Game G;
static BoardAnim A;
static EventLog L;

// No three alike anywhere: a swap of (1,1) and (2,1) matches nothing.
static void quiet_board(Game *g) {
    game_new(g, 1);
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) g->board[y][x] = (Tile){(uint16_t)(1000 + y * BW + x), (uint8_t)((x + 2 * y) % 5), 0};
    g->moves = 10;
    g->phase = PH_DAY;
}
static bool shows(const BoardAnim *a, const Game *g) {
    return !memcmp(a->board, g->board, sizeof a->board) && !memcmp(a->next, g->next, sizeof a->next) &&
           !memcmp(a->water, g->water, sizeof a->water);
}
static bool has_sfx(const BoardAnim *a, int id) {
    for (int i = 0; i < a->nSfx; i++) if (a->sfx[i] == id) return true;
    return false;
}

static void test_boardanim_swap(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    CHECK(shows(&A, &G) && !A.animating, "sync shows the game");
    Tile ta = G.board[1][1], tb = G.board[1][2];
    CHECK(game_move(&G, 1, 1, D_RIGHT, &L) == OK, "quiet swap");
    boardanim_start(&A, &G, &L, 100);
    CHECK(A.animating && A.phaseLen == 15 && A.nMovers == 2, "a swap: two 14-frame movers, phase 15");
    CHECK(A.movers[0].dur == 14 && A.movers[1].dur == 14 && A.movers[0].ease == 0, "14 frames, straight");
    CHECK(A.movers[0].start == 100 && A.movers[0].style == 0, "starts now, no style");
    CHECK(A.movers[0].x0 == cell_x(1) && A.movers[0].x1 == cell_x(2) && A.movers[0].y0 == cell_y(1), "screen px of the cells");
    CHECK(A.board[1][1].id == 0 && A.board[1][2].id == 0, "both cells empty while the tiles fly");
    int x, y;
    for (int f = 1; f <= 14; f++) {
        boardanim_step(&A, &G, &L, 100 + (uint32_t)f);
        if (f == 7) {
            CHECK(boardanim_mover_pos(&A.movers[0], A.phaseT, &x, &y) && x > cell_x(1) && x < cell_x(2) && y == cell_y(1),
                  "half way: between the cells");
        }
        CHECK(A.animating, "still playing for 15 frames");
    }
    CHECK(A.board[1][2].id == ta.id && A.board[1][1].id == tb.id, "landed tiles are on the board before the phase ends");
    boardanim_step(&A, &G, &L, 115);
    CHECK(!A.animating, "done after 15 frames");
    CHECK(shows(&A, &G), "then the board is the game's");
}

// A row 0 of three Yarns made by pushing (2,1) up: consume, merge, then falls from the wall.
static void merge_board(Game *g) {
    quiet_board(g);
    g->board[0][1].kind = 0;   // row 0: 0 0 2 ...
    g->board[1][2].kind = 0;   // pushed up into (2,0)
}

static void test_boardanim_merge_pop(void) {
    merge_board(&G);
    boardanim_sync(&A, &G);
    CHECK(game_move(&G, 2, 1, D_UP, &L) == OK, "the push");
    uint16_t merged = 0;
    for (int i = 0; i < L.n; i++) if (L.e[i].type == EV_MERGE) merged = L.e[i].tile.id;
    CHECK(merged != 0, "the push merges");
    boardanim_start(&A, &G, &L, 200);
    uint32_t mergeStart = 0;
    bool sound = false, popped = false;
    for (uint32_t f = 201; f < 400 && A.animating; f++) {
        boardanim_step(&A, &G, &L, f);
        if (!mergeStart && (has_sfx(&A, SFX_BUILD) || has_sfx(&A, SFX_UPGRADE))) {
            mergeStart = f; sound = true;
            CHECK(A.phaseLen == 16, "merge phase 16");
            bool flights = A.nMovers > 0;
            for (int i = 0; i < A.nMovers; i++) if (A.movers[i].dur != 14) flights = false;
            CHECK(flights, "14-frame flights into the merge");
            CHECK(strstr(A.msg, "!") != NULL, "the new cat is named");
        }
        if (!popped && boardanim_pop_frame(&A, merged)) {
            popped = true;
            CHECK(boardanim_pop_frame(&A, merged) == mergeStart + 12, "the pop starts as the flights land (+12)");
        }
    }
    CHECK(sound, "SFX_BUILD or SFX_UPGRADE queued");
    CHECK(popped, "a PopMark for the merged tile");
    CHECK(mergeStart == 215, "the merge phase follows the 15-frame swap");
    CHECK(!A.animating && shows(&A, &G), "ends on the game's board");
}

static void test_boardanim_fall_timing(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    Tile t = G.board[0][0];
    G.board[0][0] = (Tile){0, 0, 0};
    G.board[3][0] = t;
    L.n = 0;
    L.e[L.n++] = (Event){EV_FALL, 0, 0, 0, 3, t, 0};
    boardanim_start(&A, &G, &L, 50);
    CHECK(A.nMovers == 1 && A.movers[0].dur == 15 && A.movers[0].delay == 0 && A.movers[0].ease == 1, "a 3-row fall: 6 + 3*3 = 15 frames");
    CHECK(A.phaseLen == 16, "the phase is the longest fall + 1");
    CHECK(A.board[0][0].id == 0, "the tile left its cell");
    for (int f = 1; f <= 15; f++) { boardanim_step(&A, &G, &L, 50 + (uint32_t)f); CHECK(A.animating, "falling"); }
    boardanim_step(&A, &G, &L, 66);
    CHECK(!A.animating && shows(&A, &G), "landed after 16 frames");
    // From above the wall: ay = -3 means two slots above it, so it waits 5 * 2 frames.
    quiet_board(&G);
    boardanim_sync(&A, &G);
    Tile n = {900, 1, 0};
    L.n = 0;
    L.e[L.n++] = (Event){EV_FALL, 4, -3, 4, 1, n, 0};
    boardanim_start(&A, &G, &L, 10);
    CHECK(A.movers[0].delay == 10 && A.movers[0].start == 20, "waits 5 * (rows above the wall - 1)");
    CHECK(A.movers[0].dur == 6 + 3 * 2 && A.movers[0].y0 == cell_y(WALL_ROW), "falls from the wall slot, 2 rows");
    CHECK(A.phaseLen == 10 + 12 + 1, "phase: delay + dur + 1");
    int x, y;
    CHECK(!boardanim_mover_pos(&A.movers[0], 9, &x, &y), "not drawn while it waits above the wall");
}

static void test_boardanim_shuffle(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    // The quake moved row 0 one place to the right (wrapping) and left the rest.
    Tile row[BW];
    memcpy(row, G.board[0], sizeof row);
    for (int x = 0; x < BW; x++) G.board[0][(x + 1) % BW] = row[x];
    boardanim_start_shuffle(&A, &G, 300);
    CHECK(A.quake == 40, "Earthquake shakes for 40 frames");
    CHECK(A.animating && A.phaseLen == 58 && A.nMovers == BW, "every moved tile flies, phase 58");
    CHECK(has_sfx(&A, SFX_BOSS_DIE) && strcmp(A.msg, "Earthquake!") == 0, "sound and message");
    bool delays = true;
    for (int i = 0; i < A.nMovers; i++)
        if (A.movers[i].delay != 12 + (i * 7) % 30 || A.movers[i].dur != 14 || A.movers[i].start != 300u + A.movers[i].delay ||
            A.movers[i].fromY != 0) delays = false;
    CHECK(delays, "delays 12 + (n * 7) % 30, 14-frame flights, lifting off their old cells");
    CHECK(A.board[0][0].id == row[0].id, "a tile stays on its old cell until it starts");
    for (int f = 1; f <= 57; f++) { boardanim_step(&A, &G, &L, 300 + (uint32_t)f); CHECK(A.animating, "shuffling"); }
    CHECK(A.quake == 40, "boardanim_step leaves the countdown to the caller");
    boardanim_step(&A, &G, &L, 358);
    CHECK(!A.animating && shows(&A, &G), "done in 58 frames, on the game's board");
}

static void test_boardanim_chest_style(void) {
    quiet_board(&G);
    G.board[1][1].kind = K_CACHE; G.board[1][1].tier = 1;
    boardanim_sync(&A, &G);
    CHECK(game_open_cache(&G, 1, 1, &L) == OK, "chest opens");
    boardanim_start(&A, &G, &L, 5);
    CHECK(A.nMovers == 1 && A.movers[0].style == 2 && A.phaseLen == 13 && A.movers[0].dur == 12, "the opened chest: style 2, 12 frames, phase 13");
    CHECK(has_sfx(&A, SFX_CACHE), "chest sound");
}

// A chest opened: a mover for the chest tile, played from its start frame; fieldview hands that frame to the puppet
// (PuppetTimes.open) so the lid flips while the chest fades over the remove. Other removals do not fade or open.
static void test_boardanim_chest_open(void) {
    quiet_board(&G);
    G.board[1][1].kind = K_CACHE; G.board[1][1].tier = 3;
    Tile chest = G.board[1][1];
    boardanim_sync(&A, &G);
    CHECK(game_open_cache(&G, 1, 1, &L) == OK, "chest opens");
    boardanim_start(&A, &G, &L, 50);
    CHECK(A.nMovers == 1 && A.movers[0].tile.id == chest.id && A.movers[0].tile.kind == K_CACHE && A.movers[0].tile.tier == 3,
          "the mover is the chest");
    const Mover *m = &A.movers[0];
    CHECK(m->start == 50 && boardanim_mover_open(m) == 50, "the lid opens from the mover's first frame");
    PuppetTimes t = {.open = boardanim_mover_open(m)};
    Pose p;
    puppet_tile(&p, m->tile, m->start + 8, &t, false);
    CHECK(p.role[ROLE_LID].angle < -1.5f, "flipped by the 8th frame");
    CHECK(boardanim_mover_alpha(m, 0) > 0.99f && boardanim_mover_alpha(m, 11) < 0.25f &&
          boardanim_mover_alpha(m, 6) > boardanim_mover_alpha(m, 9), "the chest fades over the 12 frames");
    int x, y;
    CHECK(boardanim_mover_pos(m, 0, &x, &y) && x == cell_x(1) && y == cell_y(1), "it stays on its cell");

    quiet_board(&G);
    G.board[1][1].kind = K_CACHE; G.board[1][1].tier = 3;
    boardanim_sync(&A, &G);
    CHECK(game_open_cache(&G, 1, 1, &L) == OK, "chest opens again");
    boardanim_start(&A, &G, &L, 50);
    for (int i = 0; i < 3; i++) boardanim_step(&A, &G, &L, 51 + (uint32_t)i);
    CHECK(boardanim_mover_open(&A.movers[0]) == 50, "the open frame does not move as the phase plays");
    Mover other = A.movers[0];
    other.style = 0;
    CHECK(boardanim_mover_open(&other) == 0 && boardanim_mover_alpha(&other, 11) > 0.99f, "a tossed tile neither opens nor fades");
}

static void test_boardanim_toss_and_heal(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    Tile t = G.board[2][6];
    L.n = 0;
    L.e[L.n++] = (Event){EV_REMOVE, 6, 2, 1, 0, t, 0};   // pushed off the right edge
    boardanim_start(&A, &G, &L, 0);
    CHECK(A.movers[0].dur == 16 && A.movers[0].ease == 2 && A.movers[0].x1 >= BA_SCREEN_W && A.phaseLen == 13, "tossed: 16 eased frames, off the screen");
    CHECK(has_sfx(&A, SFX_MENU), "toss sound");
    t = G.board[0][3];
    L.n = 0;
    L.e[L.n++] = (Event){EV_REMOVE, 3, 0, 0, 0, t, 1};
    boardanim_start(&A, &G, &L, 0);
    CHECK(A.movers[0].x1 == cell_x(3) && A.movers[0].y1 == cell_y(WALL_ROW) && A.movers[0].style == 1, "heal flies into the wall");
    CHECK(has_sfx(&A, SFX_HEAL) && strcmp(A.msg, "+1 heart!") == 0 && A.msgWhere == MSG_BOTTOM, "heal sound and message (bottom only)");
}

static void test_boardanim_toss_spin_fade(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    L.n = 0;
    L.e[L.n++] = (Event){EV_REMOVE, 6, 2, 1, 0, G.board[2][6], 0};   // tossed off the right edge
    boardanim_start(&A, &G, &L, 10);
    const Mover *m = &A.movers[0];
    CHECK(boardanim_mover_spin(m, 0) == 0 && boardanim_mover_alpha(m, 0) == 1, "starts upright and solid");
    CHECK(boardanim_mover_spin(m, BA_TOSS_SHOWN) >= 6.2832f, "a full turn by the last frame it is drawn");
    CHECK(boardanim_mover_spin(m, m->dur) >= 6.2832f, "and at the end of its flight");
    CHECK(boardanim_mover_alpha(m, BA_TOSS_SHOWN) <= 0.1f && boardanim_mover_alpha(m, m->dur) <= 0.1f, "faded out");
    CHECK(boardanim_mover_alpha(m, 6) < 1 && boardanim_mover_alpha(m, 6) > boardanim_mover_alpha(m, 9), "fading steadily");
    L.n = 0;
    L.e[L.n++] = (Event){EV_REMOVE, 3, 0, 0, 0, G.board[0][3], 1};   // a Yarn into the wall
    boardanim_start(&A, &G, &L, 10);
    CHECK(boardanim_mover_spin(&A.movers[0], 6) == 0 && boardanim_mover_alpha(&A.movers[0], 6) == 1, "only tossed tiles spin and fade");
    CHECK(boardanim_mover_splash(&A.movers[0]) == 0, "a heal makes no splash");
}

static void test_boardanim_splash_frame(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    L.n = 0;
    L.e[L.n++] = (Event){EV_REMOVE, 3, 4, 0, 1, G.board[4][3], 0};   // tossed off the bottom edge: into the sea
    boardanim_start(&A, &G, &L, 50);
    CHECK(boardanim_mover_splash(&A.movers[0]) == 50 + BA_TOSS_SHOWN && A.movers[0].y1 >= BA_SCREEN_H, "splash on the last drawn frame");
    L.n = 0;
    L.e[L.n++] = (Event){EV_REMOVE, 6, 2, 1, 0, G.board[2][6], 0};
    boardanim_start(&A, &G, &L, 50);
    CHECK(boardanim_mover_splash(&A.movers[0]) == 0, "off the side of the board: no sea");
}

static void test_boardanim_push_ease(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    CHECK(game_move(&G, 1, 1, D_RIGHT, &L) == OK, "quiet swap");
    boardanim_start(&A, &G, &L, 100);
    const Mover *mine = &A.movers[0], *pushed = &A.movers[1];
    CHECK(mine->ease == 0 && pushed->ease == 3, "the pushed tile eases out");
    int x1, y1, x2, y2, t = 4;
    boardanim_mover_pos(mine, t, &x1, &y1); boardanim_mover_pos(pushed, t, &x2, &y2);
    int travelled1 = x1 - mine->x0, travelled2 = pushed->x0 - x2;
    CHECK(travelled2 > travelled1, "the pushed tile starts fast");
    boardanim_mover_pos(pushed, pushed->dur - 1, &x2, &y2);
    CHECK(abs(x2 - pushed->x1) <= 3, "and slows into its cell");
}

static void test_boardanim_drop(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    boardanim_start_drop(&A, &G, 30);
    CHECK(A.animating && A.nMovers == BW * BH, "every cell has a mover");
    bool empty = true;
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) empty = empty && !A.board[y][x].id;
    CHECK(empty, "the board starts empty");
    int delay[BW];
    for (int x = 0; x < BW; x++) delay[x] = -1;
    bool ok = true;
    for (int i = 0; i < A.nMovers; i++) {
        const Mover *m = &A.movers[i];
        int col = (m->x1 - FX0) / CELLPX;
        if (delay[col] >= 0 && delay[col] != m->delay) ok = false;
        delay[col] = m->delay;
        ok = ok && m->ease == 1 && m->y0 < 0;
    }
    CHECK(ok, "falling in from above, one delay per column");
    for (int x = 1; x < BW; x++) CHECK(delay[x] > delay[x - 1], "delays strictly increase by column");
    int i = 0;
    for (; i < 200 && A.animating; i++) boardanim_step(&A, &G, 0, 31 + i);
    CHECK(!A.animating && shows(&A, &G), "all land, and the screen shows the game");
}

static void test_boardanim_bonus_marks(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    L.n = 0;
    L.e[L.n++] = (Event){EV_MERGE, 2, 2, 2, 2, G.board[2][2], 4};
    L.e[L.n++] = (Event){EV_BONUS, 2, 2, 0, 0, {0, 0, 0}, 1};
    L.e[L.n++] = (Event){EV_BONUS, 1, 1, 0, 0, {0, 2, 0}, 5};   // a chest's: not marked here
    boardanim_start(&A, &G, &L, 70);
    CHECK(A.msgWhere == MSG_CELL && A.msgX == 1 && A.msgY == 1 && strcmp(A.msg, "+5 moves") == 0 && A.msgFrame == 82, "a chest's bonus floats at its own cell (EV_BONUS path)");
    CHECK(A.nBonus == 1 && A.bonus[0].x == 2 && A.bonus[0].y == 2 && A.bonus[0].frame == 82, "a big match's bonus is marked as its tiles arrive");
}

static void test_boardanim_message_places(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    L.n = 0;
    L.e[L.n++] = (Event){EV_BONUS, -1, -1, 0, 0, {0, 1, 0}, 3};
    boardanim_start(&A, &G, &L, 20);
    CHECK(A.msgWhere == MSG_FIELD && strcmp(A.msg, "Combo! +3") == 0 && A.msgFrame == 20, "a combo's bonus floats mid-field");
    L.n = 0;
    L.e[L.n++] = (Event){EV_MERGE, 4, 3, 4, 3, G.board[3][4], 3};
    L.e[L.n++] = (Event){EV_BONUS, 4, 3, 0, 0, {0, 0, 0}, 2};
    boardanim_start(&A, &G, &L, 50);
    CHECK(A.msgWhere == MSG_CELL && A.msgX == 4 && A.msgY == 3 && A.msgFrame == 62, "a merge's bonus floats at the merge cell as its tiles arrive");
    boardanim_start_shuffle(&A, &G, 300);
    CHECK(A.msgWhere == MSG_FIELD && A.msgFrame == 300, "the Earthquake floats mid-field");
}

static void test_boardanim_wall_and_upgrade(void) {
    quiet_board(&G);
    boardanim_sync(&A, &G);
    Tile up = {G.board[2][2].id, K_SENTRY, 2};
    G.board[2][2] = up;
    L.n = 0;
    L.e[L.n++] = (Event){EV_UPGRADED, 2, 2, 0, 0, up, 0};
    L.e[L.n++] = (Event){EV_WALL, 3, 0, 0, 0, {0, 0, 0}, 0};
    boardanim_start(&A, &G, &L, 40);
    CHECK(A.phaseLen == 10 && A.board[2][2].tier == 2 && boardanim_pop_frame(&A, up.id) == 40, "upgraded: phase 10, pops now");
    for (int f = 1; f <= 10; f++) boardanim_step(&A, &G, &L, 40 + (uint32_t)f);
    CHECK(A.animating && A.phaseLen == 20 && strcmp(A.msg, "The wall changed!") == 0 && A.msgWhere == MSG_BOTTOM && has_sfx(&A, SFX_UPGRADE), "then the wall: phase 20");
}

// ---- The session waits for the playback ----------------------------------------------------------------

static Session S;
static void press(Session *s, uint16_t b) { Input in = {b, b, b, TA_NONE}; session_frame(s, &in); }
static void idle(Session *s) { press(s, 0); }

static void test_session_input_waits(void) {
    session_init(&S);
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    quiet_board(&S.g);
    boardanim_sync(&S.anim, &S.g);
    S.cx = 1; S.cy = 1;
    press(&S, BTN_A); press(&S, BTN_RIGHT);
    CHECK(S.g.moves == 9 && S.anim.animating, "the push plays");
    Game after = S.g;
    press(&S, BTN_A); press(&S, BTN_LEFT);
    CHECK(S.g.moves == 9 && !S.grabbed && !memcmp(&after, &S.g, sizeof after), "a second move during playback does nothing");
    press(&S, BTN_L);
    CHECK(S.canUndo && !memcmp(&after, &S.g, sizeof after), "undo during playback does nothing");
    press(&S, BTN_R);
    CHECK(!S.confirmEnd && S.g.phase == PH_DAY, "night start during playback does nothing");
    int frames = 0;
    while (S.anim.animating && frames < 100) { idle(&S); frames++; }
    CHECK(frames <= 12, "the swap is over 15 frames after the move");
    CHECK(!memcmp(S.anim.board, S.g.board, sizeof S.anim.board), "the screen shows the game");
    press(&S, BTN_A); press(&S, BTN_RIGHT);
    CHECK(S.g.moves == 8, "after playback a move works");
    while (S.anim.animating) idle(&S);
    press(&S, BTN_L);
    CHECK(S.g.moves == 9 && strcmp(S.msg, "Move undone.") == 0, "after playback undo works");
}

// Undoing a plain swap plays it backwards (the GBA's undoSimple), then shows the restored game.
static void test_session_undo_plays_back(void) {
    session_init(&S);
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    quiet_board(&S.g);
    boardanim_sync(&S.anim, &S.g);
    S.cx = 1; S.cy = 1;
    Game before = S.g;
    press(&S, BTN_A); press(&S, BTN_RIGHT);
    while (S.anim.animating) idle(&S);
    press(&S, BTN_L);
    CHECK(!memcmp(&before, &S.g, sizeof before), "undone");
    CHECK(S.anim.animating && S.anim.nMovers == 2 && S.anim.phaseLen == 15, "the swap plays backwards");
    CHECK(S.anim.movers[0].x0 == cell_x(2) && S.anim.movers[0].x1 == cell_x(1), "from where it went, back");
    while (S.anim.animating) idle(&S);
    CHECK(!memcmp(S.anim.board, S.g.board, sizeof S.anim.board), "then the screen shows the restored game");
}

// One frame base with the drawing: the app draws each session_frame's result with the counted-up frameCount, and
// a mover is drawn at t = phaseT - delay. So frameCount - start == t on every frame: a mover is first drawn at
// t == 0 on frame `start`, and a pop is first drawn on its frame.
static void test_session_frames_match_drawing(void) {
    session_init(&S);
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    merge_board(&S.g);
    boardanim_sync(&S.anim, &S.g);
    S.cx = 2; S.cy = 1;
    press(&S, BTN_A); press(&S, BTN_UP);
    CHECK(S.anim.animating && S.anim.movers[0].start == S.frameCount && S.anim.phaseT == 0, "the swap is drawn at t == 0 on its start frame");
    uint16_t merged = 0;
    for (int i = 0; i < S.dayLog.n; i++) if (S.dayLog.e[i].type == EV_MERGE) merged = S.dayLog.e[i].tile.id;
    bool same = true, popSeen = false;
    for (int f = 0; f < 200 && S.anim.animating; f++) {
        for (int i = 0; i < S.anim.nMovers; i++) {
            const Mover *m = &S.anim.movers[i];
            if ((int32_t)(S.frameCount - m->start) != S.anim.phaseT - m->delay) same = false;
        }
        uint32_t pop = boardanim_pop_frame(&S.anim, merged);
        if (pop && !popSeen && pop == S.frameCount) { popSeen = true; CHECK(S.anim.phaseT == 12, "the pop is first drawn 12 frames into the merge"); }
        idle(&S);
    }
    CHECK(same, "every frame: frameCount - start == phaseT - delay");
    CHECK(popSeen, "the pop's frame is a frame that gets drawn");
}

// The move's sounds and messages reach the session's queue.
static void test_session_passes_sounds(void) {
    session_init(&S);
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    merge_board(&S.g);
    boardanim_sync(&S.anim, &S.g);
    S.cx = 2; S.cy = 1;
    press(&S, BTN_A); press(&S, BTN_UP);
    bool sound = false, named = false;
    for (int i = 0; i < 100 && S.anim.animating; i++) {
        idle(&S);
        for (int k = 0; k < S.nSfx; k++) if (S.sfx[k] == SFX_BUILD || S.sfx[k] == SFX_UPGRADE) sound = true;
        if (strstr(S.msg, "!")) named = true;
    }
    CHECK(sound && named, "the merge's sound and message come through the session");
}

// At a dawn in Earthquake week the board shuffles on screen.
static void test_session_dawn_quake(void) {
    session_init(&S);
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    for (int i = 0; i < 300 && S.anim.animating; i++) idle(&S);   // the new board drops in first
    S.g.event = EVT_QUAKE; S.lastEvent = EVT_QUAKE; S.g.moves = 0;
    press(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT, "night");
    scen_endnight(&S.g);
    for (int i = 0; i < 1000 && S.g.phase == PH_NIGHT; i++) idle(&S);
    CHECK(S.g.phase == PH_DAY && S.anim.animating && S.anim.phaseLen == 58, "dawn shuffles");
    CHECK(S.anim.quake == 40 && floattext_find(&S.floats, "Earthquake!") >= 0, "the quake shakes (drawn at 40 first) and is named");
    CHECK(S.fx.shakeAmp == 3.0f && S.fx.shakeLen == 58, "the field shakes 3 px for the shuffle's 58 frames (top screen only: fx shake)");
    // It counts down every frame, also where the playback doesn't step (the GBA's main loop): here, paused.
    press(&S, BTN_START);
    CHECK(S.screen == SCR_PAUSE && S.anim.quake == 39, "pausing: one frame less");
    idle(&S); idle(&S);
    CHECK(S.anim.quake == 37 && S.anim.phaseT == 0, "paused: the shake counts down, the playback waits");
    press(&S, BTN_START);
    while (S.anim.animating) idle(&S);
    CHECK(!memcmp(S.anim.board, S.g.board, sizeof S.anim.board), "then the screen shows the shuffled board");
}

int test_boardanim_run(void) {
    test_boardanim_swap();
    test_boardanim_merge_pop();
    test_boardanim_fall_timing();
    test_boardanim_shuffle();
    test_boardanim_chest_style();
    test_boardanim_chest_open();
    test_boardanim_toss_and_heal();
    test_boardanim_toss_spin_fade();
    test_boardanim_splash_frame();
    test_boardanim_push_ease();
    test_boardanim_drop();
    test_boardanim_bonus_marks();
    test_boardanim_message_places();
    test_boardanim_wall_and_upgrade();
    test_session_input_waits();
    test_session_undo_plays_back();
    test_session_frames_match_drawing();
    test_session_passes_sounds();
    test_session_dawn_quake();
    return failures;
}

// Host-side tests for the coach (3ds/source/coach.c): the GBA's first-launch tips and event announcements as logic,
// driven through session_frame like the app does.
#include "session.h"
#include "coach.h"
#include "texts.h"
#include "save3ds.h"
#include "sfx.h"
#include "../tests/scenarios.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Session S, B;

static void frame(Session *s, uint16_t pressed) {
    Input in = {pressed, pressed, pressed, TA_NONE};
    session_frame(s, &in);
}
static void idle(Session *s) { frame(s, 0); }
// Idle until a tip shows (the board's playback must end first); false if none came.
static bool wait_tip(Session *s) {
    for (int i = 0; i < 600 && !s->coach.active; i++) {
        if (i > 2 && s->coach.n == 0 && !s->anim.animating) break;   // nothing queued, nothing playing: none is coming
        idle(s);
    }
    return s->coach.active;
}
static void type_out(Session *s) {
    for (int i = 0; i < 400 && s->coach.active && s->coach.chars < (int)strlen(s->coach.text); i++) idle(s);
}
// Type the tip out, then A: the next one (or none).
static void next_tip(Session *s) { type_out(s); frame(s, BTN_A); }
static void drain(Session *s) {
    for (int i = 0; i < 40; i++) {
        if (!wait_tip(s)) return;
        next_tip(s);
    }
}

static int first_door(const Game *g) { for (int x = 0; x < BW; x++) if (g->wall[x] == W_DOOR) return x; return -1; }

// A day with tips on, the opening tips read, and a board where pushing (3,1) DOWN matches three Tower Cats in row 2
// (the first build of its family). The cursor is on (3,1).
static void merge_day(Session *s) {
    session_init(s);
    session_new_game(s, 1);
    drain(s);
    s->wantSave = false;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) s->g.board[y][x] = (Tile){(uint16_t)(1000 + y * BW + x), (uint8_t)(1 + (x + 2 * y) % 4), 0};
    s->g.board[2][1].kind = s->g.board[2][2].kind = s->g.board[1][3].kind = K_SENTRY;
    s->g.moves = 10;
    s->cx = 3; s->cy = 1;
    boardanim_sync(&s->anim, &s->g);
}

static void test_coach_new_game(void) {
    session_init(&S);
    session_new_game(&S, 1);
    CHECK(S.coach.n >= 3, "welcome, door and the first enemy are queued at a new game");
    CHECK(wait_tip(&S), "the welcome shows once the board has dropped in");
    CHECK(S.coach.cur.id == SEEN_WELCOME, "welcome first");
    char want[200] = "Defend the ";
    strcat(want, BASE_NAME); strcat(want, "!");
    CHECK(strcmp(S.coach.title, want) == 0, "welcome title is the GBA's");
    CHECK(strcmp(S.coach.text, "A picks a tile, a direction swaps it. Match 3 to build a defender. Push a tile off an edge to toss it.") == 0, "welcome text");
    CHECK(S.coach.chars == 1, "typing starts with one character");
    frame(&S, BTN_A);   // before it has typed out
    CHECK(S.coach.cur.id == SEEN_WELCOME && S.coach.chars == (int)strlen(S.coach.text), "A finishes the typing first");
    frame(&S, BTN_A);
    CHECK(S.coach.active && S.coach.cur.id == SEEN_DOOR, "then the door tip");
    CHECK(S.coach.cur.x == first_door(&S.g) && S.coach.cur.y == WALL_ROW, "the door tip points at the first door");
    CHECK(strcmp(S.coach.title, "Doors and windows") == 0, "door title");
    CHECK(strcmp(S.coach.text, "Top wall: the next tile for each column. Windows show it. Doors let you use it: A, then DOWN. Door hits x2.") == 0, "door text");
    type_out(&S); frame(&S, BTN_B);   // B also goes on
    CHECK(S.coach.active && S.coach.cur.id == SEEN_ENEMY + E_GRUNT, "then the first enemy");
    char t[80] = "New enemy: ";
    strcat(t, ENEMY_NAME[E_GRUNT]);
    CHECK(strcmp(S.coach.title, t) == 0, "enemy title");
    CHECK(strncmp(S.coach.text, "At night they swim up the columns", 33) == 0, "enemy text");
    drain(&S);
    CHECK(!S.coach.active && S.coach.n == 0, "the tips run out");
    CHECK(S.seen & (1u << SEEN_WELCOME) && S.seen & (1u << SEEN_DOOR) && S.seen & (1u << (SEEN_ENEMY + E_GRUNT)), "each is marked seen");
    // The text typed one character a frame, a talk sound every fourth letter (not for a space).
    session_init(&S);
    session_new_game(&S, 1);
    wait_tip(&S);
    int talk = 0, frames = 1;   // (the first character came with the frame that showed it)
    for (int i = 0; i < (int)strlen(S.coach.text) && S.coach.chars < (int)strlen(S.coach.text); i++) {
        idle(&S); frames++;
        for (int k = 0; k < S.nSfx; k++) if (S.sfx[k] == SFX_TALK) talk++;
    }
    CHECK(S.coach.chars == (int)strlen(S.coach.text) && frames == (int)strlen(S.coach.text), "one character a frame");
    CHECK(talk > 5 && talk <= (int)strlen(S.coach.text) / 4, "a talk sound every fourth non-space character");
    frame(&S, BTN_A);
    bool menu = false;
    for (int k = 0; k < S.nSfx; k++) if (S.sfx[k] == SFX_MENU) menu = true;
    CHECK(menu, "going on plays the menu sound");
}

// Review Focus 3.
static void test_coach_waits_and_shows_once(void) {
    merge_day(&S);
    frame(&S, BTN_A); frame(&S, BTN_DOWN);
    CHECK(S.anim.animating, "the move is playing on the board");
    CHECK(!S.coach.active, "the family tip waits for the playback");
    CHECK(S.coach.n == 1 && S.coach.q[0].id == SEEN_FAMILY + K_SENTRY, "the first build queues its family's tip");
    CHECK(S.seen & (1u << (SEEN_FAMILY + K_SENTRY)), "marked seen when queued");
    for (int i = 0; i < 10 && S.anim.animating; i++) { idle(&S); CHECK(!S.coach.active || !S.anim.animating, "never shown mid-playback"); }
    CHECK(wait_tip(&S), "the tip shows after the playback");
    CHECK(!S.anim.animating, "...and only then");
    CHECK(S.coach.cur.id == SEEN_FAMILY + K_SENTRY && strstr(S.coach.title, BUILT_NAME[K_SENTRY]) && strstr(S.coach.title, ROLE_SHORT[K_SENTRY]), "the family's title");
    CHECK(strcmp(S.coach.text, "Hits any mouse on it or in the 8 cells around it. Higher levels shoot faster.") == 0, "the Tower Cat text");
    int cx = S.cx, cy = S.cy, moves = S.g.moves, moveAgain = S.canUndo;
    Game before = S.g;
    static const uint16_t KEYS[] = {BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_R, BTN_L, BTN_START, BTN_UP, BTN_RIGHT};
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++) {
        frame(&S, KEYS[i]);
        CHECK(S.coach.active, "only A, B and SELECT leave a tip");
    }
    CHECK(S.cx == cx && S.cy == cy, "input during the tip never moves the cursor");
    CHECK(S.g.moves == moves && S.canUndo == (bool)moveAgain && memcmp(&before, &S.g, sizeof before) == 0 && S.screen == SCR_PLAY && !S.grabbed, "...nor plays, undoes, pauses or ends the day");
    next_tip(&S);
    CHECK(!S.coach.active && S.coach.n == 0, "A closes it");
    CHECK(S.cx == cx && S.cy == cy && !S.grabbed, "the A that closed it did nothing else");
    // Never again: not in this session ...
    coach_once(&S, SEEN_FAMILY + K_SENTRY, 1, 2);
    CHECK(S.coach.n == 0, "a seen tip is not queued again");
    // ... and not after the save is loaded.
    S.wantSave = false;
    CHECK(save3ds_write("build/t_coach.dat", &S), "save");
    CHECK(save3ds_read("build/t_coach.dat", &B) == SAVE_OK, "load");
    session_title(&B);
    session_continue(&B);
    for (int i = 0; i < 20; i++) idle(&B);
    CHECK(!B.coach.active && B.coach.n == 0, "a reloaded session shows none of the tips again");
    coach_once(&B, SEEN_FAMILY + K_SENTRY, 1, 2);
    CHECK(B.coach.n == 0, "the family tip stays seen after a reload");
    // Turning tips back on from the title forgets what was seen.
    session_set_tips(&B, false); session_set_tips(&B, true);
    CHECK(!B.tipsOff && B.seen == 0 && !B.firstMoveDone, "tips on again: all unseen");
}

// Review Focus 4.
static void test_coach_tips_off_keeps_event(void) {
    session_init(&S);
    session_new_game(&S, 1);
    drain(&S);
    S.seen = 0;
    int door = first_door(&S.g);
    CHECK(door >= 0, "this seed has a door");
    coach_once(&S, SEEN_DOOR, door, WALL_ROW);
    S.g.day = 9; S.g.event = EVT_FOG;   // as maybe_start_event does at dawn
    S.wantSave = false;
    idle(&S);
    CHECK(S.coach.active && S.coach.cur.id == SEEN_DOOR, "the door tip is first");
    CHECK(S.coach.n == 1 && S.coach.q[0].id == COACH_EVENT + EVT_FOG, "the event is queued behind it");
    CHECK(!(S.seen & (1u << 15)) && S.seen == (1u << SEEN_DOOR), "the event id is never stored in seen");
    frame(&S, BTN_SELECT);
    CHECK(S.tipsOff == 1, "SELECT turns tips off");
    CHECK(S.wantSave, "...and saves");
    CHECK(S.coach.active && S.coach.cur.id == COACH_EVENT + EVT_FOG, "the event announcement still shows");
    char want[200] = "This week: ";
    strcat(want, EVENT_NAME[EVT_FOG]);
    CHECK(strcmp(S.coach.title, want) == 0, "event title");
    CHECK(strstr(S.coach.text, EVENT_TEXT[EVT_FOG]) && strstr(S.coach.text, " Lasts until the boss on day 14 is beaten."), "event text and when it ends");
    next_tip(&S);
    CHECK(!S.coach.active && S.coach.n == 0, "no door tip follows");
    // With tips already off the announcement shows all the same, and the bounty's percentage is in it.
    session_init(&S);
    session_new_game(&S, 1);
    S.tipsOff = 1;
    S.coach.n = 0;
    S.g.event = EVT_BOUNTY; S.g.bountyPct = 12;
    CHECK(wait_tip(&S) && S.coach.cur.id == COACH_EVENT + EVT_BOUNTY, "tips off: the event still shows");
    CHECK(strstr(S.coach.text, "Chests pay 12% more and you get 1 extra move each day.") != NULL, "Bounty Week's own percentage");
    coach_once(&S, SEEN_MOVES, 0, 0);
    CHECK(S.coach.n == 0, "tips off: no other tip is queued");
}

static void test_coach_night_paused(void) {
    merge_day(&S);
    S.seen = 0;
    coach_once(&S, SEEN_ENEMY + E_GRUNT, 0, 0);
    CHECK(wait_tip(&S), "an enemy tip shows");
    S.g.phase = PH_NIGHT;   // the night begins with the tip still up
    scen_mice(&S.g);
    Game before = S.g;
    uint32_t f0 = S.frameCount;
    for (int i = 0; i < 40; i++) idle(&S);
    CHECK(S.frameCount == f0 + 40, "the session itself runs on (effects, weather and light are stepped by it)");
    CHECK(memcmp(&before, &S.g, sizeof before) == 0, "game_step_night is not called while the tip shows");
    frame(&S, BTN_A);
    CHECK(S.speed == 1 && memcmp(&before, &S.g, sizeof before) == 0, "A at night changes no speed while a tip shows");
    next_tip(&S);
    CHECK(!S.coach.active, "the tip closes");
    for (int i = 0; i < 20; i++) idle(&S);
    CHECK(memcmp(&before, &S.g, sizeof before) != 0, "the night steps again after it");
    // Tips queued during a night wait for the dawn.
    merge_day(&S);
    S.seen = 0;
    S.g.phase = PH_NIGHT; scen_mice(&S.g);
    coach_once(&S, SEEN_ENEMY + E_RUNNER, 0, 0);
    for (int i = 0; i < 5; i++) idle(&S);
    CHECK(!S.coach.active && S.coach.n == 1, "a tip queued at night waits");
}

static void test_coach_spot(void) {
    CHECK(coach_spot(&S).kind == 0 || S.coach.active, "no tip, no spot");
    session_init(&S);
    session_new_game(&S, 1);
    CHECK(coach_spot(&S).kind == 0, "nothing lit before a tip shows");
    wait_tip(&S);
    CHECK(coach_spot(&S).kind == 0, "the welcome lights nothing");
    next_tip(&S);
    CHECK(S.coach.cur.id == SEEN_DOOR, "door tip");
    CoachSpot sp = coach_spot(&S);
    int d = first_door(&S.g);
    CHECK(sp.kind == 1 && sp.x0 == d && sp.x1 == d + 1 && sp.y0 == WALL_ROW && sp.y1 == WALL_ROW + 1, "the door's wall slot");
    next_tip(&S);
    sp = coach_spot(&S);
    CHECK(S.coach.cur.id >= SEEN_ENEMY && sp.kind == 1 && sp.x0 == 0 && sp.x1 == BW && sp.y0 == WATER_ROW && sp.y1 == WATER_ROW + 1, "an enemy tip lights the water lane");
    drain(&S);
    CHECK(coach_spot(&S).kind == 0, "closed: nothing lit");
    // The iceberg tip: its cell.
    S.seen = 0;
    coach_once(&S, SEEN_BLOCK, 4, WATER_ROW);
    wait_tip(&S);
    sp = coach_spot(&S);
    CHECK(sp.kind == 1 && sp.x0 == 4 && sp.x1 == 5 && sp.y0 == WATER_ROW && sp.y1 == WATER_ROW + 1, "the iceberg's cell");
    drain(&S);
    // A family tip: the cat's range as a list of cells.
    merge_day(&S);
    frame(&S, BTN_A); frame(&S, BTN_DOWN);
    CHECK(wait_tip(&S) && S.coach.cur.id == SEEN_FAMILY + K_SENTRY, "the Tower Cat tip");
    int8_t xs[49], ys[49];
    int n = game_range(&S.g, S.coach.cur.x, S.coach.cur.y, xs, ys);
    sp = coach_spot(&S);
    CHECK(S.coach.cur.y >= 0 && n > 0, "the new cat was found on the board");
    CHECK(sp.kind == 2 && sp.nCells == n, "the cat's range, cell by cell");
    bool same = true;
    for (int i = 0; i < n && i < sp.nCells; i++) if (sp.cx[i] != xs[i] || sp.cy[i] != ys[i]) same = false;
    CHECK(same, "the same cells as game_range");
}

static void test_coach_first_move_hint(void) {
    merge_day(&S);
    S.idleFrames = 0;
    int hx, hy, hd;
    CHECK(game_hint(&S.g, &hx, &hy, &hd), "the board has a hint");
    S.cx = 0; S.cy = 0;
    for (int i = 0; i < 148; i++) idle(&S);
    CHECK(S.hintDir == -1 && S.cx == 0, "no hint before 150 idle frames");
    idle(&S); idle(&S);
    CHECK(S.hintDir == hd && S.cx == hx && S.cy == hy, "after 150 idle frames the cursor goes to the move to make");
    frame(&S, BTN_RIGHT);
    CHECK(S.hintDir == -1, "a key clears the hint");
    // Not with tips off, nor after the first move.
    merge_day(&S);
    S.idleFrames = 0; S.cx = 0; S.cy = 0; S.tipsOff = 1;
    for (int i = 0; i < 200; i++) idle(&S);
    CHECK(S.hintDir == -1 && S.cx == 0, "tips off: no hint");
    merge_day(&S);
    S.idleFrames = 0; S.cx = 0; S.cy = 0; S.firstMoveDone = 1;
    for (int i = 0; i < 200; i++) idle(&S);
    CHECK(S.hintDir == -1 && S.cx == 0, "after the first move: no hint");
    // A tip on show does not count as idle time.
    merge_day(&S);
    S.seen = 0; S.idleFrames = 0; S.cx = 0; S.cy = 0;
    coach_once(&S, SEEN_MOVES, 0, 0);
    CHECK(wait_tip(&S), "a tip");
    for (int i = 0; i < 200; i++) idle(&S);
    CHECK(S.hintDir == -1 && S.cx == 0, "no hint while a tip is up");
}

static void test_coach_dawn_triggers(void) {
    merge_day(&S);
    S.seen = 0;
    frame(&S, BTN_R); frame(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT, "night");
    scen_endnight(&S.g);
    S.tookDamage = true;
    for (int i = 0; i < 200 && S.g.phase == PH_NIGHT; i++) idle(&S);
    CHECK(S.g.phase == PH_DAY, "dawn");
    CHECK(S.seen & (1u << SEEN_MOVES), "the moves tip at the first dawn");
    CHECK(S.seen & (1u << SEEN_HEAL), "the heal tip after damage");
    CHECK(wait_tip(&S) && S.coach.cur.id == SEEN_MOVES, "the moves tip shows first");
    CHECK(strcmp(S.coach.title, "Moves each day") == 0, "its title");
}

int test_coach_run(void) {
    failures = 0;
    test_coach_new_game();
    test_coach_waits_and_shows_once();
    test_coach_tips_off_keeps_event();
    test_coach_night_paused();
    test_coach_spot();
    test_coach_first_move_hint();
    test_coach_dawn_triggers();
    return failures;
}

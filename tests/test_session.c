// Host-side tests for the 3DS game flow (Session): driven only through session_frame.
#include "session.h"
#include "layout.h"
#include "texts.h"
#include "../tests/scenarios.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Session S;

static void frame(Session *s, uint16_t pressed, uint8_t touch) {
    Input in = {pressed, pressed, pressed, touch};
    session_frame(s, &in);
}
static void press(Session *s, uint16_t b) { frame(s, b, TA_NONE); }
static void tap(Session *s, uint8_t t) { frame(s, 0, t); }
static void idle(Session *s) { frame(s, 0, TA_NONE); }
// Day input waits while a move plays on the board (as on the GBA): wait it out.
static void settle(Session *s) { for (int i = 0; i < 300 && s->anim.animating; i++) idle(s); }

// A board where a swap of (1,1) and (2,1) matches nothing, 10 moves, day phase, cursor on (1,1).
static void quiet_day(Session *s, int moves) {
    session_init(s);
    session_new_game(s, 1); (s)->coach.n = 0;   // (the opening tips are the coach tests' business)
    s->wantSave = false;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) s->g.board[y][x] = (Tile){(uint16_t)(1000 + y * BW + x), (uint8_t)((x + 2 * y) % 5), 0};
    s->g.moves = (int16_t)moves;
    s->cx = 1; s->cy = 1;
    boardanim_sync(&s->anim, &s->g);
}
static void push_right(Session *s) { press(s, BTN_A); press(s, BTN_RIGHT); }

static void test_push_uses_a_move(void) {
    quiet_day(&S, 10);
    push_right(&S);
    CHECK(S.g.moves == 9, "a push costs one move");
    CHECK(S.canUndo, "push can be undone");
    CHECK(S.wantSave, "push saves");
    CHECK(S.cx == 2 && S.cy == 1, "cursor follows the tile");
    CHECK(S.firstMoveDone, "first move recorded");
}

static void test_undo_restores(void) {
    quiet_day(&S, 10);
    press(&S, BTN_A);
    Game before = S.g;
    press(&S, BTN_RIGHT);
    CHECK(memcmp(&before, &S.g, sizeof before) != 0, "push changed the game");
    settle(&S);
    press(&S, BTN_L);
    CHECK(memcmp(&before, &S.g, sizeof before) == 0, "undo restores the game exactly");
    CHECK(!S.canUndo, "undo used up");
    CHECK(strcmp(S.msg, "Move undone.") == 0, "undo message");
    CHECK(S.cx == 1 && S.cy == 1, "cursor back");
    settle(&S);
    press(&S, BTN_L);
    CHECK(strcmp(S.msg, "Nothing to undo.") == 0, "second undo message");
}

static void test_r_twice_starts_night(void) {
    quiet_day(&S, 10);
    press(&S, BTN_R);
    CHECK(S.confirmEnd, "first R asks");
    CHECK(strcmp(S.msg, "R or tap again to start the night") == 0, "confirm message (R or the touch button)");
    CHECK(S.g.phase == PH_DAY, "still day");
    press(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT, "second R starts the night");
    CHECK(S.speed == 1, "night starts at 1x");
}

static void test_auto_night(void) {
    quiet_day(&S, 0);
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) S.g.board[y][x].kind = (uint8_t)((x + y) % 4);
    for (int i = 0; i < 50; i++) { idle(&S); CHECK(S.g.phase == PH_DAY, "night waits 50 frames"); }
    idle(&S);
    CHECK(S.g.phase == PH_NIGHT, "night starts on the 51st frame");
}

static void test_speed_cycles(void) {
    quiet_day(&S, 0);
    press(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT, "at night");
    press(&S, BTN_A); CHECK(S.speed == 2, "1 -> 2");
    press(&S, BTN_A); CHECK(S.speed == 4, "2 -> 4");
    press(&S, BTN_A); CHECK(S.speed == 1, "4 -> 1");
}

static void test_night_speed4_events_fit(void) {
    quiet_day(&S, 0);
    press(&S, BTN_R);
    scen_mixed(&S.g);   // a row of each kind of cat, levels I-IV
    scen_mice(&S.g);
    // A crowd on top of scen_mice: weak mice (so many die in the same frames) all along the board.
    for (int i = 0; i < 60; i++) {
        int32_t hp = (i % 2 ? 1 : 60) * 256;
        S.g.enemies[S.g.nEnemies++] = (Enemy){(int32_t)((1.0 + (i * 7) % 40 / 10.0) * 65536), hp, hp,
                                              (uint16_t)(1000 + i), (uint8_t)(i % 3), (uint8_t)(i % BW), 0, 0};
    }
    S.g.hearts = S.g.maxHearts = 30000;   // the base survives, so the night ends at dawn
    press(&S, BTN_A); press(&S, BTN_A);
    CHECK(S.speed == 4, "4x");
    int overs = 0, frames = 0, maxEv = 0, shots = 0, died = 0;
    while (S.g.phase == PH_NIGHT && frames++ < 100000) {
        idle(&S);
        if (S.nFrameEvents > maxEv) maxEv = S.nFrameEvents;
        for (int i = 0; i < S.nFrameEvents; i++) {
            if (S.frameEvents[i].type == CE_NIGHT_OVER) overs++;
            if (S.frameEvents[i].type == CE_SHOT) shots++;
            if (S.frameEvents[i].type == CE_DIED) died++;
        }
    }
    printf("night at 4x: %d frames, max %d events in a frame, %d shots, %d deaths\n", frames, maxEv, shots, died);
    CHECK(S.g.phase != PH_NIGHT && S.g.phase != PH_OVER, "night ended at dawn");
    CHECK(shots > 0 && died > 0, "the night had real combat");
    // Observed peak is 24 (the same night at 1x averages about 0.5 events a frame): a heavy 4x frame, not an empty night.
    CHECK(maxEv >= 16, "a 4x frame carries a heavy combat load");
    CHECK(overs == 1, "exactly one night-over event");
}

// The cats cheer at the dawn of a night that never touched the wall, and flinch when it was touched.
static void test_night_reactions(void) {
    quiet_day(&S, 0);
    press(&S, BTN_R);
    scen_endnight(&S.g);
    for (int i = 0; i < 400 && S.g.phase == PH_NIGHT; i++) idle(&S);
    CHECK(S.g.phase != PH_NIGHT && S.night.cheer != 0 && S.night.flinch == 0, "a night without damage ends in a cheer");
    CHECK(!S.tookDamage, "and the next night starts clean");

    quiet_day(&S, 0);
    press(&S, BTN_R);
    scen_endnight(&S.g);
    S.g.hearts = S.g.maxHearts = 30000;
    S.g.enemies[S.g.nEnemies++] = (Enemy){1 * 65536 / 4, 60 * 256, 60 * 256, 7, E_GRUNT, 3, 0, 0};   // right at the wall
    S.g.nextSpawn = 0;
    for (int i = 0; i < 2000 && S.g.phase == PH_NIGHT; i++) idle(&S);
    CHECK(S.g.phase != PH_NIGHT && S.night.flinch != 0, "a mouse biting the wall makes the cats flinch");
    CHECK(S.night.cheer == 0, "a night with damage ends without a cheer");
}

static void test_touch_matches_buttons(void) {
    // Undo while holding a tile: ignored, like L.
    quiet_day(&S, 10);
    press(&S, BTN_A);
    tap(&S, TA_UNDO);
    CHECK(S.grabbed && S.g.moves == 10 && S.msg[0] == 0, "undo ignored while holding");
    press(&S, BTN_RIGHT);
    settle(&S);
    tap(&S, TA_UNDO);
    CHECK(S.g.moves == 10 && !S.canUndo && strcmp(S.msg, "Move undone.") == 0, "touch undo undoes");
    settle(&S);
    tap(&S, TA_UNDO);
    CHECK(strcmp(S.msg, "Nothing to undo.") == 0, "touch undo with nothing");
    // Night needs two taps.
    tap(&S, TA_NIGHT);
    CHECK(S.confirmEnd && S.g.phase == PH_DAY, "first night tap asks");
    CHECK(strcmp(S.msg, "R or tap again to start the night") == 0, "the tap's confirm message names the tap too");
    tap(&S, TA_NIGHT);
    CHECK(S.g.phase == PH_NIGHT, "second night tap starts it");
    // Speed buttons: night only.
    tap(&S, TA_SPEED4); CHECK(S.speed == 4, "touch 4x");
    tap(&S, TA_SPEED2); CHECK(S.speed == 2, "touch 2x");
    tap(&S, TA_SPEED1); CHECK(S.speed == 1, "touch 1x");
    quiet_day(&S, 10);
    tap(&S, TA_SPEED4);
    CHECK(S.speed == 1 && S.g.phase == PH_DAY, "speed ignored by day");
    // Menu button pauses and resumes.
    tap(&S, TA_MENU); CHECK(S.screen == SCR_PAUSE, "menu pauses");
    tap(&S, TA_MENU); CHECK(S.screen == SCR_PLAY, "menu resumes");
}

static void test_saves_at_gba_points(void) {
    quiet_day(&S, 10);
    press(&S, BTN_RIGHT); press(&S, BTN_DOWN); press(&S, BTN_LEFT);
    CHECK(!S.wantSave, "cursor moves don't save");
    quiet_day(&S, 10);
    push_right(&S); CHECK(S.wantSave, "push saves");
    settle(&S);
    S.wantSave = false;
    press(&S, BTN_L); CHECK(S.wantSave, "undo saves");
    // Open a chest.
    quiet_day(&S, 10);
    S.g.board[1][1].kind = K_CACHE; S.g.board[1][1].tier = 1;
    press(&S, BTN_A); press(&S, BTN_A);
    CHECK(S.wantSave && S.g.moves > 10, "opening a chest saves");
    // Choose a reward, then place it.
    quiet_day(&S, 10);
    S.g.phase = PH_PERK; S.g.nOffered = 1;
    S.g.offered[0] = (Offer){P_PLACE, K_SENTRY, 2};
    press(&S, BTN_A);
    CHECK(S.g.phase == PH_PLACE && S.wantSave, "choosing a reward saves");
    S.wantSave = false;
    press(&S, BTN_A);
    CHECK(S.wantSave, "placing saves");
    // Dawn.
    quiet_day(&S, 0);
    press(&S, BTN_R);
    scen_endnight(&S.g);
    S.wantSave = false;
    for (int i = 0; i < 1000 && S.g.phase == PH_NIGHT; i++) idle(&S);
    CHECK(S.g.phase != PH_NIGHT && S.wantSave, "dawn saves");
}

static void test_reward_and_place_flow(void) {
    quiet_day(&S, 10);
    S.g.phase = PH_PERK; S.g.nOffered = 1;
    S.g.offered[0] = (Offer){P_PLACE, K_SENTRY, 2};
    S.cx = 0; S.cy = 0;
    press(&S, BTN_A);
    CHECK(S.g.phase == PH_PLACE, "reward leads to placing");
    CHECK(S.cx == 3 && S.cy == 3, "cursor starts at (3,3)");
    S.g.board[4][1] = (Tile){0, 0, 0};   // an empty cell
    press(&S, BTN_DOWN); press(&S, BTN_LEFT); press(&S, BTN_LEFT);
    CHECK(S.cx == 1 && S.cy == 4, "cursor moved to the empty cell");
    press(&S, BTN_A);
    CHECK(S.g.phase == PH_DAY, "back to day");
    CHECK(S.g.board[4][1].id != 0 && S.g.board[4][1].kind == K_SENTRY && S.g.board[4][1].tier == 2, "piece placed");
    CHECK(strcmp(S.msg, "Placed!") == 0, "placed message");
}

static void test_touch_picks_reward(void) {
    quiet_day(&S, 10);
    S.g.phase = PH_PERK; S.g.nOffered = 2;
    S.g.offered[0] = (Offer){P_EXTRA_MOVES, 0, 0};
    S.g.offered[1] = (Offer){P_PLACE, K_LANCER, 1};
    tap(&S, TA_PERK1);
    CHECK(S.g.phase == PH_PERK && S.perkSel == 1, "the first tap on an offer only selects it");
    tap(&S, TA_PERK1);
    CHECK(S.g.phase == PH_PLACE && S.g.pending.kind == K_LANCER, "a tap on the selected offer picks it");
}

static void test_game_over_records_run(void) {
    quiet_day(&S, 10);
    S.g.phase = PH_OVER; S.g.day = 12;
    int16_t runs[5] = {20, 10, 0, 0, 0};
    memcpy(S.runs, runs, sizeof runs);
    idle(&S);
    CHECK(S.runs[0] == 20 && S.runs[1] == 12 && S.runs[2] == 10 && S.runs[3] == 0, "run recorded in order");
    CHECK(S.overRecorded && S.wantSave, "recorded and saved");
    idle(&S);
    CHECK(S.runs[2] == 10 && S.runs[3] == 0, "recorded once");
    press(&S, BTN_A);
    CHECK(S.screen == SCR_TITLE && !S.hasGame, "A returns to the title without a run");
    CHECK(S.titleSel == TI_NEW, "title starts on New Game");
}

static void test_title_and_pause(void) {
    session_init(&S);
    CHECK(S.screen == SCR_TITLE && S.titleSel == TI_NEW, "starts on the title");
    press(&S, BTN_UP); CHECK(S.titleSel == TI_NEW, "no Continue without a run");
    tap(&S, TA_TITLE0 + TI_CONTINUE); CHECK(S.screen == SCR_TITLE, "continue ignored without a run");
    tap(&S, TA_TITLE0 + TI_NEW);
    CHECK(S.screen == SCR_PLAY && S.hasGame && S.wantSave && S.g.phase == PH_DAY, "new game starts");
    press(&S, BTN_START); CHECK(S.screen == SCR_PAUSE, "pause");
    press(&S, BTN_SELECT); CHECK(S.tipsOff && S.screen == SCR_PLAY && strcmp(S.msg, "Tips off") == 0, "select toggles tips");
    press(&S, BTN_START); press(&S, BTN_L); CHECK(S.musicOff, "L toggles music");
    press(&S, BTN_R); CHECK(S.screen == SCR_HELP && S.helpPage == 0, "R opens help");
    press(&S, BTN_B); CHECK(S.screen == SCR_PAUSE, "B closes help back to pause");
    S.wantSave = false;
    press(&S, BTN_B);
    CHECK(S.screen == SCR_TITLE && S.hasGame && S.wantSave && S.titleSel == TI_CONTINUE, "B leaves to the title with a run");
    tap(&S, TA_TITLE0 + TI_CONTINUE); CHECK(S.screen == SCR_PLAY, "continue resumes");
}

// The gallery: SELECT on the title opens it; LEFT/RIGHT turn the page and stop at both ends; R swaps in the crowd and
// L the idle mode without moving the page; B leaves.
static void test_gallery_pages(void) {
    session_init(&S);
    press(&S, BTN_SELECT); CHECK(S.screen == SCR_SAMPLE && S.samplePage == 0, "SELECT opens the gallery on page 1");
    press(&S, BTN_LEFT); CHECK(S.samplePage == 0, "no page before the first");
    for (int i = 0; i < SAMPLE_PAGES - 1; i++) { press(&S, BTN_RIGHT); CHECK(S.samplePage == i + 1, "RIGHT turns the page"); }
    press(&S, BTN_RIGHT); CHECK(S.samplePage == SAMPLE_PAGES - 1 && SAMPLE_PAGES == 8, "no page past the Effects");
    press(&S, BTN_LEFT); CHECK(S.samplePage == SAMPLE_PAGES - 2, "LEFT turns back");
    press(&S, BTN_R); CHECK(S.sampleCrowd && S.samplePage == SAMPLE_PAGES - 2, "R shows the crowd, keeping the page");
    press(&S, BTN_R); CHECK(!S.sampleCrowd, "R again leaves the crowd");
    bool idle0 = S.idleFull; press(&S, BTN_L); CHECK(S.idleFull != idle0, "L switches idle");
    press(&S, BTN_A); CHECK(S.samplePop > S.frameCount - 1, "A replays the pop");
    press(&S, BTN_B); CHECK(S.screen == SCR_TITLE, "B back to the title");
}

// The gallery's effects page: A plays the effects in turn through the game's own code, UP/DOWN cycle the event weather,
// the run is never touched, and leaving the page leaves no effect or shake behind.
static void open_fx_page(Session *s) {
    session_init(s);
    press(s, BTN_SELECT);
    for (int i = 0; i < SAMPLE_PAGES - 1; i++) press(s, BTN_RIGHT);
}
static void test_fx_page(void) {
    open_fx_page(&S);
    CHECK(S.samplePage == SAMPLE_PAGE_FX && SAMPLE_PAGE_FX == SAMPLE_PAGES - 1, "the effects page is the last");
    CHECK(S.fx.n == 0 && S.fxNext == 0 && S.fxShown == 0 && S.fxEvent == 0, "it opens clean");
    // Every effect, in turn: A plays it and something shows (a particle, a flipbook, a shake, a flash or a board in motion).
    for (int e = 0; e < FXE_COUNT; e++) {
        CHECK(S.fxNext == e, "A plays them in order");
        press(&S, BTN_A);
        CHECK(S.fxShown == e + 1 && S.fxNext == (e + 1) % FXE_COUNT, "the page names what it played and what is next");
        bool seen = false;
        for (int i = 0; i < 40 && !seen; i++) {
            float dx, dy;
            fx_shake_offset(&S.fx, S.frameCount + 1, &dx, &dy);
            for (int k = 0; k < FX_FLIPS; k++) seen |= S.fx.f[k].live != 0;
            seen |= S.fx.n > 0 || dx != 0 || dy != 0 || S.anim.animating || fx_flash_alpha(&S.fx, S.frameCount + 1) > 0;
            idle(&S);
        }
        CHECK(seen, "each effect shows something");
        for (int i = 0; i < 120; i++) idle(&S);   // let it finish
        CHECK(S.samplePage == SAMPLE_PAGE_FX && S.screen == SCR_SAMPLE, "still on the page");
    }
    CHECK(S.fxNext == 0, "the list wraps");
    // The same effects as the game: a toss makes the splash flipbook, the Rat King makes the flash and the hard shake.
    press(&S, BTN_A); press(&S, BTN_A); press(&S, BTN_A); press(&S, BTN_A);   // merge, chest, bonus, toss
    bool splash = false;
    for (int i = 0; i < 40; i++) { for (int k = 0; k < FX_FLIPS; k++) splash |= S.fx.f[k].live && S.fx.f[k].kind == FXF_SPLASH; idle(&S); }
    CHECK(splash, "the toss plays the game's splash");
    S.fxNext = FXE_BURST; press(&S, BTN_A);
    CHECK(fx_flash_alpha(&S.fx, S.frameCount + 1) > 0, "the Rat King burst flashes");
    CHECK(S.fxGame.phase == PH_NIGHT, "a night effect stages a night");
    // UP/DOWN cycle the event (none, then each), wrapping, and the stage game and the weather follow.
    open_fx_page(&S);
    press(&S, BTN_DOWN); CHECK(S.fxEvent == 1 && S.fxGame.event == 1, "DOWN: the first event");
    for (int i = 1; i < EVT_COUNT - 1; i++) press(&S, BTN_DOWN);
    CHECK(S.fxEvent == EVT_COUNT - 1, "DOWN reaches the last event");
    press(&S, BTN_DOWN); CHECK(S.fxEvent == 0, "DOWN wraps to none");
    press(&S, BTN_UP); CHECK(S.fxEvent == EVT_COUNT - 1, "UP wraps back");
    S.fxEvent = EVT_STORM; press(&S, BTN_DOWN); press(&S, BTN_UP);
    for (int i = 0; i < 30; i++) idle(&S);
    CHECK(S.weather.event == EVT_STORM && S.fx.n > 0, "the event's weather runs on the page");
    // The run is never touched.
    session_init(&S);
    session_new_game(&S, 9); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    S.wantSave = false;
    Game before = S.g;
    session_title(&S);
    press(&S, BTN_SELECT);
    for (int i = 0; i < SAMPLE_PAGES - 1; i++) press(&S, BTN_RIGHT);
    for (int e = 0; e < FXE_COUNT; e++) { press(&S, BTN_A); for (int i = 0; i < 20; i++) idle(&S); }
    press(&S, BTN_DOWN);
    CHECK(memcmp(&before, &S.g, sizeof before) == 0, "the page leaves the run alone");
}

static void test_fx_page_leaves_nothing(void) {
    float dx, dy;
    for (int how = 0; how < 3; how++) {   // LEFT (to the page before), B (to the title), START
        open_fx_page(&S);
        S.fxEvent = EVT_STORM - 1; press(&S, BTN_DOWN);
        S.fxNext = FXE_BURST; press(&S, BTN_A);   // flash, shake, sparks
        for (int i = 0; i < 5; i++) idle(&S);
        CHECK(S.fx.n > 0, "effects are live on the page");
        fx_shake_offset(&S.fx, S.frameCount + 1, &dx, &dy);
        CHECK(dx != 0 || dy != 0 || S.fx.shakeAmp > 0, "and the room is shaking");
        press(&S, how == 0 ? BTN_LEFT : how == 1 ? BTN_B : BTN_START);
        CHECK(S.fx.n == 0 && S.fx.shakeAmp == 0 && fx_flash_alpha(&S.fx, S.frameCount + 1) == 0, "leaving clears every effect, the shake and the flash");
        for (int k = 0; k < FX_FLIPS; k++) CHECK(!S.fx.f[k].live, "no flipbook left");
        CHECK(S.weather.event == 0, "and the weather");
        CHECK(S.light.night == 0 && !S.anim.animating, "the light and the board display are the run's again");
        for (int i = 0; i < 30; i++) idle(&S);
        CHECK(S.fx.n == 0, "nothing starts up again off the page");
    }
    // Coming back through the gallery on the same page starts clean.
    open_fx_page(&S);
    press(&S, BTN_B);
    press(&S, BTN_SELECT);
    CHECK(S.samplePage == SAMPLE_PAGE_FX && S.fx.n == 0 && S.fxShown == 0 && S.fxEvent == 0, "reopening the page: clean");
}

// Each pause touch button does exactly what its button does: the whole Session must come out the same.
static Session T;
static void test_pause_touch_matches_buttons(void) {
    static const uint16_t BUTTON[PAUSE_ITEMS] = {BTN_A, BTN_R, BTN_L, BTN_SELECT, BTN_B};
    for (int i = 0; i < PAUSE_ITEMS; i++) {
        quiet_day(&S, 10);
        press(&S, BTN_START);
        CHECK(S.screen == SCR_PAUSE, "paused");
        S.wantSave = false;
        memcpy(&T, &S, sizeof S);
        press(&S, BUTTON[i]);
        tap(&T, (uint8_t)(TA_TITLE0 + i));
        CHECK(S.screen != SCR_PAUSE || i == PI_MUSIC, "the button left the pause menu (music stays)");
        CHECK(T.screen == S.screen && T.musicOff == S.musicOff && T.tipsOff == S.tipsOff &&
              T.wantSave == S.wantSave && T.hasGame == S.hasGame && T.helpPage == S.helpPage &&
              T.helpReturn == S.helpReturn && T.titleSel == S.titleSel && !strcmp(T.msg, S.msg), "touch matches the button");
        CHECK(memcmp(&T, &S, sizeof S) == 0, "touch leaves the same Session as the button");
    }
    // Out-of-range pause items do nothing.
    quiet_day(&S, 10);
    press(&S, BTN_START);
    memcpy(&T, &S, sizeof S);
    tap(&T, (uint8_t)(TA_TITLE0 + PAUSE_ITEMS));
    CHECK(T.screen == SCR_PAUSE && T.musicOff == S.musicOff && T.tipsOff == S.tipsOff, "no item past the last");
}

static void test_title_after_load(void) {
    session_init(&S);
    S.hasGame = true;
    session_title(&S);
    CHECK(S.screen == SCR_TITLE && S.titleSel == TI_CONTINUE, "a loaded run selects Continue");
    S.hasGame = false;
    session_title(&S);
    CHECK(S.titleSel == TI_NEW, "no run selects New Game");
}

// Every settings toggle is a save point, as the GBA's save_write calls: the app writes only at save points.
static void test_settings_toggles_save(void) {
    static const int TITLE_TOGGLES[3] = {TI_TIPS, TI_SOUND, TI_MUSIC};
    for (int i = 0; i < 3; i++) {
        session_init(&S);
        S.titleSel = (uint8_t)TITLE_TOGGLES[i];
        S.wantSave = false;
        uint8_t before[3] = {S.tipsOff, S.soundOff, S.musicOff};
        press(&S, BTN_A);
        CHECK(S.wantSave, "title toggle (A) saves");
        CHECK(before[0] != S.tipsOff || before[1] != S.soundOff || before[2] != S.musicOff, "title toggle changed a setting");
        session_init(&S);
        S.wantSave = false;
        tap(&S, (uint8_t)(TA_TITLE0 + TITLE_TOGGLES[i]));
        CHECK(S.wantSave, "title toggle (touch) saves");
    }
    static const uint16_t PAUSE_TOGGLES[2] = {BTN_L, BTN_SELECT};   // music, tips (the GBA pause has no sound toggle)
    static const int PAUSE_ITEMS_T[2] = {PI_MUSIC, PI_TIPS};
    for (int i = 0; i < 2; i++) {
        quiet_day(&S, 10);
        press(&S, BTN_START);
        S.wantSave = false;
        press(&S, PAUSE_TOGGLES[i]);
        CHECK(S.wantSave, "pause toggle (button) saves");
        quiet_day(&S, 10);
        press(&S, BTN_START);
        S.wantSave = false;
        tap(&S, (uint8_t)(TA_TITLE0 + PAUSE_ITEMS_T[i]));
        CHECK(S.wantSave, "pause toggle (touch) saves");
    }
    // Starting the night is not a save point (the GBA's start_night doesn't save): a quit mid-night resumes the day.
    quiet_day(&S, 10);
    press(&S, BTN_R); press(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT && !S.wantSave, "the night starts without a save");
}

static void test_rank(void) {
    session_init(&S);
    S.runs[0] = 30;
    CHECK(session_rank(&S, 100000) == 1, "best of all");
    CHECK(session_rank(&S, 30) >= 1, "rank is at least 1");
    int r5 = session_rank(&S, 5);
    S.runs[1] = 6;
    CHECK(session_rank(&S, 5) == r5 + 1, "a better run pushes the rank down");
}

static void test_layout(void) {
    CHECK(cell_x(0) == 88 && cell_x(6) == 280, "columns");
    CHECK(cell_y(WALL_ROW) == 0 && cell_y(0) == 22 && cell_y(4) == 150, "rows");
    CHECK(cell_y(WATER_ROW) == FY0 + 5 * CELLPX + SHOREH - 8, "water row");
    CHECK(depth_y(0) == 22, "depth 0");
    CHECK(depth_y(5 << 16) == 182, "shore line");
    CHECK(cell_x(6) + CELLPX <= 312, "board fits");
}

// The Circle Pad steers in one direction at a time: the dominant axis past the deadzone.
static void test_stick_dirs(void) {
    CHECK(input_stick_dirs(0, 0) == 0, "centred stick: nothing");
    CHECK(input_stick_dirs(STICK_DEADZONE - 1, 0) == 0 && input_stick_dirs(0, -(STICK_DEADZONE - 1)) == 0, "inside the deadzone");
    CHECK(input_stick_dirs(STICK_DEADZONE, 0) == BTN_RIGHT, "right");
    CHECK(input_stick_dirs(-STICK_DEADZONE, 0) == BTN_LEFT, "left");
    CHECK(input_stick_dirs(0, STICK_DEADZONE) == BTN_UP, "up (the Circle Pad's y grows upward)");
    CHECK(input_stick_dirs(0, -STICK_DEADZONE) == BTN_DOWN, "down");
    CHECK(input_stick_dirs(120, 90) == BTN_RIGHT, "diagonal, mostly right: right only");
    CHECK(input_stick_dirs(-60, -140) == BTN_DOWN, "diagonal, mostly down: down only");
    CHECK(input_stick_dirs(-100, 110) == BTN_UP, "diagonal, mostly up: up only");
    for (int dx = -156; dx <= 156; dx += 12)
        for (int dy = -156; dy <= 156; dy += 12) {
            uint16_t d = input_stick_dirs(dx, dy);
            CHECK(d == 0 || d == BTN_UP || d == BTN_DOWN || d == BTN_LEFT || d == BTN_RIGHT, "never two directions");
        }
}

// The title menu is drawn as a grid of TITLE_COLS columns, in item order: UP/DOWN move a row, LEFT/RIGHT a column.
static void test_title_grid_nav(void) {
    session_init(&S);
    S.hasGame = true; session_title(&S);
    CHECK(S.titleSel == TI_CONTINUE, "starts on Continue");
    press(&S, BTN_DOWN); CHECK(S.titleSel == TI_CONTINUE + TITLE_COLS, "DOWN moves one row");
    press(&S, BTN_DOWN); CHECK(S.titleSel == TI_CONTINUE + 2 * TITLE_COLS, "DOWN again");
    press(&S, BTN_DOWN); CHECK(S.titleSel == TI_CONTINUE + 2 * TITLE_COLS, "DOWN stops at the last row");
    press(&S, BTN_RIGHT); CHECK(S.titleSel == TI_CONTINUE + 2 * TITLE_COLS + 1, "RIGHT moves one column");
    press(&S, BTN_RIGHT); CHECK(S.titleSel == TI_CONTINUE + 2 * TITLE_COLS + 1, "RIGHT stops at the row's end");
    press(&S, BTN_UP); CHECK(S.titleSel == TI_CONTINUE + TITLE_COLS + 1, "UP moves one row");
    press(&S, BTN_LEFT); CHECK(S.titleSel == TI_CONTINUE + TITLE_COLS, "LEFT moves one column");
    press(&S, BTN_LEFT); CHECK(S.titleSel == TI_CONTINUE + TITLE_COLS, "LEFT stops at the row's start");
    press(&S, BTN_UP); CHECK(S.titleSel == TI_CONTINUE, "UP to Continue with a run");
    press(&S, BTN_UP); CHECK(S.titleSel == TI_CONTINUE, "UP stops at the top");
    // Without a run, Continue is skipped.
    session_init(&S);
    CHECK(S.titleSel == TI_NEW, "starts on New game");
    press(&S, BTN_LEFT); CHECK(S.titleSel == TI_NEW, "LEFT can't reach Continue without a run");
    press(&S, BTN_UP); CHECK(S.titleSel == TI_NEW, "UP can't reach Continue without a run");
    S.titleSel = TI_HELP;
    press(&S, BTN_UP); CHECK(S.titleSel == TI_NEW, "UP from under Continue skips to New game");
    S.titleSel = TI_TIPS;
    press(&S, BTN_UP); CHECK(S.titleSel == TI_NEW, "UP from under New game");
    for (int i = 0; i < TITLE_ITEMS; i++) {
        uint16_t dirs[4] = {BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT};
        for (int d = 0; d < 4; d++) {
            session_init(&S);
            S.titleSel = (uint8_t)(i < TI_NEW ? TI_NEW : i);
            press(&S, dirs[d]);
            CHECK(S.titleSel >= TI_NEW && S.titleSel < TITLE_ITEMS, "selection stays on an item it may use");
        }
    }
}

// The GBA announces a new weekly event even with tips off (coach_force): a modal box with its name, text and how long it lasts.
static void test_event_start_announced(void) {
    for (int tips = 0; tips < 2; tips++) {
        quiet_day(&S, 10);
        S.tipsOff = (uint8_t)tips;
        S.g.day = 9;
        S.g.event = EVT_FOG;   // as maybe_start_event does at dawn
        idle(&S);
        CHECK(S.coach.active && S.coach.cur.id == COACH_EVENT + EVT_FOG, "event start: the coach announces it");
        CHECK(strstr(S.coach.title, EVENT_NAME[EVT_FOG]) != NULL, "event start: the title names the event");
        CHECK(strstr(S.coach.text, EVENT_TEXT[EVT_FOG]) != NULL, "event start: the box has the event's text");
        CHECK(strstr(S.coach.text, "day 14") != NULL, "event start: until the boss on day 14");
    }
    quiet_day(&S, 10);
    S.g.event = EVT_BOUNTY; S.g.bountyPct = 12;
    idle(&S);
    CHECK(strstr(S.coach.title, "Bounty Week") && strstr(S.coach.text, "12% more"), "Bounty Week says its own percentage");
    S.coach.active = false;
    // Its end is announced as before.
    S.g.event = EVT_NONE;
    idle(&S);
    CHECK(strcmp(S.msg, "Bounty Week is over") == 0, "event end message");
}

// A banner from the night (the speed) doesn't carry over onto the reward screen: the GBA shows none there.
static void test_reward_drops_night_banner(void) {
    quiet_day(&S, 0);
    S.g.day = 7;
    press(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT, "boss night");
    scen_mixed(&S.g);
    scen_boss(&S.g);
    S.g.hearts = S.g.maxHearts = 30000;
    press(&S, BTN_A); press(&S, BTN_A);   // Speed 4x
    for (int i = 0; i < 5000 && S.g.phase == PH_NIGHT; i++) { S.msgTimer = 150; idle(&S); }
    CHECK(S.g.phase == PH_PERK, "the boss night ends in a reward");
    CHECK(S.msgTimer == 0, "no stale speed banner on the reward screen");
    // Dawn after an ordinary night keeps its message.
    quiet_day(&S, 0);
    press(&S, BTN_R);
    scen_endnight(&S.g);
    for (int i = 0; i < 1000 && S.g.phase == PH_NIGHT; i++) idle(&S);
    CHECK(S.g.phase == PH_DAY && S.msgTimer > 0 && strstr(S.msg, "moves"), "dawn message kept");
}

// Review Focus 2: the effects never outlive the screen they belong to.
static void storm_night_with_deaths(Session *s) {
    quiet_day(s, 10);
    s->g.event = EVT_STORM; s->lastEvent = EVT_STORM;
    press(s, BTN_R); press(s, BTN_R);   // end the day: night
    scen_mice(&s->g);
    for (int i = 0; i < 200; i++) idle(s);
}
static void test_fx_reset_on_screen_change(void) {
    float dx, dy;
    storm_night_with_deaths(&S);
    CHECK(S.g.phase == PH_NIGHT, "the storm night is on");
    CHECK(S.fx.n > 0, "the storm night has particles");
    session_title(&S);
    CHECK(S.fx.n == 0, "the title clears every effect");
    storm_night_with_deaths(&S);
    session_new_game(&S, 5); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    CHECK(S.fx.n == 0 && !S.weather.event, "a new game clears every effect");
    // Night start: only the shake goes; the weather keeps its state.
    quiet_day(&S, 10);
    S.g.event = EVT_STORM; S.lastEvent = EVT_STORM;
    for (int i = 0; i < 30; i++) idle(&S);
    int rain = S.fx.n;
    fx_shake(&S.fx, 4, 60, S.frameCount + 1);
    fx_shake_offset(&S.fx, S.frameCount + 2, &dx, &dy);
    CHECK(dx != 0 || dy != 0, "the shake shakes");
    press(&S, BTN_R); press(&S, BTN_R);
    fx_shake_offset(&S.fx, S.frameCount + 1, &dx, &dy);
    CHECK(S.g.phase == PH_NIGHT && dx == 0 && dy == 0, "night start clears the shake");
    CHECK(rain > 0 && S.fx.n > 0, "night start leaves the rain alone");
}

static void test_light_follows_the_game(void) {
    session_init(&S);
    session_new_game(&S, 3); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    CHECK(light_level(&S.light, S.frameCount) == 0.0f && light_level(&S.light, S.frameCount + 1) == 0.0f, "a new game starts in plain day");
    quiet_day(&S, 10);
    press(&S, BTN_R); press(&S, BTN_R);
    CHECK(S.g.phase == PH_NIGHT, "night");
    float l0 = light_level(&S.light, S.frameCount + 1);
    CHECK(l0 < 0.1f, "a live night start fades in (does not jump)");
    for (int i = 0; i < 10; i++) idle(&S);
    float l1 = light_level(&S.light, S.frameCount);
    CHECK(l1 > l0 || S.g.phase != PH_NIGHT, "dusk deepens");
    // Continue into a night: instantly night.
    Game keep = S.g;
    session_title(&S);
    CHECK(light_level(&S.light, S.frameCount) == 0.0f, "the title is plain day");
    S.g = keep; S.g.phase = PH_NIGHT;
    session_continue(&S);
    CHECK(light_level(&S.light, S.frameCount) == 1.0f && light_level(&S.light, S.frameCount + 1) == 1.0f, "Continue into a night is night from the first frame");
    S.g.phase = PH_DAY; session_continue(&S);
    CHECK(light_level(&S.light, S.frameCount) == 0.0f, "Continue into a day is day from the first frame");
    // Dawn: fades out, not instantly.
    quiet_day(&S, 10);
    press(&S, BTN_R); press(&S, BTN_R);
    for (int i = 0; i < 200; i++) idle(&S);
    CHECK(light_level(&S.light, S.frameCount) == 1.0f || S.g.phase != PH_NIGHT, "full night");
    for (int i = 0; i < 4000 && S.g.phase == PH_NIGHT; i++) idle(&S);
    if (S.g.phase != PH_NIGHT) {
        CHECK(S.light.night == 0, "dawn sets the target to day");
        CHECK(light_level(&S.light, S.frameCount + 1) > 0.5f, "dawn starts bright");
        for (int i = 0; i < 50; i++) idle(&S);
        CHECK(light_level(&S.light, S.frameCount) == 0.0f, "and is day 45 frames later");
    }
    session_title(&S); session_frame(&S, &(Input){0, 0, 0, 0});
}

static void test_new_game_drops_and_undo_blurs(void) {
    session_init(&S);
    session_new_game(&S, 3); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    CHECK(S.anim.animating && S.anim.nMovers == BW * BH, "a new game's board drops in");
    int guard = 0;
    while (S.anim.animating && guard++ < 300) idle(&S);
    CHECK(!S.anim.animating && !memcmp(S.anim.board, S.g.board, sizeof S.anim.board), "and lands as the game has it");
    session_continue(&S);
    CHECK(!S.anim.animating, "Continue shows the board at once");
    quiet_day(&S, 10);
    CHECK(S.undoBlur == 0, "no blur before an undo");
    push_right(&S);
    settle(&S);
    press(&S, BTN_L);
    CHECK(S.undoBlur == S.frameCount, "an undo starts the rewind blur on the frame it draws");
}

// Losing at night keeps the night's weather (the tint stays): no dawn confetti over a lost run, rain at night strength.
static int fx_count(const Session *s, int kind) { int n = 0; for (int i = 0; i < s->fx.n; i++) n += s->fx.p[i].kind == kind; return n; }
static void lose_at_night(Session *s, int event) {
    quiet_day(s, 10);
    s->g.event = (uint8_t)event; s->lastEvent = (uint8_t)event;
    press(s, BTN_R); press(s, BTN_R);   // end the day: night
    scen_mice(&s->g);
    s->g.hearts = 30000;
    for (int i = 0; i < 200; i++) idle(s);   // the night-start confetti has died by now
    CHECK(s->g.phase == PH_NIGHT && s->weather.phase == 2, "a night, seen by the weather");
    s->g.hearts = 0; s->g.phase = PH_OVER;   // the last heart goes
}
static void test_game_over_keeps_night_weather(void) {
    lose_at_night(&S, EVT_FESTIVAL);
    int before = S.frameCount;
    for (int i = 0; i < 5; i++) idle(&S);
    CHECK(S.frameCount > before && S.light.night, "the night tint stays on game over");
    CHECK(fx_count(&S, FXP_CONFETTI) == 0, "no dawn confetti over a lost run");
    CHECK(S.weather.phase == 2, "the weather stays in night mode");
    lose_at_night(&S, EVT_STORM);
    for (int i = 0; i < 100; i++) idle(&S);
    int rain = fx_count(&S, FXP_RAIN);
    CHECK(rain >= 30, "a storm keeps its night rain density under the night tint");
    int bright = 0; for (int i = 0; i < S.fx.n; i++) if (S.fx.p[i].kind == FXP_RAIN && S.fx.p[i].a0 > 0.5f) bright++;
    CHECK(bright == rain, "and its night alpha");
}

// A Rat King burst (or a wall bite) on the dawn frame of a Quake week must not shorten the shuffle's shake.
static void test_quake_shake_survives_dawn_burst(void) {
    quiet_day(&S, 10);
    S.g.event = EVT_QUAKE; S.lastEvent = EVT_QUAKE;
    press(&S, BTN_R); press(&S, BTN_R);
    scen_mixed(&S.g);
    scen_endnight(&S.g);
    scen_burst(&S.g);
    press(&S, BTN_A); press(&S, BTN_A);   // 4x: the burst's mice can bite within the same frame
    int f = 0;
    while (S.g.phase == PH_NIGHT && f++ < 2000) idle(&S);
    CHECK(S.g.phase == PH_DAY && S.anim.animating, "the night ended on a Quake week, the board shuffles");
    uint32_t now = S.frameCount;   // the frame after the dawn frame
    CHECK(S.fx.shakeAmp >= 3, "the quake shakes the board");
    CHECK(S.fx.shakeStart + S.fx.shakeLen >= now - 1 + S.anim.phaseLen, "for the whole shuffle, not cut short by the burst's shorter shake");
}

// Field messages float over the field (floattext.c): a move bonus at its cell, an event's name when its announcement closes,
// the Earthquake shuffle mid-field; errors and the rest stay on the bottom screen.
static void test_session_field_messages(void) {
    quiet_day(&S, 20);
    scen_match(&S.g);
    boardanim_sync(&S.anim, &S.g);
    S.cx = 3; S.cy = 3;
    press(&S, BTN_A); press(&S, BTN_UP);
    int found = -1;
    for (int i = 0; i < 300 && found < 0; i++) { idle(&S); for (int k = 0; k < S.floats.n; k++) if (S.floats.t[k].text[0] == '+') found = k; }
    CHECK(found >= 0 && strstr(S.floats.t[found].text, "move") != NULL, "a merge with a moves bonus floats \"+N moves\"");
    int mx = -1, my = -1;   // the real merge cell, from the move's own event log
    for (int i = 0; i < S.dayLog.n; i++) if (S.dayLog.e[i].type == EV_MERGE) { mx = S.dayLog.e[i].ax; my = S.dayLog.e[i].ay; }
    CHECK(mx >= 0 && found >= 0 && S.floats.t[found].x == (float)(cell_x(mx) + CELLPX / 2), "centred over the merge cell");
    CHECK(mx >= 0 && found >= 0 && S.floats.t[found].y == (cell_y(my) - CELLPX / 2 >= FY0 ? (float)(cell_y(my) - CELLPX / 2) : (float)FY0), "half a cell above the cell, clamped to the field top");
    CHECK(strstr(S.msg, "move") != NULL, "and still on the bottom message line, as on the GBA");
    for (int i = 0; i < 400; i++) idle(&S);
    CHECK(S.floats.n == 0, "the word is gone a second after");

    // An error from day_input stays on the bottom screen.
    quiet_day(&S, 10);
    S.g.board[1][2] = (Tile){2000, S.g.board[1][1].kind, S.g.board[1][1].tier};
    boardanim_sync(&S.anim, &S.g);
    press(&S, BTN_A); press(&S, BTN_RIGHT);
    CHECK(strcmp(S.msg, "Same tile.") == 0 && S.floats.n == 0, "\"Same tile.\" does not float");

    // A week's start: the announcement is modal; the name floats once it closes, so the player sees it.
    quiet_day(&S, 10);
    S.g.event = EVT_STORM;
    idle(&S);
    CHECK(S.coach.active && S.floats.n == 0, "while the announcement is up nothing floats yet");
    for (int i = 0; i < 400 && S.coach.active; i++) { press(&S, BTN_A); idle(&S); }
    CHECK(!S.coach.active && S.floats.n == 1 && strstr(S.floats.t[0].text, EVENT_NAME[EVT_STORM]) != NULL, "the event's name floats when it closes");
    CHECK(S.floats.t[0].x == 200.0f, "mid-field");
    // The event's end is a bottom-screen message.
    S.g.event = EVT_NONE; floattext_clear(&S.floats);
    idle(&S);
    CHECK(S.floats.n == 0 && strstr(S.msg, "is over") != NULL, "an event's end stays on the bottom screen");

    // The first quake day: the announcement opens, but its name is not floated again (the shuffle floats it).
    quiet_day(&S, 10);
    S.g.event = EVT_QUAKE;
    idle(&S);
    for (int i = 0; i < 400 && S.coach.active; i++) { press(&S, BTN_A); idle(&S); }
    CHECK(!S.coach.active && floattext_find(&S.floats, "Earthquake!") < 0, "a quake week's name is not floated by the announcement");

    // Undo takes the words with it; the pause holds them.
    quiet_day(&S, 10);
    push_right(&S);
    floattext_push(&S.floats, "+9 moves", 120, 60, 0xFFFFFF, S.frameCount);
    uint32_t st = S.floats.t[0].start;
    press(&S, BTN_START); for (int i = 0; i < 100; i++) idle(&S);
    CHECK(S.floats.t[0].start > st + 90 && floattext_alpha(&S.floats.t[0], S.frameCount) > 0.8f, "a word keeps its look while paused");
    press(&S, BTN_START);
    settle(&S); press(&S, BTN_L);
    CHECK(S.floats.n == 0, "undo clears the floating words");

    // The Earthquake shuffle floats mid-field.
    quiet_day(&S, 10);
    S.g.event = EVT_QUAKE; S.lastEvent = EVT_QUAKE;
    press(&S, BTN_R); press(&S, BTN_R);
    scen_mixed(&S.g); scen_endnight(&S.g);
    int f = 0;
    while (S.g.phase == PH_NIGHT && f++ < 2000) idle(&S);
    CHECK(S.g.phase == PH_DAY && floattext_find(&S.floats, "Earthquake!") >= 0, "the shuffle floats \"Earthquake!\"");
    CHECK(strcmp(S.msg, "Earthquake!") == 0, "and is also the bottom message, as on the GBA");

    // A new game starts with nothing floating.
    session_new_game(&S, 3);
    CHECK(S.floats.n == 0, "a new game clears the words");
}

// The 120-frame lightning gap holds across a reset: strike, title, Continue.
static void test_lightning_gap_survives_reset(void) {
    quiet_day(&S, 10);
    S.g.event = EVT_STORM; S.lastEvent = EVT_STORM;
    press(&S, BTN_R); press(&S, BTN_R);
    int guard = 0;
    uint32_t first = 0;
    while (!(first = S.weather.flashStart) && guard++ < 1000) idle(&S);
    CHECK(first != 0, "the storm strikes");
    for (int i = 0; i < 5; i++) idle(&S);   // a little later, back out to the title and in again
    Game keep = S.g;
    session_title(&S);
    S.g = keep; S.hasGame = true;
    session_continue(&S);
    uint32_t second = 0; guard = 0;
    while ((second = S.weather.flashStart) <= first && guard++ < 1000) idle(&S);
    CHECK(second > first, "and strikes again");
    CHECK(second - first >= WEATHER_FLASH_GAP, "no second strike inside the 120-frame gap, resets or not");
}

static void test_session_song(void) {
    session_init(&S);
    CHECK(session_song(&S) == MUS_DAY, "title: the day tune");
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    S.screen = SCR_PLAY;
    S.g.phase = PH_DAY; S.g.day = 3;
    CHECK(session_song(&S) == MUS_DAY, "day: the day tune");
    S.g.phase = PH_NIGHT;
    CHECK(session_song(&S) == MUS_NIGHT, "night on an ordinary day: the night tune");
    S.g.day = WEEK;
    CHECK(game_is_boss_day(S.g.day), "a boss day");
    CHECK(session_song(&S) == MUS_KING, "night on a boss day: the Rat King's tune");
    S.g.phase = PH_DAY;
    CHECK(session_song(&S) == MUS_DAY, "a boss day's morning is calm");
    S.screen = SCR_PAUSE; S.g.phase = PH_NIGHT;
    CHECK(session_song(&S) == MUS_KING, "paused mid-night: the song goes on");
    S.g.phase = PH_OVER; S.screen = SCR_PLAY;
    CHECK(session_song(&S) == MUS_NONE, "game over: quiet");
    S.screen = SCR_TITLE;
    CHECK(session_song(&S) == MUS_DAY, "the title is always the day tune");
    S.screen = SCR_HELP; S.helpReturn = SCR_TITLE;
    CHECK(session_song(&S) == MUS_DAY, "How to Play from the title: day tune");
    S.screen = SCR_SAMPLE;
    CHECK(session_song(&S) == MUS_DAY, "the gallery: day tune");
}

int test_session_run(void) {
    test_session_song();
    test_push_uses_a_move();
    test_undo_restores();
    test_r_twice_starts_night();
    test_auto_night();
    test_speed_cycles();
    test_night_speed4_events_fit();
    test_night_reactions();
    test_touch_matches_buttons();
    test_saves_at_gba_points();
    test_reward_and_place_flow();
    test_touch_picks_reward();
    test_game_over_records_run();
    test_title_and_pause();
    test_pause_touch_matches_buttons();
    test_title_after_load();
    test_settings_toggles_save();
    test_rank();
    test_layout();
    test_stick_dirs();
    test_title_grid_nav();
    test_event_start_announced();
    test_gallery_pages();
    test_fx_page();
    test_fx_page_leaves_nothing();
    test_reward_drops_night_banner();
    test_fx_reset_on_screen_change();
    test_light_follows_the_game();
    test_game_over_keeps_night_weather();
    test_quake_shake_survives_dawn_burst();
    test_lightning_gap_survives_reset();
    test_new_game_drops_and_undo_blurs();
    test_session_field_messages();
    return failures;
}

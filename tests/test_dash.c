// Host-side tests for the 3DS bottom screen's layout and text (dash_text.c).
#include "dash_text.h"
#include "texts.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Session S;

static void fresh(int phase) {
    session_init(&S);
    session_new_game(&S, 1); (&S)->coach.n = 0;   // (the opening tips are the coach tests' business)
    S.g.phase = (uint8_t)phase;
}

static void check_layout(const TouchButton *b, int n) {
    for (int i = 0; i < n; i++) {
        CHECK(b[i].x >= 0 && b[i].y >= 0 && b[i].x + b[i].w <= 320 && b[i].y + b[i].h <= 240, "button inside 320x240");
        for (int j = i + 1; j < n; j++)
            CHECK(b[i].x + b[i].w <= b[j].x || b[j].x + b[j].w <= b[i].x ||
                  b[i].y + b[i].h <= b[j].y || b[j].y + b[j].h <= b[i].y, "buttons do not overlap");
    }
}

static void test_dash_buttons_day_night(void) {
    TouchButton b[DASH_MAX_BUTTONS];
    fresh(PH_DAY);
    int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 3, "day has 3 buttons");
    if (n == 3) CHECK(b[0].action == TA_UNDO && b[1].action == TA_NIGHT && b[2].action == TA_MENU, "day: undo, night, menu");
    check_layout(b, n);
    fresh(PH_NIGHT);
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 4, "night has 4 buttons");
    if (n == 4)
        CHECK(b[0].action == TA_SPEED1 && b[1].action == TA_SPEED2 && b[2].action == TA_SPEED4 && b[3].action == TA_MENU,
              "night: 1x 2x 4x menu");
    check_layout(b, n);
    fresh(PH_PERK);
    S.g.nOffered = 3;
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 3 && b[0].action == TA_PERK0 && b[2].action == TA_PERK2, "reward: one button per offer");
    check_layout(b, n);
    S.g.nOffered = 2;
    CHECK(dash_buttons(&S, b, DASH_MAX_BUTTONS) == 2, "reward with 2 offers");
    session_init(&S);
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == TITLE_ITEMS && b[0].action == TA_TITLE0, "title: one per item");
    check_layout(b, n);
    S.screen = SCR_PAUSE;
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == PAUSE_ITEMS && b[PAUSE_ITEMS - 1].action == TA_TITLE0 + PAUSE_ITEMS - 1, "pause: one per item");
    check_layout(b, n);
}

static void test_dash_hit(void) {
    TouchButton b[DASH_MAX_BUTTONS];
    int phases[] = {PH_DAY, PH_NIGHT, PH_PERK};
    for (int p = 0; p < 4; p++) {
        if (p < 3) { fresh(phases[p]); S.g.nOffered = 3; } else session_init(&S);
        int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
        CHECK(n > 0, "has buttons");
        CHECK(dash_hit(&S, 0, 0) == TA_NONE, "(0,0) hits nothing");
        for (int i = 0; i < n; i++) {
            CHECK(dash_hit(&S, b[i].x + b[i].w / 2, b[i].y + b[i].h / 2) == b[i].action, "centre hits the button");
            CHECK(dash_hit(&S, b[i].x, b[i].y) == b[i].action, "top-left corner is inside");
            CHECK(dash_hit(&S, b[i].x - 1, b[i].y + b[i].h / 2) == TA_NONE, "1 px left is outside");
            CHECK(dash_hit(&S, b[i].x + b[i].w, b[i].y + b[i].h / 2) == TA_NONE, "1 px right is outside");
            CHECK(dash_hit(&S, b[i].x + b[i].w / 2, b[i].y - 1) == TA_NONE, "1 px above is outside");
            CHECK(dash_hit(&S, b[i].x + b[i].w / 2, b[i].y + b[i].h) == TA_NONE, "1 px below is outside");
        }
    }
}

static void test_cursor_text(void) {
    char t[64], d[96];
    fresh(PH_DAY);
    S.cx = 2; S.cy = 2;
    S.g.board[2][2] = (Tile){500, K_LAUNCHER, 3};
    dash_cursor_text(&S, t, sizeof t, d, sizeof d);
    CHECK(!strcmp(t, "Gun Cat III"), "title of a Gun Cat III");
    CHECK(strstr(d, "row") != NULL, "a Gun Cat fires along its row");
    S.g.board[2][2] = (Tile){501, K_SENTRY, 0};
    dash_cursor_text(&S, t, sizeof t, d, sizeof d);
    CHECK(!strcmp(t, "Yarn"), "title of a Yarn");
    S.g.water[2] = (Tile){502, K_ICEBERG, 2};
    S.cy = WATER_ROW;
    dash_cursor_text(&S, t, sizeof t, d, sizeof d);
    CHECK(strstr(d, "% speed") != NULL, "iceberg slows");
    CHECK(!strcmp(t, "Iceberg Cat II"), "title of an iceberg");
    S.g.water[2].id = 0;
    dash_cursor_text(&S, t, sizeof t, d, sizeof d);
    CHECK(!strcmp(t, "Sea") && strstr(d, "drop"), "empty water");
    S.cy = WALL_ROW;
    S.g.wall[2] = W_WALL;
    dash_cursor_text(&S, t, sizeof t, d, sizeof d);
    CHECK(!strcmp(t, "Wall") && strstr(d, "hidden"), "wall");
    S.g.wall[2] = W_DOOR;
    dash_cursor_text(&S, t, sizeof t, d, sizeof d);
    CHECK(!strcmp(t, "Door") && strstr(d, "A, DOWN"), "door");
    char tiny[5], tinyb[4];
    dash_cursor_text(&S, tiny, sizeof tiny, tinyb, sizeof tinyb);
    CHECK(strlen(tiny) < sizeof tiny && strlen(tinyb) < sizeof tinyb, "small buffers stay terminated");
}

static void test_night_stats(void) {
    int left, total, per[E_COUNT];
    fresh(PH_NIGHT);
    S.g.nEnemies = 1; S.g.enemies[0].type = E_RUNNER;
    S.g.nPlan = 3; S.g.nextSpawn = 1;
    S.g.plan[0].type = E_GRUNT; S.g.plan[1].type = E_BRUTE; S.g.plan[2].type = E_GRUNT;
    dash_night_stats(&S, &left, &total, per);
    CHECK(left == 3 && total == 3, "left counts alive plus unspawned");
    CHECK(per[E_RUNNER] == 1 && per[E_BRUTE] == 1 && per[E_GRUNT] == 1, "counts by type");
}

static void test_enabled_and_banner(void) {
    session_init(&S);
    CHECK(!dash_button_enabled(&S, TA_TITLE0 + TI_CONTINUE), "Continue dimmed without a run");
    CHECK(dash_button_enabled(&S, TA_TITLE0 + TI_NEW), "New game enabled");
    S.hasGame = true;
    CHECK(dash_button_enabled(&S, TA_TITLE0 + TI_CONTINUE), "Continue enabled with a run");
    fresh(PH_DAY);
    S.canUndo = false;
    CHECK(!dash_button_enabled(&S, TA_UNDO), "Undo dimmed with nothing to undo");
    S.canUndo = true;
    CHECK(dash_button_enabled(&S, TA_UNDO), "Undo enabled");
    S.screen = SCR_PAUSE;
    CHECK(dash_button_enabled(&S, TA_TITLE0 + PI_RESUME), "pause item 0 is not Continue");
    // The banner never sits under a button, in every phase that shows it.
    int phases[] = {PH_DAY, PH_NIGHT, PH_PERK, PH_PLACE};
    for (int p = 0; p < 4; p++) {
        for (int k = 1; k <= 3; k++) {
            fresh(phases[p]);
            S.g.nOffered = (uint8_t)k;
            for (int m = 0; m < 2; m++) {
                // A one-line banner, and an event announcement (the longest message) that needs several lines.
                if (m == 0) strcpy(S.msg, "Speed 4x");
                else snprintf(S.msg, sizeof S.msg, "This week: Swarm Season. %s Lasts until the boss on day 140 is beaten.",
                              EVENT_TEXT[EVT_MOB]);
                S.msgTimer = 10;
                int y = dash_banner_y(&S), h = dash_banner_h(&S);
                CHECK(y >= 0, "banner shown");
                CHECK(m == 0 ? h == DASH_BANNER_H : h > DASH_BANNER_H, "a long message gets a taller banner");
                CHECK(y >= 0 && y + h <= 240, "banner on screen");
                TouchButton b[DASH_MAX_BUTTONS];
                int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
                for (int i = 0; i < n; i++) CHECK(y + h <= b[i].y || y >= b[i].y + b[i].h, "banner clear of the buttons");
            }
        }
    }
    S.msgTimer = 0;
    CHECK(dash_banner_y(&S) < 0, "no banner once the message times out");
    fresh(PH_OVER);
    strcpy(S.msg, "x"); S.msgTimer = 10;
    CHECK(dash_banner_y(&S) < 0, "no banner on game over");
    char tmp[16];
    CHECK(!strcmp(dash_button_label(&S, TA_MENU, tmp, sizeof tmp), "Title"), "game over: the menu button goes to the title");
    S.screen = SCR_PAUSE;
    CHECK(dash_banner_y(&S) < 0, "no banner while paused");
}

// The GBA ignores START while choosing or placing a reward, so there is no Menu button then; game over keeps one.
static void test_no_menu_while_rewarding(void) {
    TouchButton b[DASH_MAX_BUTTONS];
    int phases[] = {PH_PERK, PH_PLACE};
    for (int p = 0; p < 2; p++)
        for (int k = 1; k <= 3; k++) {
            fresh(phases[p]);
            S.g.nOffered = (uint8_t)k;
            int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
            for (int i = 0; i < n; i++) CHECK(b[i].action != TA_MENU, "no Menu button while choosing or placing a reward");
        }
    fresh(PH_OVER);
    int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 1 && b[0].action == TA_MENU, "game over keeps its Title button");
}

// The title buttons form the grid the session navigates: item i + TITLE_COLS is right below item i, and the
// items of a row sit side by side, left to right.
static void test_title_grid_matches_nav(void) {
    TouchButton b[DASH_MAX_BUTTONS];
    session_init(&S);
    int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == TITLE_ITEMS, "one button per title item");
    for (int i = 0; i < n; i++) {
        CHECK(b[i].action == TA_TITLE0 + i, "buttons in item order");
        if (i + TITLE_COLS < n) CHECK(b[i + TITLE_COLS].x == b[i].x && b[i + TITLE_COLS].y > b[i].y, "DOWN's item is right below");
        if (i % TITLE_COLS < TITLE_COLS - 1 && i + 1 < n) CHECK(b[i + 1].y == b[i].y && b[i + 1].x > b[i].x, "RIGHT's item is beside it");
        if (i % TITLE_COLS == 0) CHECK(i == 0 || b[i].y > b[i - 1].y, "a new row starts every TITLE_COLS items");
    }
}

// At night the GBA shows the Rat King's health, rounded up to whole points, while it is on the field.
static void test_boss_hp(void) {
    fresh(PH_NIGHT);
    S.g.nEnemies = 2;
    S.g.enemies[0] = (Enemy){3 << 16, 256, 256, 1, E_GRUNT, 1, 0, 0};
    S.g.enemies[1] = (Enemy){3 << 16, 41 * 256 + 1, 42 * 256, 2, E_BOSS, 3, 0, 0};
    CHECK(dash_boss_hp(&S) == 42, "boss health rounds up, as the GBA's (hp + 255) >> 8");
    S.g.enemies[1].hp = 7 * 256;
    CHECK(dash_boss_hp(&S) == 7, "whole points");
    S.g.nEnemies = 1;
    CHECK(dash_boss_hp(&S) < 0, "no Rat King: nothing shown");
    S.g.nEnemies = 2; S.g.phase = PH_DAY;
    CHECK(dash_boss_hp(&S) < 0, "by day: nothing shown");
}

// While a tip shows, the bottom screen has only Next and Tips off; a tap on each is the same as A / SELECT, so a
// touch-only player can read every tip and turn tips off.
static void tip_day(void) {
    session_init(&S);
    session_new_game(&S, 1);   // tips on: the welcome tip is queued
    S.tipsOff = 0;
    for (int i = 0; i < 200 && !S.coach.active; i++) { Input in = {0, 0, 0, TA_NONE}; session_frame(&S, &in); }
}
static void test_dash_coach_buttons(void) {
    TouchButton b[DASH_MAX_BUTTONS];
    tip_day();
    CHECK(S.coach.active, "a tip shows");
    int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 2 && b[0].action == TA_COACH_NEXT && b[1].action == TA_COACH_OFF, "tip: Next and Tips off only");
    check_layout(b, n);
    CHECK(strcmp(dash_button_label(&S, TA_COACH_NEXT, NULL, 0), "Next") == 0, "Next label");
    CHECK(strcmp(dash_button_label(&S, TA_COACH_OFF, NULL, 0), "Tips off") == 0, "Tips off label");
    // Every edge: the last pixel inside hits, the first pixel outside (and the gap between the buttons) misses.
    for (int k = 0; k < 2; k++) {
        CHECK(dash_hit(&S, b[k].x, b[k].y) == b[k].action, "top-left corner hits");
        CHECK(dash_hit(&S, b[k].x + b[k].w - 1, b[k].y + b[k].h - 1) == b[k].action, "bottom-right corner hits");
        CHECK(dash_hit(&S, b[k].x - 1, b[k].y) != b[k].action, "just left of the button misses");
        CHECK(dash_hit(&S, b[k].x + b[k].w, b[k].y) != b[k].action, "just right of the button misses");
        CHECK(dash_hit(&S, b[k].x, b[k].y - 1) == TA_NONE, "just above the button misses");
        CHECK(dash_hit(&S, b[k].x, b[k].y + b[k].h) == TA_NONE, "just below the button misses");
    }
    CHECK(dash_hit(&S, b[0].x + b[0].w, b[0].y) == TA_NONE, "the gap between the buttons is nothing");
    // Next acts as A, not SELECT: the first tap types the tip out (tips stay on, the same tip stays), the second goes on.
    Input nx = {0, 0, 0, TA_COACH_NEXT};
    int firstId = S.coach.cur.id, queued = S.coach.n;
    CHECK(S.coach.chars < (int)strlen(S.coach.text), "the tip is still typing");
    session_frame(&S, &nx);
    CHECK(S.tipsOff == 0, "Next does not turn tips off");
    CHECK(S.coach.active && S.coach.cur.id == firstId && S.coach.chars >= (int)strlen(S.coach.text), "first Next types the tip out");
    session_frame(&S, &nx);
    CHECK(S.tipsOff == 0, "the second Next does not turn tips off");
    CHECK(S.coach.active && (S.coach.cur.id != firstId || S.coach.n < queued), "the second Next goes to the next tip");
    CHECK(queued > 0 && S.coach.n == queued - 1, "the queue shrank by one");
    // Tips off acts as SELECT: tips go off and the tip closes (an event announcement could stay; none here).
    tip_day();
    Input off = {0, 0, 0, TA_COACH_OFF};
    session_frame(&S, &off);
    CHECK(S.tipsOff == 1, "Tips off turns tips off");
    CHECK(!S.coach.active && S.coach.n == 0, "Tips off closes the tips");
    // Other touch buttons stay swallowed while a tip shows: they are not on the screen, and a stray action does nothing.
    tip_day();
    int moves = S.g.moves;
    Input ud = {0, 0, 0, TA_NIGHT};
    session_frame(&S, &ud);
    CHECK(S.g.phase == PH_DAY && S.screen == SCR_PLAY && S.g.moves == moves, "Start night is swallowed by a tip");
    Input mn = {0, 0, 0, TA_MENU};
    session_frame(&S, &mn);
    CHECK(S.screen == SCR_PLAY, "Menu is swallowed by a tip");
    // With no tip, the two actions do nothing.
    fresh(PH_DAY);
    S.tipsOff = 0;
    Input stray = {0, 0, 0, TA_COACH_OFF};
    session_frame(&S, &stray);
    CHECK(S.tipsOff == 0 && !S.coach.active, "no tip: a Tips off tap does nothing");
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 3, "no tip: the day buttons are back");
    // A tip during the reward phase still gets its two buttons (and the bubble: dash_tip_shows), not the reward buttons.
    fresh(PH_PERK);
    S.g.nOffered = 3;
    S.coach.active = true;
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(dash_tip_shows(&S) && n == 2 && b[0].action == TA_COACH_NEXT && b[1].action == TA_COACH_OFF, "tip in PH_PERK: Next / Tips off");
    S.coach.active = false;
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(!dash_tip_shows(&S) && n == 3 && b[0].action == TA_PERK0, "no tip in PH_PERK: the reward buttons");
}

// ---- Milestone 4 menus ------------------------------------------------------------------------------------------

// Every label the menus showed at the end of milestone 3, copied from the code before the menus were dressed up: the
// buttons' labels (dash_button_label) and the texts menus.c drew from literals, which now come from dash_menu_text.
static void test_menu_items_unchanged(void) {
    char tmp[64];
    static const struct { int tipsOff, soundOff, musicOff; const char *tips, *sound, *music; } ST[2] = {
        {0, 0, 0, "Tips: on", "Sound: on", "Music: on"}, {1, 1, 1, "Tips: off", "Sound: off", "Music: off"}};
    for (int k = 0; k < 2; k++) {
        session_init(&S);
        S.tipsOff = (uint8_t)ST[k].tipsOff; S.soundOff = (uint8_t)ST[k].soundOff; S.musicOff = (uint8_t)ST[k].musicOff;
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 0, tmp, sizeof tmp), "Continue"), "title item 0: Continue");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 1, tmp, sizeof tmp), "New game"), "title item 1: New game");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 2, tmp, sizeof tmp), "How to play"), "title item 2: How to play");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 3, tmp, sizeof tmp), ST[k].tips), "title item 3: Tips");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 4, tmp, sizeof tmp), ST[k].sound), "title item 4: Sound");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 5, tmp, sizeof tmp), ST[k].music), "title item 5: Music");
        S.screen = SCR_PAUSE;
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 0, tmp, sizeof tmp), "Resume"), "pause item 0: Resume");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 1, tmp, sizeof tmp), "Help"), "pause item 1: Help");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 2, tmp, sizeof tmp), ST[k].music), "pause item 2: Music");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 3, tmp, sizeof tmp), ST[k].tips), "pause item 3: Tips");
        CHECK(!strcmp(dash_button_label(&S, TA_TITLE0 + 4, tmp, sizeof tmp), "Title"), "pause item 4: Title");
    }
    fresh(PH_DAY);
    CHECK(!strcmp(dash_button_label(&S, TA_UNDO, tmp, sizeof tmp), "Undo"), "Undo");
    CHECK(!strcmp(dash_button_label(&S, TA_NIGHT, tmp, sizeof tmp), "Start night"), "Start night");
    CHECK(!strcmp(dash_button_label(&S, TA_MENU, tmp, sizeof tmp), "Menu"), "Menu");
    CHECK(!strcmp(dash_button_label(&S, TA_SPEED1, tmp, sizeof tmp), "1x") && !strcmp(dash_button_label(&S, TA_SPEED2, tmp, sizeof tmp), "2x") &&
          !strcmp(dash_button_label(&S, TA_SPEED4, tmp, sizeof tmp), "4x"), "speeds");
    CHECK(!strcmp(dash_button_label(&S, TA_COACH_NEXT, tmp, sizeof tmp), "Next") && !strcmp(dash_button_label(&S, TA_COACH_OFF, tmp, sizeof tmp), "Tips off"), "tip buttons");
    fresh(PH_PERK);
    S.g.nOffered = 3;
    S.g.offered[0] = (Offer){P_PLACE, K_LAUNCHER, 2}; S.g.offered[1] = (Offer){P_HEARTS, 0, 5}; S.g.offered[2] = (Offer){P_PLACE, K_ICEBERG, 1};
    CHECK(!strcmp(dash_button_label(&S, TA_PERK0, tmp, sizeof tmp), "Place Gun Cat II"), "reward: Place Gun Cat II");
    CHECK(!strcmp(dash_button_label(&S, TA_PERK0 + 1, tmp, sizeof tmp), "Hearts +5"), "reward: Hearts +5");
    CHECK(!strcmp(dash_button_label(&S, TA_PERK0 + 2, tmp, sizeof tmp), "Place Iceberg Cat I"), "reward: Place Iceberg Cat I");
    S.g.nOffered = 3;
    S.g.offered[2] = (Offer){P_RICH_CACHES, 0, 10};
    CHECK(!strcmp(dash_button_label(&S, TA_PERK0 + 2, tmp, sizeof tmp), "Deep Pockets"), "reward: the richer chests offer");
    S.g.offered[2] = (Offer){P_PLACE, K_CACHE, 2};
    CHECK(!strcmp(dash_button_label(&S, TA_PERK0 + 2, tmp, sizeof tmp), "Iron Chest"), "reward: a chest");
    fresh(PH_OVER);
    CHECK(!strcmp(dash_button_label(&S, TA_MENU, tmp, sizeof tmp), "Title"), "game over: Title");
    CHECK(!strcmp(dash_menu_text(DM_YOU, 0), "You"), "score row: You");
    CHECK(!strcmp(dash_menu_text(DM_SUM_MICE, 0), "Mice beaten") && !strcmp(dash_menu_text(DM_SUM_KINGS, 0), "Rat Kings beaten") &&
          !strcmp(dash_menu_text(DM_SUM_MERGES, 0), "Merges") && !strcmp(dash_menu_text(DM_SUM_COMBO, 0), "Best combo") &&
          !strcmp(dash_menu_text(DM_SUM_HEARTS, 0), "Hearts lost") && !strcmp(dash_menu_text(DM_SUM_CAT, 0), "Best cat"), "run summary labels");
    CHECK(!strcmp(dash_menu_text(DM_NONE_YET, 0), "none yet") && !strcmp(dash_menu_text(DM_NONE, 0), "none"), "none lines");
    CHECK(!strcmp(dash_menu_text(DM_REWARD_HEAD, 0), "%s beaten! Choose a reward") && !strcmp(dash_menu_text(DM_OVER_HEAD, 0), "The %s has fallen"), "headings");
    CHECK(!strcmp(dash_menu_text(DM_REWARD_HINT, 0), "Tap a reward to select it, tap again to take it"), "reward hint");
    // The texts the menus drew from literals.
    CHECK(!strcmp(dash_menu_text(DM_SCORES, 0), "Scores to Beat"), "Scores to Beat");
    CHECK(!strcmp(dash_menu_text(DM_TITLE_HINT0, 0), "UP/DOWN, then A - or tap"), "title hint");
    CHECK(!strcmp(dash_menu_text(DM_TITLE_HINT1, 0), "SELECT: gallery"), "title hint 2");
    CHECK(!strcmp(dash_menu_text(DM_PAUSED, 0), "Paused"), "Paused");
    CHECK(!strcmp(dash_menu_text(DM_PAUSE_HINT0, 0), "A: resume  B: save & quit  R: how to play"), "pause hint");
    CHECK(!strcmp(dash_menu_text(DM_PAUSE_HINT1, 0), "SELECT: tips  L: music  START: resume"), "pause hint 2");
    CHECK(!strcmp(dash_menu_text(DM_PLACE_TITLE, 0), "Place your reward"), "Place your reward");
    CHECK(!strcmp(dash_menu_text(DM_PLACE_HINT, 0), "D-pad: move   A: place here"), "place hint");
    {   // the first-move hint: the GBA's strings, only with hintDir set, no message up, and not at night or placing
        Session hs; memset(&hs, 0, sizeof hs);
        hs.hintDir = -1; hs.g.phase = PH_DAY;
        CHECK(dash_hint_text(&hs) == NULL, "no hint without hintDir");
        hs.hintDir = D_RIGHT;
        CHECK(dash_hint_text(&hs) && !strcmp(dash_hint_text(&hs), "Hint: press A, then RIGHT"), "hint label (right)");
        hs.hintDir = D_DOWN;
        CHECK(dash_hint_text(&hs) && !strcmp(dash_hint_text(&hs), "Hint: press A, then DOWN"), "hint label (down)");
        hs.msgTimer = 5;
        CHECK(dash_hint_text(&hs) == NULL, "a message takes the line first");
        hs.msgTimer = 0; hs.g.phase = PH_NIGHT;
        CHECK(dash_hint_text(&hs) == NULL, "no hint at night");
        hs.g.phase = PH_PLACE;
        CHECK(dash_hint_text(&hs) == NULL, "no hint while placing");
    }
    CHECK(!strcmp(dash_menu_text(DM_PLACE_HINT, 1), "LEFT/RIGHT: move   A: place here"), "place hint (iceberg)");
    CHECK(!strcmp(dash_menu_text(DM_OVER_HINT, 0), "A: back to title"), "game over hint");
    CHECK(!strcmp(dash_menu_text(DM_OVER_BEST, 0), "Your best runs"), "Your best runs");
    char f[48];
    session_init(&S);
    S.helpPage = 0;
    dash_help_footer(&S, f, sizeof f);
    CHECK(!strcmp(f, "  1/9 >     B: back"), "help footer, first page");
    S.helpPage = HELP_PAGES - 1;
    dash_help_footer(&S, f, sizeof f);
    CHECK(!strcmp(f, "< 9/9       B: back"), "help footer, last page");
    S.helpPage = 3;
    dash_help_footer(&S, f, sizeof f);
    CHECK(!strcmp(f, "< 4/9 >     B: back"), "help footer, middle page");
}

// One frame of input: the keys pressed (and repeated), or a touch button.
static void frame_of(Session *s, uint16_t keys, uint8_t touch) {
    Input in = {0};
    in.pressed = keys; in.repeated = keys; in.touch = touch;
    session_frame(s, &in);
}

// Tapping a button's centre does what moving the cursor there and pressing A (or the matching GBA key) does: after the
// same frame the two sessions are identical.
static void tap_equals_key(const Session *base, uint8_t action, uint16_t key, const Session *keyBase, const char *what) {
    static Session T, K;
    TouchButton b[DASH_MAX_BUTTONS];
    int n = dash_buttons(base, b, DASH_MAX_BUTTONS), found = -1;
    for (int i = 0; i < n; i++) if (b[i].action == action) found = i;
    CHECK(found >= 0, what);
    if (found < 0) return;
    uint8_t hit = dash_hit(base, b[found].x + b[found].w / 2, b[found].y + b[found].h / 2);
    CHECK(hit == action, what);
    memcpy(&T, base, sizeof T);
    memcpy(&K, keyBase ? keyBase : base, sizeof K);
    frame_of(&T, 0, hit);
    frame_of(&K, key, TA_NONE);
    if (memcmp(&T, &K, sizeof T) != 0) { printf("FAIL %s:%d tap and key differ: %s\n", __FILE__, __LINE__, what); failures++; }
}

// (a new game's drop animation would swallow the reward and placing input: show the board as it is)
static void settle(void) { boardanim_sync(&S.anim, &S.g); }

static void test_dash_menu_hits(void) {
    static Session base, moved;
    TouchButton b[DASH_MAX_BUTTONS];
    // The title, with and without a run: item i by touch is the cursor on i and A.
    for (int run = 0; run < 2; run++) {
        session_init(&S);
        if (run) { session_new_game(&S, 3); S.coach.n = 0; S.hasGame = true; session_title(&S); }
        int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
        CHECK(n == TITLE_ITEMS, "title: a button per item");
        check_layout(b, n);
        for (int i = run ? 0 : 1; i < TITLE_ITEMS; i++) {
            memcpy(&moved, &S, sizeof moved);
            moved.titleSel = (uint8_t)i;
            tap_equals_key(&S, (uint8_t)(TA_TITLE0 + i), BTN_A, &moved, "title item");
        }
    }
    // What each title button DOES, found by the label it shows (not through the shared activation code): checked by the resulting state.
    for (int run = 0; run < 2; run++) {
        const char *want[TITLE_ITEMS] = {"Continue", "New game", "How to play", "Tips: off", "Sound: on", "Music: on"};
        for (int i = run ? 0 : 1; i < TITLE_ITEMS; i++) {
            session_init(&S);
            if (run) {   // a saved run that is not a fresh game: day 7, 4 half hearts, a marker tile
                session_new_game(&S, 3); S.coach.n = 0; S.hasGame = true;
                S.g.day = 7; S.g.hearts = 4; S.g.board[0][0] = (Tile){777, K_SENTRY, 4};
                session_title(&S);
            }
            S.tipsOff = 1;
            int nb = dash_buttons(&S, b, DASH_MAX_BUTTONS);
            int hit = -1;
            char lb[48];
            for (int k = 0; k < nb; k++) if (!strcmp(dash_button_label(&S, b[k].action, lb, sizeof lb), want[i])) hit = k;
            CHECK(hit >= 0, "a title button shows each item's label");
            if (hit < 0) continue;
            frame_of(&S, 0, dash_hit(&S, b[hit].x + b[hit].w / 2, b[hit].y + b[hit].h / 2));
            if (i == TI_HELP) CHECK(S.screen == SCR_HELP && S.helpReturn == SCR_TITLE, "the How to play button opens How to Play");
            else if (i == TI_TIPS) CHECK(S.screen == SCR_TITLE && !S.tipsOff, "the Tips: off button turns tips on");
            else if (i == TI_SOUND) CHECK(S.screen == SCR_TITLE && S.soundOff == 1 && S.musicOff == 0, "the Sound button toggles only sound");
            else if (i == TI_MUSIC) CHECK(S.screen == SCR_TITLE && S.musicOff == 1 && S.soundOff == 0, "the Music button toggles only music");
            else if (i == TI_NEW) CHECK(S.screen == SCR_PLAY && S.g.day == 1 && S.g.phase == PH_DAY && S.g.hearts == 14 && S.g.board[0][0].id != 777,
                                     "the New game button starts a new game (day 1, 7 hearts, the marker gone)");
            else CHECK(S.screen == SCR_PLAY && S.g.day == 7 && S.g.hearts == 4 && S.g.board[0][0].id == 777 && S.hasGame, "the Continue button resumes the run (day 7, 4 hearts, the marker kept)");
        }
    }
    // Pause: each item is the pause menu's key (A resume, R how to play, L music, SELECT tips, B save and quit).
    static const uint16_t PAUSE_KEY[PAUSE_ITEMS] = {BTN_A, BTN_R, BTN_L, BTN_SELECT, BTN_B};
    fresh(PH_DAY);
    S.screen = SCR_PAUSE;
    int n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == PAUSE_ITEMS, "pause: a button per item");
    check_layout(b, n);
    for (int i = 0; i < PAUSE_ITEMS; i++) tap_equals_key(&S, (uint8_t)(TA_TITLE0 + i), PAUSE_KEY[i], NULL, "pause item");
    // How to Play, from the title and from the pause menu, on the first, a middle and the last page.
    for (int from = 0; from < 2; from++)
        for (int pg = 0; pg < 3; pg++) {
            fresh(PH_DAY);
            S.screen = SCR_HELP; S.helpReturn = from ? SCR_PAUSE : SCR_TITLE;
            S.helpPage = (uint8_t)(pg == 0 ? 0 : pg == 1 ? 4 : HELP_PAGES - 1);
            n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
            CHECK(n == 3, "help: Prev, Back, Next");
            check_layout(b, n);
            tap_equals_key(&S, TA_BACK, BTN_B, NULL, "help: Back is B");
            tap_equals_key(&S, TA_PAGE_PREV, BTN_LEFT, NULL, "help: Prev is LEFT");
            tap_equals_key(&S, TA_PAGE_NEXT, BTN_RIGHT, NULL, "help: Next is RIGHT");
        }
    // The reward choice: a tap on an offer selects it (as UP/DOWN do, so its description shows); a tap on the selected offer takes it (as A does).
    for (int k = 2; k <= 3; k++) {
        fresh(PH_PERK);
        settle();
        S.g.nOffered = (uint8_t)k;
        S.g.offered[0] = (Offer){P_PLACE, K_LAUNCHER, 2}; S.g.offered[1] = (Offer){P_HEARTS, 0, 5}; S.g.offered[2] = (Offer){P_RICH_CACHES, 0, 10};
        n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
        CHECK(n == k, "reward: a button per offer");
        check_layout(b, n);
        for (int i = 0; i < k; i++) {
            S.perkSel = (uint8_t)i;   // the selected offer: a tap takes it, exactly as A does
            tap_equals_key(&S, (uint8_t)(TA_PERK0 + i), BTN_A, NULL, "reward offer: a tap on the selected offer is A");
            if (i == 0) continue;
            static Session sel;
            memcpy(&sel, &S, sizeof sel);
            sel.perkSel = (uint8_t)(i - 1);   // the cursor one above: a tap on offer i selects it, as DOWN does, and takes nothing
            tap_equals_key(&sel, (uint8_t)(TA_PERK0 + i), BTN_DOWN, NULL, "reward offer: a first tap selects, as DOWN does");
            memcpy(&moved, &sel, sizeof moved);
            frame_of(&moved, 0, (uint8_t)(TA_PERK0 + i));
            CHECK(moved.g.phase == PH_PERK && moved.perkSel == i, "a first tap takes nothing and moves the cursor to the offer");
        }
        S.perkSel = 0;
    }
    // Placing: the four directions and Place are the D-pad and A.
    for (int ice = 0; ice < 2; ice++) {
        fresh(PH_PLACE);
        settle();
        S.g.pending = (Tile){900, ice ? K_ICEBERG : K_LAUNCHER, 2};
        S.cx = 3; S.cy = ice ? WATER_ROW : 3;
        n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
        CHECK(n == 5, "place: four directions and Place");
        check_layout(b, n);
        tap_equals_key(&S, TA_LEFT, BTN_LEFT, NULL, "place: Left");
        tap_equals_key(&S, TA_RIGHT, BTN_RIGHT, NULL, "place: Right");
        tap_equals_key(&S, TA_UP, BTN_UP, NULL, "place: Up");
        tap_equals_key(&S, TA_DOWN, BTN_DOWN, NULL, "place: Down");
        tap_equals_key(&S, TA_PLACE, BTN_A, NULL, "place: Place is A");
        // A tip over the placing screen: only its two buttons (the tip's precedence).
        S.coach.active = true;
        n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
        CHECK(n == 2 && b[0].action == TA_COACH_NEXT && b[1].action == TA_COACH_OFF, "place with a tip: only Next and Tips off");
        CHECK(dash_hit(&S, 160, 215) != TA_PLACE, "a tip swallows the Place button");
    }
    // Game over: the Title button is A.
    fresh(PH_OVER);
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    CHECK(n == 1, "game over: Title");
    check_layout(b, n);
    tap_equals_key(&S, TA_MENU, BTN_A, NULL, "game over: Title is A");
    // The gallery: Back is B, Prev and Next turn the page.
    for (int pg = 0; pg < SAMPLE_PAGES; pg += 3) {
        session_init(&S);
        S.screen = SCR_SAMPLE; S.samplePage = (uint8_t)pg;
        n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
        CHECK(n == 3, "gallery: Prev, Back, Next");
        check_layout(b, n);
        tap_equals_key(&S, TA_BACK, BTN_B, NULL, "gallery: Back is B");
        tap_equals_key(&S, TA_PAGE_PREV, BTN_LEFT, NULL, "gallery: Prev is LEFT");
        tap_equals_key(&S, TA_PAGE_NEXT, BTN_RIGHT, NULL, "gallery: Next is RIGHT");
    }
    // The title's scores panel never sits under a button (they share the bottom screen).
    session_init(&S);
    n = dash_buttons(&S, b, DASH_MAX_BUTTONS);
    for (int i = 0; i < n; i++) CHECK(b[i].y >= DASH_SCORES_BOTTOM, "title buttons start below the scores panel");
}

int test_dash_run(void) {
    test_menu_items_unchanged();
    test_dash_menu_hits();
    test_dash_coach_buttons();
    test_boss_hp();
    test_title_grid_matches_nav();
    test_no_menu_while_rewarding();
    test_enabled_and_banner();
    test_dash_buttons_day_night();
    test_dash_hit();
    test_cursor_text();
    test_night_stats();
    return failures;
}

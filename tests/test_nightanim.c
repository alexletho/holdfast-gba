// Host tests for the night's memory (nightanim.c): each cat's last shot, and the mice fading out after dying or biting.
#include "nightanim.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Game G;
static NightAnim A;

static CEvent died(uint16_t id, int col, int type) { return (CEvent){CE_DIED, 0, 0, (uint8_t)type, (int8_t)col, 0, id, 3 * 65536, 0}; }
static int live(uint32_t frame) {
    int n = 0;
    for (int i = 0; i < 64; i++) n += nightanim_ghost_live(&A.ghosts[i], frame);
    return n;
}
static const MouseGhost *ghost_of(uint16_t id) {
    for (int i = 0; i < 64; i++) if (A.ghosts[i].start && A.ghosts[i].id == id) return &A.ghosts[i];
    return NULL;
}

static void test_nightanim_ghosts(void) {
    nightanim_reset(&A);
    CHECK(live(100) == 0, "no ghosts at first");
    CEvent d = died(11, 2, E_BRUTE);
    nightanim_events(&A, &G, &d, 1, 100, false);
    const MouseGhost *g = ghost_of(11);
    CHECK(g && g->kind == 0 && g->col == 2 && g->type == E_BRUTE && g->y == 3 * 65536 && g->start == 100, "a death leaves a died ghost where it fell");
    CHECK(live(100) == 1 && live(100 + GHOST_DIE_FRAMES - 1) == 1, "it shows for GHOST_DIE_FRAMES");
    CHECK(live(100 + GHOST_DIE_FRAMES) == 0, "then it is gone");

    CEvent b = {CE_BASEHIT, 0, 0, E_RUNNER, 5, 0, 12, -10000, 1};
    nightanim_events(&A, &G, &b, 1, 200, true);
    g = ghost_of(12);
    CHECK(g && g->kind == 1 && g->col == 5 && g->type == E_RUNNER, "a mouse reaching the wall leaves a bite ghost");
    CHECK(live(200 + GHOST_BITE_FRAMES - 1) == 1 && live(200 + GHOST_BITE_FRAMES) == 0, "it shows for GHOST_BITE_FRAMES");
    CEvent o[2] = {{CE_SHOT, K_SENTRY, 1, 0, 0, 0, 13, 0, 1}, {CE_NIGHT_OVER}};
    nightanim_events(&A, &G, o, 2, 300, false);
    CHECK(live(300) == 0, "shots and the end of the night leave no ghosts");

    nightanim_reset(&A);
    CEvent many[300];
    for (int i = 0; i < 300; i++) many[i] = died((uint16_t)(1000 + i), i % 7, E_GRUNT);
    nightanim_events(&A, &G, many, 300, 500, false);
    CHECK(live(500) == 64, "300 deaths in one frame keep 64 ghosts");
    CHECK(ghost_of(1299) != NULL && ghost_of(1000) == NULL && ghost_of(1235) == NULL && ghost_of(1236) != NULL, "the newest are kept, the oldest reused");
    nightanim_events(&A, &G, many, 1, 505, false);   // one more, a later frame: replaces the oldest, not a newer one
    CHECK(live(505) == 64 && ghost_of(1299) != NULL && ghost_of(1236) == NULL && ghost_of(1237) != NULL, "a full pool reuses its oldest slot");
}

static void test_nightanim_shots(void) {
    nightanim_reset(&A);
    CEvent s = {CE_SHOT, K_LAUNCHER, 2, E_GRUNT, 2, 3, 40, 3 * 65536, 5};   // from (2,3) at the lane 5, right of it
    nightanim_events(&A, &G, &s, 1, 70, false);
    CHECK(A.shot[3][2] == 70 && A.shotDir[3][2] == 1, "a shot to a lane on the right: stamped, facing right");
    CHECK(A.shot[3][3] == 0 && A.shot[2][2] == 0, "no other cell");
    nightanim_events(&A, &G, &s, 1, 75, false);
    CHECK(A.shot[3][2] == 70, "not again until most of the last shot is done");
    s.value = 0;
    nightanim_events(&A, &G, &s, 1, 81, false);
    CHECK(A.shot[3][2] == 81 && A.shotDir[3][2] == -1, "later: restamped, facing the new side (left)");
    s.value = 2;   // straight ahead counts as right, as before
    nightanim_events(&A, &G, &s, 1, 100, false);
    CHECK(A.shotDir[3][2] == 1, "a shot up the cat's own lane faces right");
    CEvent bad[3] = {{CE_SHOT, 0, 1, 0, -1, 0, 1, 0, 2}, {CE_SHOT, 0, 1, 0, 2, BH, 1, 0, 2}, {CE_SHOT, 0, 1, 0, 2, 0, 1, 0, BW}};
    nightanim_events(&A, &G, bad, 3, 120, false);
    CHECK(A.shot[0][2] == 0, "shots from or to nowhere are ignored");
    nightanim_reset(&A);
    CHECK(A.shot[3][2] == 0 && A.shotDir[3][2] == 0, "reset forgets");
}

static void test_reactions(void) {
    nightanim_reset(&A);
    CHECK(A.flinch == 0 && A.cheer == 0, "no reactions at first");
    CEvent b = {CE_BASEHIT, 0, 0, E_GRUNT, 3, 0, 5, -10000, 1};
    nightanim_events(&A, &G, &b, 1, 400, true);
    CHECK(A.flinch == 400 && A.cheer == 0, "a base hit makes every cat flinch");
    CEvent over = {CE_NIGHT_OVER};
    nightanim_events(&A, &G, &over, 1, 900, true);
    CHECK(A.cheer == 0, "a night with damage ends without a cheer");
    nightanim_reset(&A);
    nightanim_events(&A, &G, &over, 1, 900, false);
    CHECK(A.cheer == 900 && A.flinch == 0, "a night with no damage ends with a cheer");
    nightanim_reset(&A);
    CHECK(A.cheer == 0 && A.flinch == 0, "reset forgets");
}

int test_nightanim_run(void) {
    memset(&G, 0, sizeof G);
    test_nightanim_ghosts();
    test_nightanim_shots();
    test_reactions();
    return failures;
}

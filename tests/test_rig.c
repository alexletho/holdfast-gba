// Host tests for the puppet maths (3ds/source/rig.c), the rig tables (rigs.c, rigdata.c) and animations (puppet.c).
#include "rig.h"
#include "puppet.h"
#include "rigs.h"
#include "rigdata.h"
#include <math.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)
static bool near(float a, float b) { return fabsf(a - b) < 0.01f; }

// body (root), head on the body, eyes on the head; drawn eyes, body, head (eyes first to check the order).
static const RigPart PARTS[] = {
    {10, -1, ROLE_BODY, 10, 20, 0, -5},
    {11, 0, ROLE_HEAD, 10, 10, 0, -3},
    {12, 1, ROLE_EYES, 10, 8, 1, 0},
};
static const uint8_t ORDER[] = {2, 0, 1};
static const Rig RIG = {PARTS, ORDER, 3};

static void test_rest(void) {
    Pose p; pose_rest(&p);
    PartDraw d[3];
    int n = rig_solve(&RIG, &p, 100, 50, 1, 1, d);
    CHECK(n == 3, "three parts drawn");
    CHECK(d[0].sprite == 12 && d[1].sprite == 10 && d[2].sprite == 11, "back-to-front order");
    CHECK(near(d[1].x, 110) && near(d[1].y, 65), "body centre = origin + pivot + centre offset");
    CHECK(near(d[2].x, 110) && near(d[2].y, 57), "head centre at rest");
    CHECK(near(d[0].x, 111) && near(d[0].y, 58), "eyes centre at rest");
    CHECK(near(d[1].angle, 0) && near(d[1].sx, 1) && near(d[1].alpha, 1), "rest: no turn, scale 1, opaque");
}

static void test_turn_and_scale(void) {
    Pose p; pose_rest(&p);
    p.role[ROLE_BODY].angle = (float)M_PI / 2;   // a quarter turn clockwise on screen
    PartDraw d[3];
    rig_solve(&RIG, &p, 0, 0, 1, 1, d);
    // The head pivot sits 10 px above the body pivot: a clockwise quarter turn puts it 10 px to the right.
    CHECK(near(d[2].x, 20 + 3) && near(d[2].y, 20), "child follows the parent's turn");
    CHECK(near(d[2].angle, (float)M_PI / 2) && near(d[0].angle, (float)M_PI / 2), "turns add down the tree");

    pose_rest(&p);
    p.role[ROLE_HEAD].dx = 2; p.role[ROLE_HEAD].sy = 0.5f;
    rig_solve(&RIG, &p, 0, 0, 2, 2, d);
    CHECK(near(d[2].x, 24) && near(d[2].y, 2 * (10 - 1.5f)), "shift, own scale and puppet scale");
    CHECK(near(d[2].sx, 2) && near(d[2].sy, 1) && near(d[0].sy, 1), "scales multiply down the tree");
}

static void test_hidden(void) {
    Pose p; pose_rest(&p);
    p.role[ROLE_HEAD].hidden = true;
    p.role[ROLE_BODY].alpha = 0.5f;
    PartDraw d[3];
    int n = rig_solve(&RIG, &p, 0, 0, 1, 1, d);
    CHECK(n == 2 && d[0].sprite == 12 && d[1].sprite == 10, "a hidden part is skipped, its child is drawn");
    CHECK(near(d[0].alpha, 0.5f), "opacity multiplies down the tree");
}

// A mirrored parent (sx < 0) mirrors its children: positions across its pivot, and a child's own turn shows
// mirrored too (drawn with the opposite angle), so a mirrored cat's gun still kicks its muzzle up.
static void test_mirror(void) {
    Pose p; pose_rest(&p);
    p.role[ROLE_BODY].sx = -1;
    p.role[ROLE_HEAD].angle = 0.3f;
    PartDraw d[3];
    rig_solve(&RIG, &p, 0, 0, 1, 1, d);
    CHECK(near(d[1].sx, -1) && near(d[2].sx, -1) && near(d[0].sx, -1), "the mirror carries down the tree");
    CHECK(near(d[2].angle, -0.3f), "a mirrored child's turn is drawn mirrored");
    // The eyes sit 1 px right of the head's pivot: mirrored and turned with the head, they land left of it.
    float hx = 10, hy = 10, ex = hx - (cosf(0.3f) * 1 - sinf(0.3f) * -2), ey = hy + (sinf(0.3f) * 1 + cosf(0.3f) * -2);
    CHECK(near(d[0].x, ex) && near(d[0].y, ey), "a mirrored child's position");
}

// Every cat rig the game asks for: eyes open and shut (the blink), parents listed before children, sprites that
// exist in the parts atlas. Gun Cats carry their popgun and its muzzle star.
static bool has_role(const Rig *r, int role) {
    for (int i = 0; i < r->n; i++) if (r->parts[i].role == role) return true;
    return false;
}
static void test_rig_tables(void) {
    CHECK(rig_for_tile((Tile){0, K_SENTRY, 1}) == NULL, "no rig for an empty tile");
    CHECK(rig_for_tile((Tile){3, K_SENTRY, 0}) != NULL, "the Yarn has a rig");
    CHECK(rig_for_enemy(E_GRUNT) != NULL, "the Mouse has a rig");
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++)
            CHECK(rig_for_enemy(a) != NULL && (a == b || rig_for_enemy(a) != rig_for_enemy(b)), "each mouse type has its own rig");
    const int kinds[4] = {K_SENTRY, K_LAUNCHER, K_LANCER, K_FROST};
    for (int k = 0; k < 4; k++)
        for (int tier = 1; tier <= 4; tier++) {
            const Rig *r = rig_for_tile((Tile){5, (uint8_t)kinds[k], (uint8_t)tier});
            CHECK(r != NULL, "Tower, Gun, Archer and Ice Cats I-IV have rigs");
            if (!r) continue;
            CHECK(has_role(r, ROLE_EYES) && has_role(r, ROLE_EYES_SHUT), "a cat has open and shut eyes");
            CHECK(has_role(r, ROLE_GUN) == (kinds[k] == K_LAUNCHER) && has_role(r, ROLE_MUZZLE) == (kinds[k] == K_LAUNCHER),
                  "only Gun Cats hold a popgun");
            CHECK(has_role(r, ROLE_BOW) == (kinds[k] == K_LANCER) && has_role(r, ROLE_STRING_U) == (kinds[k] == K_LANCER) && has_role(r, ROLE_STRING_L) == (kinds[k] == K_LANCER), "only Archer Cats hold a bow and its string");
            CHECK(has_role(r, ROLE_PUFF) == (kinds[k] == K_FROST), "only Ice Cats have a frost puff");
            for (int j = 0; j < 4; j++)
                CHECK(j == k || r != rig_for_tile((Tile){5, (uint8_t)kinds[j], (uint8_t)tier}), "each family has its own rig");
            bool seen[64] = {false};
            for (int i = 0; i < r->n; i++) {
                CHECK(r->parts[i].parent < i, "parents are listed before children");
                CHECK(r->parts[i].sprite < PARTS_COUNT, "every sprite is in the parts atlas");
                CHECK(r->order[i] < r->n && !seen[r->order[i]], "the draw order lists each part once");
                if (r->order[i] < 64) seen[r->order[i]] = true;
            }
        }
}

// The Gun Cat's shot: the popgun kicks up and settles, a cork-pop star shows at the muzzle for 4 frames, and the
// cat faces the side it fires.
static void test_gun_shot(void) {
    Pose p;
    Tile gun = {41, K_LAUNCHER, 2};
    puppet_tile(&p, gun, 500, &(PuppetTimes){0}, false);
    CHECK(p.role[ROLE_MUZZLE].hidden, "no muzzle star at rest");
    CHECK(near(p.role[ROLE_GUN].angle, 0) && p.role[ROLE_BODY].sx > 0, "at rest: the gun level, facing right");
    PuppetTimes t = {.shot = 500, .shotDir = 1};
    puppet_tile(&p, gun, 501, &t, false);
    CHECK(!p.role[ROLE_MUZZLE].hidden, "the muzzle star pops at shot + 1");
    puppet_tile(&p, gun, 503, &t, false);
    CHECK(near(p.role[ROLE_GUN].angle, -0.5f), "the gun has kicked up by shot + 3");
    puppet_tile(&p, gun, 505, &t, false);
    CHECK(p.role[ROLE_MUZZLE].hidden, "and is gone by shot + 5");
    puppet_tile(&p, gun, 500 + PUPPET_SHOT_FRAMES, &t, false);
    CHECK(near(p.role[ROLE_GUN].angle, 0), "the gun is level again when the shot ends");
    t.shotDir = -1;
    puppet_tile(&p, gun, 502, &t, false);
    CHECK(p.role[ROLE_BODY].sx < 0, "firing left, the cat faces left");
    puppet_tile(&p, gun, 502, &t, true);
    CHECK(p.role[ROLE_BODY].sx < 0, "also with full idle");
}

// The Archer Cat's shot: the right paw (resting on the string) draws back 0.9 rad over 5 frames, the string halves
// follow it (the upper turns one way, the lower the other) and the bow tilts 0.15; it lets go in 2 and settles by the end; it faces the side it shoots, like the Gun Cat.
static void test_archer_shot(void) {
    Pose p;
    Tile archer = {57, K_LANCER, 3};
    puppet_tile(&p, archer, 700, &(PuppetTimes){0}, false);
    CHECK(near(p.role[ROLE_PAW_R].angle, 0) && near(p.role[ROLE_BOW].angle, 0) && near(p.role[ROLE_STRING_U].angle, 0) && p.role[ROLE_BODY].sx > 0, "at rest: paw, bow and string still, facing right");
    PuppetTimes t = {.shot = 700, .shotDir = 1};
    puppet_tile(&p, archer, 702, &t, false);
    CHECK(p.role[ROLE_PAW_R].angle < 0 && p.role[ROLE_PAW_R].angle > -0.9f, "the draw is under way at shot + 2");
    puppet_tile(&p, archer, 705, &t, false);
    CHECK(p.role[ROLE_PAW_R].angle < -0.3f, "the paw is drawn back at shot + 5");
    CHECK(near(p.role[ROLE_PAW_R].angle, -0.9f) && near(p.role[ROLE_BOW].angle, 0.15f), "fully drawn: paw -0.9, bow 0.15");
    CHECK(p.role[ROLE_STRING_U].angle < -0.3f && p.role[ROLE_STRING_L].angle > 0.3f, "the string is pulled back by the paw: its halves turn apart");
    puppet_tile(&p, archer, 706, &t, false);
    CHECK(p.role[ROLE_PAW_R].angle > -0.6f, "the release snaps it back in 2 frames");
    puppet_tile(&p, archer, 700 + PUPPET_SHOT_FRAMES, &t, false);
    CHECK(near(p.role[ROLE_PAW_R].angle, 0) && near(p.role[ROLE_BOW].angle, 0) &&
          near(p.role[ROLE_STRING_U].angle, 0) && near(p.role[ROLE_STRING_L].angle, 0), "paw, bow and string are at rest when the shot ends");
    t.shotDir = -1;
    puppet_tile(&p, archer, 702, &t, true);
    CHECK(p.role[ROLE_BODY].sx < 0, "shooting left, the cat faces left, also with full idle");
    for (int tier = 1; tier <= 4; tier++) CHECK(rig_for_tile((Tile){57, K_LANCER, (uint8_t)tier}) != NULL, "Archer I-IV have rigs");
}

// The Ice Cat's shot: a frost puff in front of the mouth grows 0.3 -> 1.1 and fades over 12 frames while the head
// tips forward 0.1 rad. Full idle adds a shiver (body dx within 0.3 px at 10 Hz, its own phase); blink-only has none.
static void test_ice_shot_and_shiver(void) {
    Pose p;
    Tile ice = {91, K_FROST, 3};
    puppet_tile(&p, ice, 900, &(PuppetTimes){0}, false);
    CHECK(p.role[ROLE_PUFF].hidden, "no frost puff at rest");
    PuppetTimes t = {.shot = 900};
    puppet_tile(&p, ice, 903, &t, false);
    CHECK(!p.role[ROLE_PUFF].hidden, "the puff shows at shot + 3");
    CHECK(p.role[ROLE_PUFF].sx > 0.3f && p.role[ROLE_PUFF].sx < 1.1f && near(p.role[ROLE_PUFF].sx, p.role[ROLE_PUFF].sy), "and is growing");
    float early = p.role[ROLE_PUFF].sx, a3 = p.role[ROLE_PUFF].alpha;
    CHECK(p.role[ROLE_HEAD].angle > 0.05f, "the head tips forward");
    puppet_tile(&p, ice, 910, &t, false);
    CHECK(p.role[ROLE_PUFF].sx > early && p.role[ROLE_PUFF].alpha < a3, "it grows and fades");
    puppet_tile(&p, ice, 912, &t, false);
    CHECK(p.role[ROLE_PUFF].hidden, "the puff is gone after 12 frames");
    puppet_tile(&p, ice, 900 + PUPPET_SHOT_FRAMES, &t, false);
    CHECK(near(p.role[ROLE_HEAD].angle, 0), "the head is level when the shot ends");

    float lo = 0, hi = 0;
    int moved = 0;
    for (uint32_t f = 0; f < 120; f++) {
        puppet_tile(&p, ice, f, &(PuppetTimes){0}, false);
        CHECK(near(p.role[ROLE_BODY].dx, 0), "blink-only idle: no shiver");
        puppet_tile(&p, ice, f, &(PuppetTimes){0}, true);
        float dx = p.role[ROLE_BODY].dx;
        if (dx < lo) lo = dx;
        if (dx > hi) hi = dx;
        moved += fabsf(dx) > 0.05f;
    }
    CHECK(lo >= -0.3001f && hi <= 0.3001f && (hi - lo) > 0.2f, "full idle: the body shivers within +-0.3 px");
    CHECK(moved > 60, "and keeps shivering");
    // Its own phase from the seed: two Ice Cats are not in step.
    int differ = 0;
    for (uint32_t f = 0; f < 6; f++) {
        Pose q;
        puppet_tile(&p, ice, f, &(PuppetTimes){0}, true);
        puppet_tile(&q, (Tile){92, K_FROST, 3}, f, &(PuppetTimes){0}, true);
        differ += !near(p.role[ROLE_BODY].dx, q.role[ROLE_BODY].dx);
    }
    CHECK(differ > 0, "different seeds shiver out of step");
}

// Animations: the cat blinks now and then (eyes or shut eyes, never both), a merge pop ends at rest,
// blink-only idle keeps everything but the eyes still.
static void test_cat_anim(void) {
    Pose p;
    const Tile cat3 = {77, K_SENTRY, 3}, cat4 = {5, K_SENTRY, 4}, cat1 = {5, K_SENTRY, 1};
    int shut = 0, both = 0;
    for (uint32_t f = 0; f < 600; f++) {
        puppet_tile(&p, cat3, f, &(PuppetTimes){0}, false);
        bool open = !p.role[ROLE_EYES].hidden, closed = !p.role[ROLE_EYES_SHUT].hidden;
        shut += closed;
        both += open == closed;
        CHECK(near(p.role[ROLE_BODY].sy, 1) && near(p.role[ROLE_TAIL].angle, 0) && near(p.role[ROLE_HEAD].angle, 0),
              "blink-only idle: nothing else moves");
    }
    CHECK(both == 0, "eyes open or shut, never both or neither");
    CHECK(shut > 5 && shut < 120, "blinks a few times in 10 s");

    int moved = 0;
    for (uint32_t f = 0; f < 300; f++) { puppet_tile(&p, cat3, f, &(PuppetTimes){0}, true); moved += !near(p.role[ROLE_TAIL].angle, 0); }
    CHECK(moved > 200, "full idle: the tail sways");

    PuppetTimes t = {.pop = 1000};
    puppet_tile(&p, cat4, 1002, &t, false);
    CHECK(p.role[ROLE_STAR4].hidden, "stars wait during the pop");
    for (int i = 0; i < 4; i++) {   // star i appears at pop + 6 i
        puppet_tile(&p, cat4, 1000 + 6 * (uint32_t)i - 1, &t, false);
        if (i) CHECK(p.role[ROLE_STAR1 + i].hidden, "a star waits for its turn");
        puppet_tile(&p, cat4, 1000 + 6 * (uint32_t)i, &t, false);
        CHECK(!p.role[ROLE_STAR1 + i].hidden, "a star shows 6 frames after the one before");
    }
    puppet_tile(&p, cat4, 1000 + PUPPET_POP_FRAMES, &t, false);
    CHECK(!p.role[ROLE_STAR4].hidden && near(p.role[ROLE_BODY].sx, 1) && near(p.role[ROLE_STAR4].sx, 1), "the pop ends at rest");

    t = (PuppetTimes){.shot = 500};
    puppet_tile(&p, cat1, 504, &t, false);
    CHECK(p.role[ROLE_PAW_R].angle < -1.0f, "the paw is up early in a swipe");
    puppet_tile(&p, cat1, 500 + PUPPET_SHOT_FRAMES, &t, false);
    CHECK(near(p.role[ROLE_PAW_R].angle, 0), "and back down when it ends");
}

static void test_mouse_anim(void) {
    Pose p;
    float lo = 0, hi = 0;
    for (uint32_t f = 0; f < 40; f++) {
        puppet_mouse(&p, 0, 9, f, 0, false);
        if (p.role[ROLE_LEG_FL].dy < lo) lo = p.role[ROLE_LEG_FL].dy;
        if (p.role[ROLE_LEG_FL].dy > hi) hi = p.role[ROLE_LEG_FL].dy;
        CHECK(near(p.role[ROLE_LEG_FL].dy, p.role[ROLE_LEG_BR].dy) && near(p.role[ROLE_LEG_FL].dy, -p.role[ROLE_LEG_FR].dy),
              "diagonal legs step together");
    }
    CHECK(lo < -0.5f && hi > 0.5f, "the legs scurry");
    puppet_mouse(&p, 0, 9, 3, 4, false);
    CHECK(p.flash > 0.5f, "a hit mouse flashes white");
}

// How often the legs come round (upward zero crossings of a front leg) over n frames.
static int leg_cycles(int type, uint32_t seed, int n) {
    Pose p;
    float prev = 0;
    int c = 0;
    for (int f = 0; f < n; f++) {
        puppet_mouse(&p, type, seed, (uint32_t)f, 0, false);
        float v = p.role[ROLE_LEG_FL].dy;
        if (f && prev < 0 && v >= 0) c++;
        prev = v;
    }
    return c;
}
// Frames whose legs are exactly where they were the frame before.
static int leg_holds(int type, uint32_t seed, int n) {
    Pose p;
    float prev = 99;
    int c = 0;
    for (int f = 0; f < n; f++) {
        puppet_mouse(&p, type, seed, (uint32_t)f, 0, false);
        if (p.role[ROLE_LEG_FL].dy == prev) c++;
        prev = p.role[ROLE_LEG_FL].dy;
    }
    return c;
}

// Mouse, Shrew, Rat and Rat King: each walks at its own period, the Rat glints, the King stomps and his crown bobs,
// a slowed mouse is frosted and shivers, and none of them walk in step.
static void test_mouse_types(void) {
    const int PERIOD[4] = {16, 10, 22, 28};
    Pose p, q;
    for (int t = 0; t < 4; t++) {
        int c = leg_cycles(t, 4, 1120), want = 1120 / PERIOD[t];
        CHECK(c >= want - 3 && c <= want + 3, "each mouse type's legs come round at its own period");
        CHECK(rig_for_enemy(t) != NULL, "every type has a rig");
    }
    CHECK(leg_holds(E_RUNNER, 4, 700) > leg_holds(E_GRUNT, 4, 700) + 5, "the Shrew's walk twitches (a one-frame hitch now and then)");
    int a = 0, b = 0;
    for (int f = 0; f < 700; f++) {   // the hitch frames: different mice hitch at different frames
        puppet_mouse(&p, E_RUNNER, 1, (uint32_t)f, 0, false);
        puppet_mouse(&q, E_RUNNER, 2, (uint32_t)f, 0, false);
        a += p.role[ROLE_LEG_FL].dy != q.role[ROLE_LEG_FL].dy;
        b++;
    }
    CHECK(a > b / 2, "two Shrews are not in step");

    // body bounce: Rat 1.2 px, King 2 px
    float lo[4] = {99, 99, 99, 99}, hi[4] = {-99, -99, -99, -99};
    float clo = 99, chi = -99;
    for (int t = 0; t < 4; t++)
        for (uint32_t f = 0; f < 120; f++) {
            puppet_mouse(&p, t, 7, f, 0, false);
            float d = p.role[ROLE_BODY].dy;
            if (d < lo[t]) lo[t] = d;
            if (d > hi[t]) hi[t] = d;
            if (t == E_BOSS) {
                if (p.role[ROLE_CROWN].dy < clo) clo = p.role[ROLE_CROWN].dy;
                if (p.role[ROLE_CROWN].dy > chi) chi = p.role[ROLE_CROWN].dy;
            }
        }
    CHECK(hi[E_BRUTE] - lo[E_BRUTE] > 1.1f && hi[E_BRUTE] - lo[E_BRUTE] < 1.3f, "the Rat bounces 1.2 px");
    CHECK(hi[E_BOSS] - lo[E_BOSS] > 1.9f && hi[E_BOSS] - lo[E_BOSS] < 2.1f, "the Rat King stomps 2 px");
    CHECK(chi - clo > 0.9f && chi - clo < 1.1f, "the crown bobs 1 px on each stomp");

    // the Rat's armour glints once every 3 s, at a time of its own
    int shown = 0, first1 = -1, first2 = -1;
    for (uint32_t f = 0; f < 360; f++) {
        puppet_mouse(&p, E_BRUTE, 1, f, 0, false);
        puppet_mouse(&q, E_BRUTE, 2, f, 0, false);
        if (!p.role[ROLE_GLINT].hidden) { shown++; if (first1 < 0) first1 = (int)f; }
        if (!q.role[ROLE_GLINT].hidden && first2 < 0) first2 = (int)f;
    }
    CHECK(shown >= 20 && shown <= 60, "the Rat's glint plays for a short while, twice in 6 s");
    CHECK(first1 != first2, "Rats glint out of step");
    puppet_mouse(&p, E_GRUNT, 1, 0, 0, false);
    CHECK(p.role[ROLE_GLINT].hidden, "the Mouse has no glint");
    CHECK(has_role(rig_for_enemy(E_BRUTE), ROLE_ARMOR) && has_role(rig_for_enemy(E_BRUTE), ROLE_GLINT), "the Rat wears armour");
    CHECK(has_role(rig_for_enemy(E_BOSS), ROLE_CROWN) && has_role(rig_for_enemy(E_BOSS), ROLE_CAPE), "the King has a crown and a cape");
    {   // the crown sits on the head, above the face (not at the chin): its pivot is well above the head's
        const Rig *k = rig_for_enemy(E_BOSS);
        float crownY = 1e9f, headY = -1e9f;
        for (int i = 0; i < k->n; i++) {
            if (k->parts[i].role == ROLE_CROWN) crownY = k->parts[i].py;
            if (k->parts[i].role == ROLE_HEAD) headY = k->parts[i].py;
        }
        CHECK(crownY < headY - 3, "the Rat King's crown is on top of his head, above his eyes");
    }
    CHECK(!has_role(rig_for_enemy(E_GRUNT), ROLE_CROWN) && !has_role(rig_for_enemy(E_RUNNER), ROLE_ARMOR), "no crown or armour on the small ones");

    // slowed: frost 1 and a +-0.4 px shiver at 15 Hz
    puppet_mouse(&p, E_GRUNT, 3, 10, 0, false);
    CHECK(p.frost == 0 && p.role[ROLE_BODY].dx == 0, "a mouse that is not slowed is not frosted");
    float dxLo = 9, dxHi = -9;
    bool steady = true;
    for (uint32_t f = 0; f < 60; f++) {
        puppet_mouse(&p, E_BRUTE, 3, f, 0, true);
        puppet_mouse(&q, E_BRUTE, 3, f + 4, 0, true);
        CHECK(p.frost == 1, "a slowed mouse is fully frosted");
        if (p.role[ROLE_BODY].dx < dxLo) dxLo = p.role[ROLE_BODY].dx;
        if (p.role[ROLE_BODY].dx > dxHi) dxHi = p.role[ROLE_BODY].dx;
        steady = steady && near(p.role[ROLE_BODY].dx, q.role[ROLE_BODY].dx);
    }
    CHECK(near(dxLo, -0.4f) && near(dxHi, 0.4f) && steady, "a slowed mouse shivers 0.4 px, 15 times a second");
    puppet_mouse(&p, E_GRUNT, 3, 3, 4, true);
    CHECK(p.flash > 0.5f && p.frost == 1, "hit and slowed: both are set (the flash wins on screen)");
    p.frost = 0.7f;
    pose_rest(&p);
    CHECK(p.frost == 0, "pose_rest clears the frost");
}

// Chests I-IV and the five raw tiles: rigs of their own (not cats), parents first, sprites in the atlas.
static void test_chest_and_raw_rigs(void) {
    const Rig *seen[16];
    int n = 0;
    for (int tier = 1; tier <= 4; tier++) {
        const Rig *r = rig_for_tile((Tile){9, K_CACHE, (uint8_t)tier});
        CHECK(r != NULL, "chests I-IV have rigs");
        if (!r) continue;
        CHECK(has_role(r, ROLE_LID) && has_role(r, ROLE_GLINT) && has_role(r, ROLE_BODY) && has_role(r, ROLE_CARD),
              "a chest has a body, a lid, a glint and a card");
        CHECK(!has_role(r, ROLE_EYES) && !has_role(r, ROLE_HEAD), "a chest is not a cat");
        CHECK(has_role(r, ROLE_STAR1 + tier - 1) && (tier == 4 || !has_role(r, ROLE_STAR1 + tier)), "a chest has its level's stars");
        CHECK(has_role(r, ROLE_GLOW) == (tier == 4), "only the Gold Chest glows");
        seen[n++] = r;
    }
    const int kinds[5] = {K_SENTRY, K_LAUNCHER, K_LANCER, K_FROST, K_CACHE};
    for (int k = 0; k < 5; k++) {
        const Rig *r = rig_for_tile((Tile){9, (uint8_t)kinds[k], 0});
        CHECK(r != NULL, "every kind has a raw tile rig");
        if (!r) continue;
        CHECK(!has_role(r, ROLE_CARD), "raw tiles have no card");
        CHECK(has_role(r, ROLE_LEAF) == (kinds[k] == K_LAUNCHER), "only the catnip has leaves");
        CHECK(has_role(r, ROLE_ITEM) == (kinds[k] == K_CACHE), "only the coin has an item that turns");
        CHECK(has_role(r, ROLE_GLINT) == (kinds[k] == K_FROST), "only the ice cube has a glint");
        seen[n++] = r;
    }
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < i; j++) CHECK(seen[i] != seen[j], "each chest and raw tile has its own rig");
        const Rig *r = seen[i];
        bool order[64] = {false};
        for (int q = 0; q < r->n; q++) {
            CHECK(r->parts[q].parent < q, "parents are listed before children");
            CHECK(r->parts[q].sprite < PARTS_COUNT, "every sprite is in the parts atlas");
            CHECK(r->order[q] < r->n && !order[r->order[q]], "the draw order lists each part once");
            if (r->order[q] < 64) order[r->order[q]] = true;
        }
    }
}

// Opening a chest: the lid flips back around its hinge to past -1.5 rad within 8 frames of PuppetTimes.open and
// stays there; before that it is shut.
static void test_chest_open(void) {
    Pose p;
    for (int tier = 1; tier <= 4; tier++) {
        Tile chest = {31, K_CACHE, (uint8_t)tier};
        PuppetTimes t = {.open = 200};
        puppet_tile(&p, chest, 199, &t, true);
        CHECK(near(p.role[ROLE_LID].angle, 0), "the lid is shut before it opens");
        puppet_tile(&p, chest, 204, &t, true);
        CHECK(p.role[ROLE_LID].angle < -0.8f && p.role[ROLE_LID].angle > -1.9f, "the lid is on its way");
        puppet_tile(&p, chest, 208, &t, true);
        CHECK(p.role[ROLE_LID].angle < -1.5f, "the lid is flipped back 8 frames after the open");
        puppet_tile(&p, chest, 230, &t, false);
        CHECK(p.role[ROLE_LID].angle < -1.5f, "and stays open");
        CHECK(p.role[ROLE_GLINT].hidden, "no glint on an opening chest");
    }
}

// Chests pop on a merge like cats do and end at rest.
static void test_chest_pop(void) {
    Pose p;
    PuppetTimes t = {.pop = 1000};
    Tile chest = {8, K_CACHE, 4};
    puppet_tile(&p, chest, 1002, &t, false);
    CHECK(p.role[ROLE_STAR4].hidden && p.role[ROLE_BODY].sx < 0.9f, "a chest pops in small, its stars waiting");
    puppet_tile(&p, chest, 1000 + PUPPET_POP_FRAMES, &t, false);
    CHECK(!p.role[ROLE_STAR4].hidden && near(p.role[ROLE_BODY].sx, 1) && near(p.role[ROLE_LID].angle, 0), "the pop ends at rest, lid shut");
}

// Idle: the chest's glint pulses now and then (full idle only), out of step between chests; the lid stays shut.
static void test_chest_idle(void) {
    Pose p, q;
    int still = 0, shown = 0, differ = 0;
    for (uint32_t f = 0; f < 1200; f++) {
        puppet_tile(&p, (Tile){5, K_CACHE, 3}, f, &(PuppetTimes){0}, false);
        still += p.role[ROLE_GLINT].hidden;
        puppet_tile(&p, (Tile){5, K_CACHE, 3}, f, &(PuppetTimes){0}, true);
        shown += !p.role[ROLE_GLINT].hidden;
        CHECK(near(p.role[ROLE_LID].angle, 0) && near(p.role[ROLE_BODY].sx, 1), "an idle chest keeps its lid shut and its shape");
        puppet_tile(&q, (Tile){6, K_CACHE, 3}, f, &(PuppetTimes){0}, true);
        differ += p.role[ROLE_GLINT].hidden != q.role[ROLE_GLINT].hidden || !near(p.role[ROLE_GLINT].sx, q.role[ROLE_GLINT].sx);
    }
    CHECK(still == 1200, "blink-only idle: no glint");
    CHECK(shown > 40 && shown < 600, "full idle: the glint shows for a moment every few seconds");
    CHECK(differ > 20, "chests glint out of step");
}

// The Ice Cat's puff fades to nothing over its last 4 frames: its alpha only falls, no frame drops it by more than 0.15.
static void test_puppet_ice_puff_fades(void) {
    Pose p;
    Tile ice = {91, K_FROST, 3};
    PuppetTimes t = {.shot = 900};
    float prev = 1.0f, last = 0;
    int mono = 1, big = 0, shown = 0;
    for (uint32_t f = 900; f <= 916; f++) {
        puppet_tile(&p, ice, f, &t, false);
        float a = p.role[ROLE_PUFF].hidden ? 0.0f : p.role[ROLE_PUFF].alpha;
        if (a > 0) shown++;
        if (f > 902 || a > 0) {
            if (a > prev + 1e-6f) mono = 0;
            if (prev - a > 0.15f + 1e-4f) big++;
            prev = a;
        }
        last = a;
    }
    CHECK(shown >= 10, "the puff shows for its 12 frames");
    CHECK(mono, "its alpha only falls");
    CHECK(big == 0, "no step bigger than 0.15, the cut included");
    CHECK(last == 0, "and it ends at 0");
}

// Raw tiles in full idle: catnip leaves sway, the feather sways, the ice cube glints, the coin turns (sx = cos,
// period 3 s, its own phase); blink-only idle keeps them all still.
static void test_raw_idle(void) {
    Pose p, q;
    float lo = 9, hi = -9, leaf = 0, feather = 0;
    int glint = 0, differ = 0;
    for (uint32_t f = 0; f < 360; f++) {
        puppet_tile(&p, (Tile){14, K_CACHE, 0}, f, &(PuppetTimes){0}, true);
        float c = p.role[ROLE_ITEM].sx;
        if (c < lo) lo = c;
        if (c > hi) hi = c;
        CHECK(fabsf(c) <= 1.001f, "the coin never grows past its size");
        puppet_tile(&q, (Tile){15, K_CACHE, 0}, f, &(PuppetTimes){0}, true);
        differ += !near(p.role[ROLE_ITEM].sx, q.role[ROLE_ITEM].sx);
        puppet_tile(&p, (Tile){3, K_LAUNCHER, 0}, f, &(PuppetTimes){0}, true);
        if (fabsf(p.role[ROLE_LEAF].angle) > leaf) leaf = fabsf(p.role[ROLE_LEAF].angle);
        puppet_tile(&p, (Tile){4, K_LANCER, 0}, f, &(PuppetTimes){0}, true);
        if (fabsf(p.role[ROLE_BODY].angle) > feather) feather = fabsf(p.role[ROLE_BODY].angle);
        puppet_tile(&p, (Tile){5, K_FROST, 0}, f, &(PuppetTimes){0}, true);
        glint += !p.role[ROLE_GLINT].hidden;
        for (int k = 0; k < 5; k++) {
            const int kinds[5] = {K_SENTRY, K_LAUNCHER, K_LANCER, K_FROST, K_CACHE};
            puppet_tile(&p, (Tile){14, (uint8_t)kinds[k], 0}, f, &(PuppetTimes){0}, false);
            CHECK(near(p.role[ROLE_BODY].angle, 0) && near(p.role[ROLE_LEAF].angle, 0) && near(p.role[ROLE_ITEM].sx, 1) &&
                  p.role[ROLE_GLINT].hidden, "blink-only idle: raw tiles keep still");
        }
    }
    CHECK(lo < -0.9f && hi > 0.9f, "the coin turns right round");
    CHECK(leaf > 0.05f && leaf < 0.3f, "catnip leaves sway a little");
    CHECK(feather > 0.05f && feather < 0.3f, "the feather sways a little");
    CHECK(glint > 5 && glint < 180, "the ice cube glints now and then");
    CHECK(differ > 200, "coins turn out of step");
    puppet_tile(&p, (Tile){14, K_CACHE, 0}, 90, &(PuppetTimes){0}, true);
    puppet_tile(&q, (Tile){14, K_CACHE, 0}, 90 + 180, &(PuppetTimes){0}, true);
    CHECK(near(p.role[ROLE_ITEM].sx, q.role[ROLE_ITEM].sx), "the coin turns once in 3 s");
}

// Iceberg Cats I-IV: a small sleepy cat on a berg in the sea row. Each has its own rig (a cat's head and blinking eyes
// on a ROLE_ITEM berg, its level's stars, no card; only IV has a crown and a glow). Blink-only idle keeps the berg
// still; full idle bobs berg and cat together, dy within +-0.8 px, once in 4 s, out of step between icebergs.
static void test_iceberg_rigs(void) {
    const Rig *seen[4];
    for (int tier = 1; tier <= 4; tier++) {
        const Rig *r = rig_for_tile((Tile){9, K_ICEBERG, (uint8_t)tier});
        CHECK(r != NULL, "icebergs I-IV have rigs");
        if (!r) continue;
        seen[tier - 1] = r;
        CHECK(has_role(r, ROLE_ITEM) && has_role(r, ROLE_BODY) && has_role(r, ROLE_HEAD), "an iceberg cat has a berg, a body and a head");
        CHECK(has_role(r, ROLE_EYES) && has_role(r, ROLE_EYES_SHUT), "the iceberg cat blinks");
        CHECK(!has_role(r, ROLE_CARD), "no card: it sits on the water");
        CHECK(has_role(r, ROLE_STAR1 + tier - 1) && (tier == 4 || !has_role(r, ROLE_STAR1 + tier)), "an iceberg has its level's stars");
        CHECK(has_role(r, ROLE_GLOW) == (tier == 4) && has_role(r, ROLE_HAT) == (tier == 4), "only the level IV berg has a crown and a glow");
        CHECK(!has_role(r, ROLE_GUN) && !has_role(r, ROLE_PUFF) && !has_role(r, ROLE_BOW), "no weapons");
        for (int c = 0; c < 4; c++)
            CHECK(r != rig_for_tile((Tile){9, (uint8_t)c, (uint8_t)tier}), "an iceberg cat is no other family's cat");
        bool order[64] = {false};
        for (int q = 0; q < r->n; q++) {
            CHECK(r->parts[q].parent < q, "parents are listed before children");
            CHECK(r->parts[q].sprite < PARTS_COUNT, "every sprite is in the parts atlas");
            CHECK(r->order[q] < r->n && !order[r->order[q]], "the draw order lists each part once");
            if (r->order[q] < 64) order[r->order[q]] = true;
        }
    }
    for (int i = 0; i < 4; i++) for (int j = 0; j < i; j++) CHECK(seen[i] != seen[j], "each level has its own rig");
    CHECK(rig_for_tile((Tile){0, K_ICEBERG, 2}) == NULL, "no rig for an empty tile");

    Pose p, q;
    float lo = 9, hi = -9;
    int shut = 0, both = 0, differ = 0;
    for (uint32_t f = 0; f < 600; f++) {
        puppet_tile(&p, (Tile){21, K_ICEBERG, 3}, f, &(PuppetTimes){0}, false);
        CHECK(near(p.role[ROLE_ITEM].dy, 0) && near(p.role[ROLE_BODY].dy, 0) && near(p.role[ROLE_BODY].sy, 1) &&
              near(p.role[ROLE_TAIL].angle, 0), "blink-only idle: berg and cat keep still");
        shut += !p.role[ROLE_EYES_SHUT].hidden;
        both += p.role[ROLE_EYES].hidden == p.role[ROLE_EYES_SHUT].hidden;
        puppet_tile(&p, (Tile){21, K_ICEBERG, 3}, f, &(PuppetTimes){0}, true);
        float d = p.role[ROLE_ITEM].dy;
        if (d < lo) lo = d;
        if (d > hi) hi = d;
        CHECK(near(p.role[ROLE_BODY].dy, 0) && near(p.role[ROLE_HEAD].dy, 0), "the cat rides its berg (a child part), no extra shift");
        puppet_tile(&q, (Tile){22, K_ICEBERG, 3}, f, &(PuppetTimes){0}, true);
        differ += !near(p.role[ROLE_ITEM].dy, q.role[ROLE_ITEM].dy);
    }
    CHECK(both == 0 && shut > 5 && shut < 120, "the iceberg cat blinks like the others");
    CHECK(lo < -0.7f && lo >= -0.801f && hi > 0.7f && hi <= 0.801f, "full idle bobs the berg +-0.8 px");
    CHECK(differ > 200, "icebergs bob out of step");
    puppet_tile(&p, (Tile){21, K_ICEBERG, 2}, 77, &(PuppetTimes){0}, true);
    puppet_tile(&q, (Tile){21, K_ICEBERG, 2}, 77 + 240, &(PuppetTimes){0}, true);
    CHECK(near(p.role[ROLE_ITEM].dy, q.role[ROLE_ITEM].dy), "the bob's period is 4 s");
    puppet_tile(&p, (Tile){21, K_ICEBERG, 4}, 1002, &(PuppetTimes){.pop = 1000}, false);
    CHECK(p.role[ROLE_STAR4].hidden, "a merge pop holds the stars back");
}

// Reactions: eyes glance toward a mouse (full idle only), a base hit squashes the cat and shuts its eyes for 8 frames,
// a cheer is two 3 px hops with happy shut eyes, each cat starting a little apart.
static void test_reactions(void) {
    Pose p;
    const Tile cats[5] = {{10, K_SENTRY, 2}, {11, K_LAUNCHER, 2}, {12, K_LANCER, 2}, {13, K_FROST, 2}, {14, K_ICEBERG, 2}};
    for (int i = 0; i < 5; i++) {
        Tile t = cats[i];
        int down = 0, up = 0, still = 0;
        for (uint32_t f = 0; f < 300; f++) {
            puppet_tile(&p, t, f, &(PuppetTimes){.lookY = 1}, true);
            down += p.role[ROLE_EYES].dy > 0.9f && p.role[ROLE_EYES].dy <= 1.001f;
            puppet_tile(&p, t, f, &(PuppetTimes){.lookY = -1}, true);
            up += p.role[ROLE_EYES].dy < -0.9f && p.role[ROLE_EYES].dy >= -1.001f;
            puppet_tile(&p, t, f, &(PuppetTimes){.lookY = 1}, false);
            still += near(p.role[ROLE_EYES].dy, 0) && near(p.role[ROLE_EYES_SHUT].dy, 0);
        }
        CHECK(down == 300 && up == 300, "full idle: the eyes glance 1 px down or up");
        CHECK(still == 300, "blink-only idle: the eyes stay put");
        puppet_tile(&p, t, 10, &(PuppetTimes){0}, true);
        CHECK(near(p.role[ROLE_EYES].dy, 0), "no mouse: eyes look ahead");

        PuppetTimes f8 = {.flinch = 1000};
        for (int full = 0; full < 2; full++) {
            Pose calm;   // the same frame without the flinch: the squash is 0.9 of whatever the idle makes
            puppet_tile(&calm, t, 1000, &(PuppetTimes){0}, full);
            puppet_tile(&p, t, 1000, &f8, full);
            CHECK(near(p.role[ROLE_BODY].sy, 0.9f * calm.role[ROLE_BODY].sy) && p.role[ROLE_EYES].hidden && !p.role[ROLE_EYES_SHUT].hidden, "flinch: squashed, eyes shut");
            puppet_tile(&calm, t, 1007, &(PuppetTimes){0}, full);
            puppet_tile(&p, t, 1007, &f8, full);
            CHECK(near(p.role[ROLE_BODY].sy, 0.9f * calm.role[ROLE_BODY].sy) && p.role[ROLE_EYES].hidden, "flinch lasts 8 frames");
            puppet_tile(&calm, t, 1008, &(PuppetTimes){0}, full);
            puppet_tile(&p, t, 1008, &f8, full);
            CHECK(near(p.role[ROLE_BODY].sy, calm.role[ROLE_BODY].sy), "flinch is over after 8 frames");
        }
        // Cheer: the hops stay in a window, peak 3 px up, twice, eyes shut throughout; the start is staggered by id.
        PuppetTimes ch = {.cheer = 2000};
        float low = 0, prev = 0; int peaks = 0, shutAll = 1;
        uint32_t first = 0, last = 0;
        for (uint32_t f = 1990; f < 2100; f++) {
            puppet_tile(&p, t, f, &ch, false);
            float d = p.role[ROLE_BODY].dy;
            if (d < low) low = d;
            if (d < -0.01f) { if (!first) first = f; last = f; shutAll &= p.role[ROLE_EYES].hidden && !p.role[ROLE_EYES_SHUT].hidden; }
            if (d < -0.01f && prev >= -0.01f) peaks++;   // each time the cat leaves the ground
            prev = d;
        }
        CHECK(low < -2.9f && low >= -3.001f, "cheer: hops 3 px");
        CHECK(peaks == 2, "cheer: two hops");
        CHECK(shutAll && first >= 2000 && last < 2000 + 20 + 30, "cheer: eyes shut, all within 50 frames of the cheer");
        puppet_tile(&p, t, 2100, &ch, false);
        CHECK(near(p.role[ROLE_BODY].dy, 0), "cheer ends at rest");
    }
    int starts[20] = {0}, distinct = 0;
    for (uint16_t id = 1; id <= 40; id++) {
        uint32_t first = 0;
        for (uint32_t f = 2000; f < 2060 && !first; f++) {
            puppet_tile(&p, (Tile){id, K_SENTRY, 1}, f, &(PuppetTimes){.cheer = 2000}, false);
            if (p.role[ROLE_BODY].dy < -0.01f) first = f - 2000;
        }
        CHECK(first < 21, "stagger is under 20 frames");
        if (first < 20 && !starts[first]++) distinct++;
    }
    CHECK(distinct >= 8, "cats start their hop at different frames (no lockstep)");
    // Raw tiles and chests ignore it all.
    PuppetTimes all = {.flinch = 1000, .cheer = 1000, .lookY = 1};
    Pose q;
    puppet_tile(&p, (Tile){30, K_CACHE, 1}, 1003, &all, true);
    puppet_tile(&q, (Tile){30, K_CACHE, 1}, 1003, &(PuppetTimes){0}, true);
    CHECK(near(p.role[ROLE_BODY].sy, q.role[ROLE_BODY].sy) && near(p.role[ROLE_BODY].dy, q.role[ROLE_BODY].dy), "chests ignore reactions");
    puppet_tile(&p, (Tile){31, K_SENTRY, 0}, 1003, &all, true);
    puppet_tile(&q, (Tile){31, K_SENTRY, 0}, 1003, &(PuppetTimes){0}, true);
    CHECK(near(p.role[ROLE_BODY].sy, q.role[ROLE_BODY].sy) && near(p.role[ROLE_BODY].dy, q.role[ROLE_BODY].dy), "raw tiles ignore reactions");
}

// A card icon holds one still pose at frame 0: the blink must not decide its eyes (ids 26, 92 and 168 blink at 0).
static void test_icon_eyes(void) {
    Pose p;
    Tile cat = {26, K_SENTRY, 1};
    puppet_tile(&p, cat, 0, NULL, false);
    CHECK(p.role[ROLE_EYES].hidden && !p.role[ROLE_EYES_SHUT].hidden, "tile 26 is mid-blink at frame 0");
    puppet_open_eyes(&p);
    CHECK(!p.role[ROLE_EYES].hidden && p.role[ROLE_EYES_SHUT].hidden, "the icon pose has its eyes open");
}


// Captain Whiskers, the guide: a puppet of head, body, eyes (open and shut), a closed and an open mouth, ears, cap,
// tail and the paw with the spyglass. Every part's pivot lies inside its image, the whole is about 64 x 64 px, and the
// pose idles (blink, a gentle bob) or talks (the mouth opens and closes 6-8 times a second, the head bobs a little).
static void test_rig_guide(void) {
    const Rig *r = &RIG_GUIDE;
    const int need[] = {ROLE_BODY, ROLE_HEAD, ROLE_EYES, ROLE_EYES_SHUT, ROLE_MOUTH, ROLE_MOUTH_OPEN, ROLE_EAR_L, ROLE_EAR_R, ROLE_HAT, ROLE_TAIL, ROLE_PAW_R};
    for (size_t i = 0; i < sizeof need / sizeof need[0]; i++) CHECK(has_role(r, need[i]), "the guide has every part it moves");
    CHECK(r->n >= 8 && r->n <= 16, "a modest number of parts");
    bool seen[64] = {false};
    for (int i = 0; i < r->n; i++) {
        const RigPart *q = &r->parts[i];
        CHECK(q->parent < i, "parents are listed before children");
        CHECK(q->sprite < PARTS_COUNT, "every sprite is in the parts atlas");
        CHECK(r->order[i] < r->n && !seen[r->order[i]], "the draw order lists each part once");
        seen[r->order[i]] = true;
        // The image is PART_SIZE px at 2x, drawn at half size, its centre (cx, cy) from the pivot: the pivot is inside.
        float hw = PART_SIZE[q->sprite][0] / 4.0f, hh = PART_SIZE[q->sprite][1] / 4.0f;
        CHECK(fabsf(q->cx) < hw && fabsf(q->cy) < hh, "a part's pivot lies inside its image");
    }
    // Each hinge sits where the character needs it (screen px in the 64 x 64 cell): the neck, the shoulder, the tail's root,
    // the ears' and the cap's bases; a misplaced hinge turns its part around the wrong point.
    static const struct { int role; float x, y; } HINGE[] = {
        {ROLE_BODY, 32, 57.6f}, {ROLE_HEAD, 32, 39.7f}, {ROLE_PAW_R, 43.5f, 49.9f}, {ROLE_TAIL, 19.8f, 59.5f},
        {ROLE_EAR_L, 19.8f, 17.9f}, {ROLE_EAR_R, 44.2f, 17.9f}, {ROLE_HAT, 32, 17.9f}, {ROLE_EYES, 32, 25.6f}, {ROLE_MOUTH, 32, 34.6f},
    };
    for (size_t h = 0; h < sizeof HINGE / sizeof HINGE[0]; h++)
        for (int i = 0; i < r->n; i++)
            if (r->parts[i].role == HINGE[h].role)
                CHECK(fabsf(r->parts[i].px - HINGE[h].x) < 2.5f && fabsf(r->parts[i].py - HINGE[h].y) < 2.5f, "a hinge is where the part turns");
    // At rest the picture fills about 64 x 64 px.
    Pose p; pose_rest(&p);
    PartDraw d[64];
    int n = rig_solve(r, &p, 0, 0, 1, 1, d);
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < n; i++) {
        float hw = PART_SIZE[d[i].sprite][0] / 4.0f, hh = PART_SIZE[d[i].sprite][1] / 4.0f;
        if (d[i].x - hw < x0) x0 = d[i].x - hw;
        if (d[i].x + hw > x1) x1 = d[i].x + hw;
        if (d[i].y - hh < y0) y0 = d[i].y - hh;
        if (d[i].y + hh > y1) y1 = d[i].y + hh;
    }
    CHECK(x1 - x0 > 52 && x1 - x0 < 76 && y1 - y0 > 52 && y1 - y0 < 76, "the guide is about 64 x 64 px");

    // Quiet: the eyes blink now and then (open or shut, never both), the mouth stays closed, a gentle bob.
    int shut = 0, bad = 0;
    float lo = 99, hi = -99;
    for (uint32_t f = 0; f < 600; f++) {
        puppet_guide_pose(&p, f, false, 5);
        bool open = !p.role[ROLE_EYES].hidden, closed = !p.role[ROLE_EYES_SHUT].hidden;
        shut += closed;
        bad += open == closed;
        CHECK(!p.role[ROLE_MOUTH].hidden && p.role[ROLE_MOUTH_OPEN].hidden, "quiet: the mouth is closed");
        if (p.role[ROLE_BODY].dy < lo) lo = p.role[ROLE_BODY].dy;
        if (p.role[ROLE_BODY].dy > hi) hi = p.role[ROLE_BODY].dy;
    }
    CHECK(bad == 0, "eyes open or shut, never both or neither");
    CHECK(shut > 5 && shut < 120, "the guide blinks a few times in 10 s");
    CHECK(hi - lo > 0.3f && hi - lo < 1.5f, "a gentle bob of under 1.5 px");

    // Talking at the same frame differs from quiet; the mouth works at 6-8 Hz, the head bobs a little.
    Pose q;
    int differ = 0, flips = 0;
    bool prev = false;
    float hlo = 99, hhi = -99;
    for (uint32_t f = 0; f < 60; f++) {
        puppet_guide_pose(&p, f, false, 5);
        puppet_guide_pose(&q, f, true, 5);
        differ += p.role[ROLE_MOUTH_OPEN].hidden != q.role[ROLE_MOUTH_OPEN].hidden || !near(p.role[ROLE_HEAD].dy, q.role[ROLE_HEAD].dy);
        CHECK(q.role[ROLE_MOUTH].hidden != q.role[ROLE_MOUTH_OPEN].hidden, "one mouth shows at a time");
        bool o = !q.role[ROLE_MOUTH_OPEN].hidden;
        if (f && o != prev) flips++;
        prev = o;
        if (q.role[ROLE_HEAD].dy < hlo) hlo = q.role[ROLE_HEAD].dy;
        if (q.role[ROLE_HEAD].dy > hhi) hhi = q.role[ROLE_HEAD].dy;
    }
    CHECK(differ > 20, "a talking pose differs from a quiet one at the same frame");
    CHECK(flips >= 11 && flips <= 17, "the mouth opens and closes 6-8 times a second (2 flips each)");
    CHECK(hhi - hlo > 0.4f && hhi - hlo < 2.0f, "the head bobs a little while talking");
    // Talking guides still blink, and two guides are not in step.
    int tshut = 0, apart = 0;
    for (uint32_t f = 0; f < 600; f++) {
        puppet_guide_pose(&p, f, true, 5);
        puppet_guide_pose(&q, f, true, 9);
        tshut += !p.role[ROLE_EYES_SHUT].hidden;
        apart += p.role[ROLE_EYES_SHUT].hidden != q.role[ROLE_EYES_SHUT].hidden;
    }
    CHECK(tshut > 5, "the guide blinks while it talks");
    CHECK(apart > 0, "different seeds blink out of step");
    int bob = 0, sway = 0, tail = 0;
    for (uint32_t f = 0; f < 120; f++) {
        puppet_guide_pose(&p, f, false, 5);
        puppet_guide_pose(&q, f, false, 9);
        bob += !near(p.role[ROLE_BODY].dy, q.role[ROLE_BODY].dy);
        sway += !near(p.role[ROLE_PAW_R].angle, q.role[ROLE_PAW_R].angle);
        tail += !near(p.role[ROLE_TAIL].angle, q.role[ROLE_TAIL].angle);
    }
    CHECK(bob > 60 && sway > 60 && tail > 60, "different seeds bob and sway out of step");
}

int test_rig_run(void) {
    test_icon_eyes();
    test_rest();
    test_turn_and_scale();
    test_hidden();
    test_mirror();
    test_rig_tables();
    test_cat_anim();
    test_gun_shot();
    test_archer_shot();
    test_ice_shot_and_shiver();
    test_puppet_ice_puff_fades();
    test_mouse_anim();
    test_mouse_types();
    test_chest_and_raw_rigs();
    test_chest_open();
    test_chest_pop();
    test_chest_idle();
    test_raw_idle();
    test_iceberg_rigs();
    test_reactions();
    test_rig_guide();
    return failures;
}

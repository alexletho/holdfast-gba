#include "rigs.h"
#include <stddef.h>
#include "rigdata.h"

static const Rig *const TOWER[4] = {&RIG_TOWER1, &RIG_TOWER2, &RIG_TOWER3, &RIG_TOWER4};
static const Rig *const GUN[4] = {&RIG_GUN1, &RIG_GUN2, &RIG_GUN3, &RIG_GUN4};
static const Rig *const ARCHER[4] = {&RIG_ARCHER1, &RIG_ARCHER2, &RIG_ARCHER3, &RIG_ARCHER4};
static const Rig *const ICE[4] = {&RIG_ICE1, &RIG_ICE2, &RIG_ICE3, &RIG_ICE4};

static const Rig *const CHEST[4] = {&RIG_CHEST1, &RIG_CHEST2, &RIG_CHEST3, &RIG_CHEST4};

static const Rig *const BERG[4] = {&RIG_BERG1, &RIG_BERG2, &RIG_BERG3, &RIG_BERG4};

const Rig *rig_for_tile(Tile t) {
    if (!t.id) return NULL;
    int tier = t.tier > 4 ? 4 : t.tier;
    switch (t.kind) {
    case K_SENTRY: return tier == 0 ? &RIG_YARN : TOWER[tier - 1];
    case K_LAUNCHER: return tier == 0 ? &RIG_CATNIP : GUN[tier - 1];
    case K_LANCER: return tier == 0 ? &RIG_FEATHER : ARCHER[tier - 1];
    case K_FROST: return tier == 0 ? &RIG_ICECUBE : ICE[tier - 1];
    case K_CACHE: return tier == 0 ? &RIG_COIN : CHEST[tier - 1];
    case K_ICEBERG: return tier == 0 ? NULL : BERG[tier - 1];   // K_ICEBERG is past K_COUNT: a switch, no table indexed by kind
    default: return NULL;
    }
}

const Rig *rig_for_enemy(int type) {
    switch (type) {
    case E_GRUNT: return &RIG_MOUSE;
    case E_RUNNER: return &RIG_SHREW;
    case E_BRUTE: return &RIG_RAT;
    case E_BOSS: return &RIG_RATKING;
    default: return NULL;
    }
}

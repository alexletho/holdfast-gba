// Game texts shared by the GBA and 3DS builds.
#ifndef TEXTS_H
#define TEXTS_H
#include <stdint.h>
#include "game.h"

#define HELP_PAGES 9

extern const char *const RAW_NAME[K_COUNT], *const BUILT_NAME[K_COUNT], *const CHEST_NAME[MAX_TIER + 1],
    *const ENEMY_NAME[E_COUNT], *const ROLE_SHORT[K_COUNT], *const PERK_TITLE[P_COUNT], *const PERK_TEXT[P_COUNT],
    *const EVENT_NAME[EVT_COUNT], *const EVENT_SHORT[EVT_COUNT], *const EVENT_TEXT[EVT_COUNT], *const RIVAL_NAME[6],
    *const HELP_TITLE[HELP_PAGES], *const HELP_TEXT[HELP_PAGES];
extern const char *const BASE_NAME, *const BLOCK_NAME, *const WATER_NAME, *const WATER_THE;
extern const int16_t RIVAL_DAY[6];

const char *roman(int tier);

#endif

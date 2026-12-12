// Game texts shared by the GBA and 3DS builds.
#include "texts.h"

// ---- Names: cats defend the cattery from mice -------------------------------------

const char *const BASE_NAME = "cattery";
const char *const RAW_NAME[K_COUNT] = {"Yarn", "Catnip", "Feather", "Ice Cube", "Coin"};
const char *const BUILT_NAME[K_COUNT] = {"Tower Cat", "Gun Cat", "Archer Cat", "Ice Cat", "Chest"};
const char *const CHEST_NAME[MAX_TIER + 1] = {"", "Wooden Chest", "Iron Chest", "Silver Chest", "Gold Chest"};
const char *const ENEMY_NAME[E_COUNT] = {"Mouse", "Shrew", "Rat", "Rat King"};
const char *const BLOCK_NAME = "Iceberg Cat";   // lives in the sea under the board
const char *const WATER_NAME = "Sea";
const char *const WATER_THE = "the sea";
const char *const ROLE_SHORT[K_COUNT] = {"Area", "Row", "Column", "Slow", "Moves"};
const char *const PERK_TITLE[P_COUNT] = {"Long Days", "Fortify", "Quick Paws", "Piercing Shots", "Quick Draw",
                                          "Biting Frost", "Deep Pockets", "Reinforcements", "Open a Door", "Cut a Window",
                                          "Extra Choice", "Place a piece", "Hearts", "Deep Water"};
const char *const PERK_TEXT[P_COUNT] = {
    "+2 moves every day.", "+2 max hearts (up to 25) and heal fully.", "Tower Cats shoot 25% faster.",
    "(retired)", "Archer Cats shoot 35% faster.", "Ice Cats also hurt mice.",
    "Chests give more moves.", "Two raw tiles become level II cats.",
    "Turns a wall into a door you can use.", "Turns a wall into a window to peek through.",
    "See 3 rewards after every boss, not 2.", "Goes on any cell, replacing that tile.",
    "Raises max hearts and heals that many.", "Icebergs slow mice 25% more."};
const char *const EVENT_NAME[EVT_COUNT] = {"", "Fog", "Heatwave", "Storm", "Cold Snap", "Full Moon", "Tailwind",
                                            "Bounty Week", "Swarm Season", "Iron Season", "Rat Mob", "Earthquake", "Festival"};
const char *const EVENT_SHORT[EVT_COUNT] = {"", "Fog", "Heat", "Rain", "Cold", "Moon", "Wind", "Rich", "Rush", "Iron", "Mob", "Jolt", "Fest"};   // fit the 4-wide margin
const char *const EVENT_TEXT[EVT_COUNT] = {"",
    "Tonight's mice are hidden, and Tower Cats shoot 20% slower.",
    "Mice move 25% faster and Ice Cats slow them less.",
    "Gun and Archer Cats shoot slower, but mice are 10% slower.",
    "Mice are 20% slower, but Tower Cats shoot a bit slower.",
    "40% more mice come each night.",
    "All your cats shoot 20% faster.",
    "Chests pay more and you get 1 extra move each day.",
    "Many more mice turn into fast Shrews.",
    "Many more mice turn into armored Rats.",
    "The Rat King won't come alone: a mob of mice comes with it.",
    "The board shuffles at every dawn.",
    "+20 moves today, but 40% more mice come each night."};
const char *const RIVAL_NAME[6] = {"Whiskers", "Mittens", "Biscuit", "Luna", "Pepper", "Socks"};
const int16_t RIVAL_DAY[6] = {34, 27, 21, 16, 11, 7};

const char *const HELP_TITLE[HELP_PAGES] = {
    "The goal",
    "Moving tiles",
    "Building cats",
    "Your cats",
    "Moves and hearts",
    "The wall",
    "Mice",
    "The Rat King",
    "Buttons"};
const char *const HELP_TEXT[HELP_PAGES] = {
    "Keep the cattery standing as many days as you can. By day you move tiles to build cats. At night mice swim up the 7 lanes from the sea, and each one that reaches the wall costs hearts. At 0 hearts the run is over.",
    "A picks a tile, then a direction pushes it one step, swapping it with its neighbour. Each push costs a move. Line up 3 of a kind and they merge into one, a level up. Push a tile off the left, right or bottom edge to toss it. L undoes.",
    "3 Yarn make a Tower Cat, 3 Catnip a Gun Cat, 3 Feathers an Archer Cat, 3 Ice Cubes an Ice Cat and 3 Coins a Chest. 3 cats of the same level make one of the next level, up to IV. Higher levels shoot faster.",
    "Tower Cat: hits mice on its cell and the 8 around it. Gun Cat: fires along its row. Archer Cat: shoots down its lane and out over the sea. Ice Cat: slows mice on its cell. Push one DOWN into the sea to make an Iceberg.",
    "You get 7 to 10 moves a day, more after a night without damage. Unused moves carry over. Big matches and chain reactions give bonus moves, and Chests open for moves. Push Yarn from the top row UP into the wall: +1 heart.",
    "The wall at the top holds the next tile for each lane. Windows (a reward) let you see it. Doors let you use it: A, then DOWN. Mice that reach a door do double damage.",
    "Mouse: 2 Tower Cat hits or 1 from other cats. Costs 1 heart. Shrew: twice as fast, just as tough. Costs half a heart. Rat: armored, 4 Tower Cat hits or 2 from others. Costs 1.5 hearts. More come every night, 1% faster each day.",
    "Comes every 7th night. That day, a red arrow shows its lane. Slow, with lots of health. Killed or at the wall, it bursts into many mice. Beat it to pick a reward. Some weeks also bring an event.",
    "A: pick up / put down. D-pad: move. Hold B: see a cat's range and what it can merge with. L: undo. R twice: start the night. START: menu. At night, A changes the speed."};

const char *roman(int tier) { return tier == 1 ? "I" : tier == 2 ? "II" : tier == 3 ? "III" : "IV"; }

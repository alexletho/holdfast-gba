// The shared, platform-free rules, compiled into this program as one unit so the GBA front end
// (source/main.c and friends) is never built for the 3DS.
#include "../../source/game.c"
#include "../../source/texts.c"
// The scenario setups (set:crowd, set:burst, ...) serve the script build and the stress build.
#if defined(SCRIPT) || defined(STRESS)
#include "../../tests/scenarios.c"
#endif

// Buttons that stand for a thing can show the game's own model of it. The host takes one picture of each model per start and per reload.
#pragma once
#include "game.h"
#include "models.h"
#define MINI 256                 // dots across one picture
#define MINIS 8                  // pictures in a row
typedef struct { int icon, model; float turn, tilt; uint32_t a, b; } Portrait; // turn, tilt: from where it is seen. a, b: its two colours
typedef struct { float right[4], up[4], deep[4]; uint32_t a, b, pad[2]; } Mini; // where a corner lands in the picture: three directions, each with a shift
static const Portrait PORTRAIT[] = {
    {I_BOAT, M_TRAWLER, .75f, .34f, 0xe0553d, 0xe0553d}, {I_LORRY, M_LORRY, .75f, .34f, 0x2f86b0, 0x2f86b0}, {I_CANNERY, M_CANNERY, .70f, .42f, 0xe0553d, 0xe0553d}, {I_BIGGER, M_BIGGER, .70f, .42f, 0xe0553d, 0xe0553d},
    {I_GENERATOR, M_GENERATOR, .70f, .42f, 0, 0}, {I_SOLAR, M_SOLAR, .70f, .50f, 0, 0}, {I_LINE, M_POLE, .80f, .20f, 0x9a734c, 0x9a734c},
    {I_TRAIN, M_ENGINE, .75f, .26f, 0, 0}, {I_FARM, M_FARM, .70f, .42f, 0xb5402c, 0xb5402c}, {I_MILL, M_MILL, .70f, .42f, 0xe0553d, 0xe0553d}, {I_SCHOOL, M_SCHOOL, .70f, .42f, 0xf6f1e4, 0x2f86b0}, {I_FORGE, M_FORGE, .70f, .42f, 0xe0553d, 0xe0553d}, {I_SHELLS, M_SHELLS, .70f, .42f, 0xe0553d, 0xe0553d}, {I_BASE, M_BASE, .70f, .42f, 0x6f8a4c, 0x6f8a4c}, {I_KILN, M_KILN, .70f, .42f, 0x2f86b0, 0x2f86b0},
    {I_ROAD, M_GOOD + 15, .70f, .55f, 0, 0}, {I_GRID, M_GOOD + 16, .70f, .55f, 0, 0},
    {I_STORE, M_STORE, .70f, .42f, 0x2f86b0, 0x2f86b0}, {I_CRANE, M_CRANE, .70f, .22f, 0xe0452e, 0xe0452e}, {I_PORT, M_COASTER, .75f, .34f, 0x2f86b0, 0xe0553d}, {I_HOUSE, M_WONDERS, .70f, .34f, 0xf4ecd8, 0xc9482f}, {I_LIGHT, M_LIGHT, .60f, .20f, 0xf4ecd8, 0xe0553d}, {I_GEM, M_CRYSTAL, .60f, .30f, 0x35c4b5, 0x35c4b5},
#define GOOD(g, turn, tilt) {-1 - (g), M_GOOD + (g), turn, tilt, 0, 0}
    GOOD(0, .35f, .18f), GOOD(1, .30f, .42f), GOOD(2, .40f, .22f), GOOD(3, .60f, .50f), GOOD(4, .35f, .38f), GOOD(5, .55f, .42f), GOOD(6, .40f, .25f), GOOD(7, .35f, .12f), GOOD(8, .50f, .42f), GOOD(9, .65f, .45f), GOOD(10, .70f, .35f), GOOD(11, .45f, .16f), GOOD(12, .35f, .30f), {-14, M_CAR, .75f, .34f, 0xe0553d, 0xe0553d}, GOOD(14, .70f, .62f),
    {-16, M_GOOD + 13, .60f, .36f, 0, 0}, {-17, M_PARASOL, .50f, .28f, 0xe0553d, 0xfdf6e8}, {-18, M_STALL, .60f, .32f, 0xe0553d, 0xfdf6e8}, // a bit of everything, visitors, and the shops
    {-20, M_SOLDIER + 5, .75f, .16f, 0x35b55c, 0x35b55c}, {-21, M_GUN, .55f, .28f, 0x35b55c, 0x35b55c}, {-22, M_AIRGUN, .75f, .22f, 0x35b55c, 0x35b55c}, // your army
#undef GOOD
};
#define PORTRAITS ((int)(sizeof PORTRAIT / sizeof *PORTRAIT))
_Static_assert(sizeof PORTRAIT / sizeof *PORTRAIT == PICTURES, "count the pictures again in game.h");
static inline int portrait(int icon) { // or -1 - a good
    for (int i = 0; i < PORTRAITS; i++) if (PORTRAIT[i].icon == icon) return i; return -1; }

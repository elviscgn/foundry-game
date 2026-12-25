// Buttons that stand for a thing can show the game's own model of it. The host takes one picture of each model per start and per reload.
#pragma once
#include "game.h"
#include "models.h"
#define MINI 160                 // dots across one picture
#define MINIS 8                  // pictures in a row
typedef struct { int icon, model; float turn, tilt; uint32_t a, b; } Portrait; // turn, tilt: from where it is seen. a, b: its two colours
typedef struct { float right[4], up[4], deep[4]; uint32_t a, b, pad[2]; } Mini; // where a corner lands in the picture: three directions, each with a shift
static const Portrait PORTRAIT[] = {
    {I_BOAT, M_TRAWLER, .75f, .34f, 0xe0553d, 0xe0553d}, {I_LORRY, M_LORRY, .75f, .34f, 0x2f86b0, 0x2f86b0}, {I_CANNERY, M_CANNERY, .70f, .42f, 0xe0553d, 0xe0553d}, {I_BIGGER, M_BIGGER, .70f, .42f, 0xe0553d, 0xe0553d},
    {I_GENERATOR, M_GENERATOR, .70f, .42f, 0, 0}, {I_SOLAR, M_SOLAR, .70f, .50f, 0, 0}, {I_LINE, M_POLE, .95f, .20f, 0x9a734c, 0x9a734c},
    {I_FARM, M_FARM, .70f, .42f, 0xb5402c, 0xb5402c}, {I_MILL, M_MILL, .70f, .42f, 0xe0553d, 0xe0553d},
    {I_STORE, M_STORE, .70f, .42f, 0x2f86b0, 0x2f86b0}, {I_CRANE, M_CRANE, .70f, .22f, 0xe0452e, 0xe0452e}, {I_PORT, M_COASTER, .75f, .34f, 0x2f86b0, 0xe0553d}, {I_HOUSE, M_WONDERS, .70f, .34f, 0xf4ecd8, 0xc9482f}, {I_LIGHT, M_LIGHT, .60f, .20f, 0xf4ecd8, 0xe0553d}, {I_GEM, M_CRYSTAL, .60f, .30f, 0x35c4b5, 0x35c4b5},
};
#define PORTRAITS ((int)(sizeof PORTRAIT / sizeof *PORTRAIT))
static inline int portrait(int icon) { for (int i = 0; i < PORTRAITS; i++) if (PORTRAIT[i].icon == icon) return i; return -1; }

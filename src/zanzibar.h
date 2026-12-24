// The real Zanzibar (Unguja), packed small by tools/zanzibar.c. North is -z, east is +x, one metre here is ZSCALE metres there.
#pragma once
#include <stdint.h>
#define ZSCALE 22.0
#define ZLON 39.385  // the middle of the map
#define ZLAT -6.098
#define ZCELL 4      // metres between samples
#define ZFAR 150.0f
enum { ZW = 640, ZH = 1024, ZC = 2 }; // samples of the coast; the other layers have one for every ZC x ZC
typedef struct {
    int8_t coast[ZH][ZW];             // how far to the sea, above 0 on land: 127 is ZFAR metres, and the scale is squared, so it is finest at the water
    uint8_t high[ZH / ZC][ZW / ZC];   // real height above the sea, half metres
    uint8_t cover[ZH / ZC][ZW / ZC][4]; // how much is: trees, open fields, houses, mangrove
} Zanzibar;

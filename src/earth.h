// The whole Earth as the game knows it: assets/earth.bin, made by tools/earth.c. Directions are points on a ball of size 1: x at 0 north 90 east, y at the north pole, z at 0 north 0 east.
#pragma once
#include <math.h>
#include <stdint.h>
#define EARTH_POINTS 48000
#define EARTH_FACES 90000
#define EARTH_EDGES 40000
#define EARTH_PROVINCES 150
#define EARTH_ICE 48      // the country number of Antarctica
#define SHORE_W 2048      // the picture of the sea: how far to land, and how deep
#define SHORE_H 1024
#define ONE 32767.f
typedef struct { int16_t p[3]; uint8_t high, col[3], green, spare; } EarthPoint; // high: 40 metres each. col: the colour of the land there. green: how much grows
typedef struct { uint16_t p[3]; uint8_t country, province; } EarthFace;
typedef struct { uint16_t a, b; uint8_t left, right, province[2]; } EarthEdge;    // left, right: the countries on either side seen from outside, 255 for the sea
typedef struct { char name[24]; uint8_t country, spare[3]; float lon, lat, km2; } EarthProvince;
typedef struct Earth_ {
    uint32_t magic, points, faces, edges;
    EarthPoint point[EARTH_POINTS]; EarthFace face[EARTH_FACES]; EarthEdge edge[EARTH_EDGES]; EarthProvince province[EARTH_PROVINCES];
    uint8_t shore[SHORE_H][SHORE_W][2]; // from the south pole up, from 180 west. How far to land (0 to 255 for 0 to 1000 km), how deep (0 to 255 for 0 to 6 km)
} Earth;
#define EARTH_MAGIC 0x31455746u
static inline void earth_dir(float lon, float lat, float p[3]) { lon *= .0174532925f; lat *= .0174532925f; p[0] = cosf(lat) * sinf(lon); p[1] = sinf(lat); p[2] = cosf(lat) * cosf(lon); }

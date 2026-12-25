// The home island: the real Zanzibar, from src/zanzibar.h's map.
#pragma once
#define HOME_X -858.0f // the middle of Stone Town, and half its size. It is drawn bigger than it is, so its front is ours, not the map's
#define HOME_Z 320.0f
#define HOME_HX 172.0f
#define HOME_HZ 215.0f
enum { TREES, FIELDS, HOUSES, MANGROVE }; // what covers the land
float home_shape(float x, float z, uint32_t seed); // height of the land
float home_cover(float x, float z, int what);      // 0..1
float home_east(float x, float z);                 // 0 on the side of Africa, 1 on the side of the ocean
float home_town(float x, float z);                 // metres to the edge of Stone Town, below 0 inside
#define HOME_PEOPLE 7330 // far more than the houses should hold: poor and crowded
#define HOMES_FIRST 30   // houses round the old quarter when you start
#define VILLAGE_HOMES 5    // a new game: a handful of huts by the beach, and all the rest comes because of you
#define VILLAGE_PEOPLE 200
#define VILLAGE_MORE 178   // houses for the people who leave the countryside for the first jobs there are
#define HOME_JOBS 1050
#define PORT_ROOM 125.0f // metres round the harbour that stay open, for what you will build
float home_cloves(float x, float z, uint32_t seed);  // above .5 where the clove farms are

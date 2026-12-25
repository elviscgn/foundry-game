// The railway: one track from the harbour to a station you place, and a train that goes to and fro on it. Saved, so plain numbers only.
#pragma once
#include "play.h"
#define RAIL_NEAR 170.f        // metres from the station: every building this close is served by the train
#define WAGONS 5
#define WAGON 80000            // kilos in one
#define TRAIN_LONG 54.f        // metres, engine and all
#define TRAIN_FAST 32.f        // metres in a second
#define COST_STATION 6000000   // with the train
#define COST_TRACK 12000       // for a metre
#define STATION_X 30.f         // half the size of its yard
#define STATION_Z 8.f
#define RAIL_Z -3.6f           // where the track lies in that yard
#define TRACKP 520             // points along the track, 2 m apart
#define GATES 64
#define RAIL_RISE 1800         // ticks to build it
enum { AT_STATION, TO_QUAY, AT_PORTSIDE, TO_STATION };
typedef struct { uint8_t on, after, doing, spare; float x, z, turn, y; int32_t rise, wait, idle; float at, speed; int32_t raw[WORKS], cans[WORKS], trips; int64_t moved; uint32_t n; float px[ROADP], pz[ROADP]; } Rail; // after: how many things you had built before it. at: metres from the buffers at the port to the end of the train. raw, cans: what is on it, for and from every building

// Worked out again after loading.
typedef struct { int n; float len, x[TRACKP], y[TRACKP], z[TRACKP]; struct { int works; float at, s; } gate[GATES]; int ngate; struct { float x, y, z, turn, s; } cross[24]; int ncross; } Track; // gate: where the lorries of a building cross the track. cross: every crossing, to draw it

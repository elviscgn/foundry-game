// The railway: one track from the harbour to a station you place, and a train that goes to and fro on it. Saved, so plain numbers only.
#pragma once
#include "play.h"
// One drag is one refundable section. End tags are a works index, the quay or open.
enum { SECTIONS = 64, QUAY_END = WORKS, FREE_END, NODES = SECTIONS * ROADP };
typedef struct {
    Road line[SECTIONS], hand;
    int64_t paid[SECTIONS];
    uint32_t count, revision;
    struct { float at, speed; int wait, returning; } train[WORKS];
} Railway;
typedef struct {
    float x[NODES], z[NODES], dist[NODES];
    int prev[NODES], gate[WORKS], trains;
    float run[WORKS], share[WORKS][WORKS]; // how far each train drives, and up to where its way is also the way of another one. Below zero: nowhere
    float both[WORKS][WORKS], two[WORKS], fade[WORKS]; // up to where two trains drive on the very same rails, up to where that has a lane for each direction, and how long the lanes take to become one again
    int8_t side[WORKS][WORKS];   // where its way leaves that of the other one: 1 to the right, -1 to the left, seen from the port
    uint8_t crossing[NODES], twin[NODES];
} RailMap;
#define RAIL_NEAR 170.f        // metres from the station: every building this close is served by the train
#define WAGONS 5
#define WAGON 80000            // kilos in one
#define RAIL_ROOM 4            // times the room for supplies at a factory with track: a train brings days of it at once
#define TRAIN_WORTH 20000      // kilos worth a trip. For less it waits, but never more than a day
#define TRAIN_LONG 54.f        // metres, engine and all
#define CARS (WAGONS + 1)       // on track you draw: the engine and its wagons
#define TRAIN_APART 3.f        // metres past the join where a train is out of the way
#define TRAIN_GAP 4.f          // metres between a train and the one behind it
#define RAIL_LANE 2.5f              // metres from the middle of the bed to each of the two lanes
#define SHED_IN 13.f           // metres of track inside the train shed at the quay. Trains roll in on one lane and out on the other, and unload where you don't see them, so there is always room for the next
#define SHED_END -90.f         // where a train stands in there. It brakes inside, so nobody behind it has to
#define JOIN_0 25.f            // metres before and after a join where the lanes of two ways cross
#define JOIN_1 35.f
#define PATIENCE 2400          // ticks a train waits at a join. Then it goes, whatever happens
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
typedef struct { int n; float len, x[TRACKP], y[TRACKP], z[TRACKP]; struct { int works; float at, s; } gate[GATES]; int ngate; struct { float x, y, z, turn, s; } cross[24]; int ncross;
    Road branch[WORKS]; // detours around town for long sidings
    uint32_t delivered[WORKS], collected[WORKS]; // animated transfers, in game ticks
} Track; // gate: where the lorries of a building cross the track. cross: every crossing, to draw it

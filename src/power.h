// Electricity: plants make it, lines carry it, and everyone on the same lines shares what there is. Plain numbers only, because the first part is saved.
#pragma once
#include <stdint.h>
#define PLANTS 24
#define WIRES 64
#define TOWN (24 + PLANTS)    // the town's end of a line
#define ENDS (TOWN + 1)       // what a line can hang on: your buildings first (WORKS), then the plants, then the town
#define HOME_KW .006f         // what one person at home uses
#define SELLS_AT 1.25f        // what people pay for power: what the fuel for it costs, and a little more
#define BRIGHT .15f           // how much more a town with light earns: its shops and hotels stay open
#define POSTS 18              // the most points along one line
#define PLANT_KW 100          // what one plant makes: enough for a fishery, a warehouse and a farm
#define CLOUDY .25f           // what is left of the sun in a storm
#define COST_GENERATOR 900000 // cheap, but it burns fuel every hour
#define COST_SOLAR 2000000    // dear, and then it is free
#define COST_WIRE 1200        // for a metre
#define WIRE_MOST 600         // metres
#define FUEL_KWH .27f         // kilos of fuel for one kilowatt over one hour
#define ENGINE_X 9.0f         // half the size of a generator's yard
#define ENGINE_Z 7.0f
#define SOLAR_X 17.0f
#define SOLAR_Z 12.5f
#define RESTS .2f            // what a factory with nothing to do still takes
#define HANGS 8.4f            // how high a line hangs on its poles
#define BY_HAND .35f          // a warehouse and a farm go on without power, at this part of their speed
enum { GENERATOR = 1, SOLAR };
typedef struct { uint8_t on, kind, after, spare; float x, z, turn, y; int32_t rise; } Plant; // after: how many things you had built before it. rise: ticks until it runs
typedef struct { uint8_t on, a, b, spare; int32_t rise; } Wire;                               // from one end to another
typedef struct { uint32_t made, own; Plant plant[PLANTS]; Wire wire[WIRES]; float fuel; int32_t burnt; float lit, best; } Power; // own: buildings from before there were lines, each with a little generator of its own. fuel: what a kilo costs today, in cents. burnt: all of it, ever. lit: how much of the town has light. best: the most it ever had, as a house that was built stays

// Worked out from the above whenever somebody asks.
typedef struct { uint8_t net[ENDS], plan[ENDS]; float made[ENDS], need[ENDS], coming[ENDS], wanted[ENDS], share[ENDS], all_coming, all_wanted, town; } Supply; // town: kilowatts the people use right now. Factories come first, the town gets what is left // need: right now, wanted: when all of it works. net: ends with the same number hang together. plan, coming, wanted: the same once everything is built that you have paid for. share: how much of what it needs an end gets
typedef struct { int n; float x[POSTS], y[POSTS], z[POSTS]; } Cable; // where a line hangs: on a wall at both ends and on a pole at every point between
enum { LACK_NONE, LACK_PLANT, LACK_LINE, LACK_MORE }; // what keeps a building from the power it needs: nothing makes any, it only takes a line, or there is too little for all

// The country as plain numbers: people, vehicles, places, roads, goods and money. Nothing here draws, and there are no floats, so every run and every version of the hot loops gives exactly the same answer.
#pragma once
#include <stdint.h>
#ifndef PEOPLE
#define PEOPLE 102400u // a multiple of FEEL_PARTS * 16 and of MOVE_PARTS * 64
#endif
#ifndef CARS
#define CARS 5120u
#endif
#define DRIVERS (CARS * 7 / 10) // the first people own the first vehicles; the rest are trucks
#define PLACES 12288u
#define NODES 1024u  // crossings
#define LINKS 4096u  // one side of a road between two crossings
#define LANES 32u    // destinations planned at once
#define STEP_HZ 60
#define MOVE_PARTS 8u    // a person moves 7.5 times a second, an eighth of them each step
#define FEEL_PARTS 256u  // hunger and mood, every 4 seconds
#define PLACE_PARTS 64u  // shops, farms and works, about once a second
#define UNIT 64          // walking distances: this many to a metre
#define FINE 65536       // driving distances
#define CAR_LEN (8 * FINE)
#define NONE 0xffffu
#define FAR_OFF 0xffffu  // no way there
#define LOAD 100         // what a truck carries
#define PATIENCE 600     // steps a blocked car waits before it squeezes in, so that a ring of full roads can never lock up

enum { G_CLOVES, G_FOOD, G_ORE, G_COAL, G_STEEL, GOODS };
enum { P_HOME, P_SHOP, P_CLOVES, P_FARM, P_MILL, P_PORT };
enum { D_HOME, D_WORK, D_SHOP, D_WALK, D_STUCK, D_RIDE };
enum { C_PARKED, C_DRIVE, C_FETCH, C_LOAD, C_BRING, C_UNLOAD }; // DRIVE: a private car. The others are a truck's job, in order

typedef struct {
    uint64_t step;
    // People. Everyone is always on the way to something: walking to the next corner, or waiting, which is walking through time at pace 1. So one loop moves them all.
    uint16_t along[PEOPLE], stop[PEOPLE]; uint8_t pace[PEOPLE];
    uint8_t food[PEOPLE], mood[PEOPLE], paid[PEOPLE], doing[PEOPLE], due[PEOPLE]; // paid: at most 80. due: 1 when work comes next
    uint16_t link[PEOPLE], goal[PEOPLE], home[PEOPLE], job[PEOPLE]; int32_t purse[PEOPLE];
    // Vehicles. Those on a road stand in a queue: each knows who is ahead and who is behind.
    int32_t pos[CARS], end[CARS], speed[CARS], top[CARS], gap[CARS], ahead[CARS], behind[CARS]; // top: its fastest, this step
    uint16_t clink[CARS], cnext[CARS], cnode[CARS], cdest[CARS], waited[CARS], cfrom[CARS], cto[CARS]; uint8_t cdoing[CARS], good[CARS]; int32_t cargo[CARS], order[CARS];
    uint32_t idle[CARS], nidle; // trucks without a job
    // Roads. Links are sorted by where they start: those out of crossing n are first[n] up to first[n + 1].
    uint32_t nnode, nlink; uint16_t first[NODES + 1], from[LINKS], to[LINKS + 4], len[LINKS], cost[LINKS + 4]; int32_t limit[LINKS], last[LINKS], count[LINKS]; uint8_t shut[LINKS]; int16_t nx[NODES], nz[NODES];
    uint8_t next[NODES][NODES]; // next[here][destination]: which way out, 255 for none. All of it is planned again twice a second, with the traffic of that moment
    uint16_t outward[NODES / LANES][NODES]; uint32_t rounds, plans; // for each group of destinations, the crossings from near to far as they were last time. Planning takes about 9 passes that way
    // Places
    uint32_t nplace; uint8_t kind[PLACES]; uint16_t plink[PLACES], at[PLACES], shop[PLACES]; int32_t stock[PLACES][GOODS], coming[PLACES][GOODS], promised[PLACES][GOODS], till[PLACES], here[PLACES], work[PLACES];
    uint16_t seller[GOODS][PLACES]; uint32_t nseller[GOODS], turn[GOODS];
    // The books
    int64_t treasury, abroad, made[GOODS], used[GOODS], meals, hungry, trips, loads, shifts, unpaid;
} Sim;

// The hot loops. There is a plain C version of each, and faster ones that must give the same answer to the last bit.
typedef struct {
    const char *name;
    uint32_t (*move)(uint16_t *along, const uint16_t *stop, const uint8_t *pace, uint32_t n, uint32_t *out);                    // everyone goes on; lists who got there. n: a multiple of 64
    void (*feel)(uint8_t *food, uint8_t *mood, const uint8_t *paid, uint32_t n);                                                 // n: a multiple of 16
    uint32_t (*drive)(int32_t *pos, int32_t *speed, const int32_t *top, const int32_t *gap, const int32_t *end, uint32_t n, uint32_t *out); // n: a multiple of 16
    uint32_t (*sweep)(uint16_t (*dist)[LANES], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes); // one pass over the crossings, in this order, for LANES destinations; 0 when nothing got shorter
    void (*pick)(uint8_t *next, const uint16_t (*dist)[LANES], const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes); // the way out of every crossing, the first of equals, once the distances are finished. For the destination itself it may be anything
} Hot;
extern const Hot HOT_C, HOT_TUNED, HOT_NEON, HOT_ASM, HOT_BEST;
enum { T_MOVE, T_PEOPLE, T_FEEL, T_GAPS, T_DRIVE, T_CARS, T_PLACES, T_PLAN, TIMES };
void sim_step(Sim *, const Hot *, uint64_t (*clock)(void), uint64_t spent[TIMES]); // clock: only for the speed test, else 0
void sim_begin(Sim *, const Hot *); // after roads, places, people and vehicles are set
void sim_plan(Sim *, const Hot *, uint32_t lane); // ways to destinations lane to lane + LANES
void sim_costs(Sim *);
void sim_siren(Sim *); // everybody drops what they do and goes home
int64_t sim_money(const Sim *), sim_goods(const Sim *, int good); // everything that exists, wherever it is

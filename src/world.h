// Scratch shared by the files that make a world.
#pragma once
#include "game.h"
typedef struct {
    uint32_t seed, n; Inst inst[MAX_INST]; uint16_t what[MAX_INST];
    float shore[GRID * GRID];  // metres to the sea, below 0 in the water
    float sea[GRID * GRID];    // metres to deep water: rivers are shallow, so this tells a beach from a river bank
    float road[GRID * GRID];   // metres to the nearest road's edge
    float built[GRID * GRID];  // 1 under a building or yard
} Make;
int put(Make *, int model, float x, float y, float z, float turn, float wide, float tall, uint32_t a, uint32_t b);
void noise_build(uint8_t out[NOISE][NOISE][4]);
void detail_build(uint8_t out[NOISE][NOISE][4]);

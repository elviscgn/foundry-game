// Shared between the host (window, Metal) and the game (hot-reloaded).
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct { float p[3]; int8_t n[4]; uint8_t c[4]; } Vtx; // n[3]: material, c[3]: wind sway
enum { MAT_SOLID, MAT_GRASS, MAT_CLOUD, MAT_FAR, MAT_LAND }; // land: n is the smooth normal, c is {track distance / 8 m, red soil, unused, unused}

typedef struct { float lo[3], hi[3]; uint32_t first, count, dfirst, dcount; } Chunk; // d*: grass, near only

enum { K_FWD = 1, K_BACK = 2, K_LEFT = 4, K_RIGHT = 8, K_RUN = 16, K_JUMP = 32, K_DOWN = 64, K_ADMIN = 128 };
typedef struct { uint32_t keys; float yaw, pitch; } Input; // yaw/pitch: change this tick

// Survives every reload, even when the rest of State changes shape. Only append to it.
typedef struct { float pos[3], prev[3], vy, yaw, pitch; uint32_t fly, grounded, held; uint64_t tick;
    uint32_t admin, sprint; uint64_t jump_at, fwd_at; float vel[2]; // added in version 2
} Player;

#define TICK_HZ 120
#define WORLD 800.0f
#define CELL 2.0f
#define GRID 401
#define NCHUNK 16
#define MAX_HOUSES 96
#define STATE_VERSION 2

typedef struct { float x, z, hw, hd, c, s; } Block;
typedef struct {
    Player player;
    uint32_t version, size;
    float h[GRID][GRID];
    Block blocks[MAX_HOUSES];
    int nblocks;
} State;

typedef struct {
    Vtx *v; uint32_t cap, nv;
    Chunk chunk[NCHUNK * NCHUNK + 1]; uint32_t nchunk; // last chunk: distant scenery, casts no shadow
    uint32_t water_first, water_count;
} Mesh;

typedef struct {
    size_t state_size;
    void (*init)(State *, int keep_player);
    int (*build)(State *, Mesh *); // 0 on success
    void (*tick)(State *, const Input *);
    void (*place)(State *, float x, float z, float yaw, float pitch);
} GameApi;
const GameApi *game_api(void);
float ground_at(const State *, float x, float z);

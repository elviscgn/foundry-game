// Shared between the host (window, Metal) and the game (hot-reloaded).
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct { float p[3]; int8_t n[4]; uint8_t c[4]; } Vtx; // n[3]: material, c[3]: wind sway
enum { MAT_SOLID, MAT_GRASS, MAT_CLOUD, MAT_FAR, MAT_LAND, MAT_HAND }; // land: n is the smooth normal, c is {track distance / 8 m, red soil, how deep it was dug, ore}

typedef struct { float lo[3], hi[3]; uint32_t first, count, dfirst, dcount; } Chunk; // d*: grass, near only

enum { K_FWD = 1, K_BACK = 2, K_LEFT = 4, K_RIGHT = 8, K_RUN = 16, K_JUMP = 32, K_DOWN = 64, K_ADMIN = 128, K_DIG = 256, K_GRAB = 512, K_TURNL = 1024, K_TURNR = 2048, K_SWAP = 4096 };
// yaw, pitch, zoom: change this tick. cx, cy: the cursor, 0 in the middle, cy 1 at the top, cx scaled to match.
typedef struct { uint32_t keys; float yaw, pitch, zoom, cx, cy; } Input;

// Survives every reload, even when the rest of State changes shape. Only append to it.
typedef struct { float pos[3], prev[3], vy, yaw, pitch; uint32_t fly, grounded, held; uint64_t tick;
    uint32_t admin, sprint; uint64_t jump_at, fwd_at; float vel[2]; // added in version 2
    uint32_t swing; // ticks into the current pickaxe swing
} Player;

#define TICK_HZ 120
#define WORLD 800.0f
#define CELL 2.0f
#define GRID 401
#define NCHUNK 16
#define MAX_HOUSES 96
#define STATE_VERSION 3
#define MAX_PROPS 640
#define SWING_HIT 15u // ticks
#define SWING_LEN 42u

// The camera above the island. Only floats in Pose: they are blended one by one.
#define CAM_FOV 0.76f
enum { CAM_ABOVE = 1, CAM_FOOT };
typedef struct { float at[3], yaw, tilt, dist, lift, foot; } Pose; // foot: 0 above, 1 in first person
typedef struct { Pose now, prev, goal; float held[3]; uint32_t mode, grab; } Cam; // mode 0: never used
typedef struct { float eye[3], at[3], yaw, pitch, fov, foot, dist; } View3;

// What you have dug. Only 8 m bricks you touched take space; the rest is just the island's shape.
#define BRICK 8
#define BX 100
#define BY 12
#define BRICKS 16384
#define DIG_Y0 -24 // lowest layer, metres
#define DIG_NONE 127
#define DIG_UNIT 32.0f // stored steps per metre
enum { EARTH, STONE, IRON, COPPER, COAL, NMAT };
typedef struct {
    uint16_t brick[BY][BX][BX]; uint32_t nbricks; // 0: untouched
    int8_t dig[BRICKS][BRICK * BRICK * BRICK];    // distance to the dug surface, negative is air
    uint32_t bag[8]; uint64_t dug[8];             // carried now, dug ever
    Cam cam;
    uint8_t spare[4096 - sizeof(Cam)];                          // take new saved fields from here, so old saves still load
} World;

typedef struct { float p[3], v[3]; uint32_t col, life; } Chip;
enum { NOTE_NONE, NOTE_WET, NOTE_BLOCKED, NOTE_DEEP, NOTE_FULL, NOTE_SEA };

typedef struct { float x, z, hw, hd, c, s; } Block;
typedef struct { float x, z, r; } Prop;
typedef struct {
    Player player; // saved, along with world
    World world;
    uint32_t version, size; // from here on everything is rebuilt from code
    float h[GRID][GRID];
    Block blocks[MAX_HOUSES];
    int nblocks;
    Prop props[MAX_PROPS]; int nprops; // no digging right under these
    uint8_t soil[GRID][GRID][2];       // {track distance, red soil}
    uint32_t cellv[GRID][GRID];        // where each 2 m land cell sits in the mesh, +1
    uint8_t dirty[BX][BX];             // 8 m columns to redraw
    Chip chips[48]; uint32_t nextchip, note, note_at;
} State;
#define SAVED offsetof(State, version)

#define VCAP 4300000u
#define DYN_HALF 800000u // dug land is rebuilt into one half while the other may still be on screen
#define FX_SLOT 576u     // stone chips, one slot per frame in flight

typedef struct {
    Vtx *v; uint32_t cap, nv;
    Chunk chunk[NCHUNK * NCHUNK + 1]; uint32_t nchunk; // last chunk: distant scenery, casts no shadow
    uint32_t water_first, water_count, hand_first, hand_count, fx_count;
    uint32_t half, used, ndug; uint16_t dug[BX * BX]; Chunk col[BX * BX]; // dug land, by 8 m column
} Mesh;

typedef struct {
    size_t state_size;
    void (*init)(State *, int keep_player);
    int (*build)(State *, Mesh *); // 0 on success
    void (*tick)(State *, const Input *);
    int (*update)(State *, Mesh *, int slot); // redraw what was dug, 1 if land changed
    void (*place)(State *, float x, float z, float yaw, float pitch); // on foot
    void (*view)(State *, float alpha, float look_x, float look_y, View3 *);
} GameApi;
const GameApi *game_api(void);
float ground_at(const State *, float x, float z);
float solid_at(const State *, float x, float y, float z); // above 0 is solid ground
int dig_strike(State *, const float eye[3], const float dir[3], float r); // returns units dug
int dig_update(State *, Mesh *);
int material_at(const State *, int x, int y, int z);
void player_place(State *, float x, float z, float yaw, float pitch);
void cam_ready(State *);
int cam_tick(State *, const Input *, uint32_t hit);
int cam_pick(const State *, float cx, float cy, float hit[3]);
void cam_view(State *, float alpha, float look_x, float look_y, View3 *);
extern const uint32_t MAT_COL[NMAT];
static inline uint32_t fx_first(int slot) { return VCAP - FX_SLOT * (3 - slot); }
static inline uint32_t dyn_first(int half) { return VCAP - FX_SLOT * 3 - DYN_HALF * (2 - half); }

// Player movement. All state lives in State; nothing here may keep static data.
#include "game.h"
#include <math.h>
#include <string.h>

int world_build(State *, Mesh *);
void world_heights(State *);

float ground_at(const State *s, float x, float z) {
    float u = (x + WORLD / 2) / CELL, w = (z + WORLD / 2) / CELL;
    u = fminf(fmaxf(u, 0), GRID - 1.001f); w = fminf(fmaxf(w, 0), GRID - 1.001f);
    int i = (int)u, j = (int)w; u -= i; w -= j;
    float a = s->h[j][i], b = s->h[j][i + 1], c = s->h[j + 1][i], d = s->h[j + 1][i + 1];
    // Same two triangles the mesh draws.
    if ((i + j) & 1) return u > w ? a + (b - a) * u + (d - b) * w : a + (c - a) * w + (d - c) * u;
    return u + w < 1 ? a + (b - a) * u + (c - a) * w : d + (c - d) * (1 - u) + (b - d) * (1 - w);
}

#define PIER_X0 -8.0f
#define PIER_X1 47.0f
#define PIER_Z -5.0f
#define PIER_Y 1.7f
static float floor_at(const State *s, float x, float z, float feet) {
    float g = ground_at(s, x, z);
    if (x > PIER_X0 && x < PIER_X1 && fabsf(z - PIER_Z) < 1.6f && feet > PIER_Y - 0.6f) g = fmaxf(g, PIER_Y);
    return g;
}

static void place(State *s, float x, float z, float yaw, float pitch) {
    Player *p = &s->player;
    p->pos[0] = x; p->pos[2] = z; p->pos[1] = floor_at(s, x, z, 100);
    memcpy(p->prev, p->pos, sizeof p->pos);
    p->yaw = yaw; p->pitch = pitch; p->vy = p->vel[0] = p->vel[1] = 0; p->fly = p->sprint = 0;
}

static void init(State *s, int keep) {
    Player saved = s->player;
    // Coming from an older layout: the bytes past the old fields were something else.
    if (s->version != STATE_VERSION || s->size != sizeof *s) memset((char *)&saved + offsetof(Player, admin), 0, sizeof saved - offsetof(Player, admin));
    memset(s, 0, sizeof *s);
    s->version = STATE_VERSION; s->size = sizeof *s;
    world_heights(s);
    if (keep) s->player = saved; else place(s, 14, 125, 0.02f, -0.15f);
}

static void push_out(const State *s, float *x, float *z) {
    const float r = 0.35f;
    for (int i = 0; i < s->nblocks; i++) {
        const Block *b = &s->blocks[i];
        float dx = *x - b->x, dz = *z - b->z;
        float u = dx * b->c + dz * b->s, v = -dx * b->s + dz * b->c;
        float pu = b->hw + r - fabsf(u), pv = b->hd + r - fabsf(v);
        if (pu <= 0 || pv <= 0) continue;
        if (pu < pv) u += copysignf(pu, u); else v += copysignf(pv, v);
        *x = b->x + u * b->c - v * b->s; *z = b->z + u * b->s + v * b->c;
    }
}

// How fast you move, in metres per second.
#define WALK 7.5f
#define SPRINT 15.0f
#define SNEAK 2.6f
#define SWIM 4.0f
#define FLY 30.0f
#define FLY_FAST 110.0f
#define DOUBLE_TAP 40 // ticks

static void tick(State *s, const Input *in) {
    Player *p = &s->player;
    const float dt = 1.0f / TICK_HZ;
    memcpy(p->prev, p->pos, sizeof p->pos);
    p->yaw = remainderf(p->yaw + in->yaw, 6.2831853f);
    p->pitch = fminf(fmaxf(p->pitch + in->pitch, -1.5f), 1.5f);
    uint32_t k = in->keys, hit = k & ~p->held; p->held = k; p->tick++;

    if (hit & K_ADMIN) { p->admin = !p->admin; p->fly = 0; p->vy = 0; }
    if (hit & K_JUMP) { // double-tap space to fly, admin only
        if (p->admin && p->jump_at && p->tick - p->jump_at < DOUBLE_TAP) { p->fly = !p->fly; p->vy = 0; p->jump_at = 0; }
        else p->jump_at = p->tick;
    }
    if (hit & K_FWD) { if (p->fwd_at && p->tick - p->fwd_at < DOUBLE_TAP) p->sprint = 1; p->fwd_at = p->tick; }
    if (k & K_RUN) p->sprint = 1;
    if (!(k & K_FWD) || (!p->fly && (k & K_DOWN))) p->sprint = 0; // sprint lasts until you let go of W

    float f = !!(k & K_FWD) - !!(k & K_BACK), r = !!(k & K_RIGHT) - !!(k & K_LEFT);
    float sy = sinf(p->yaw), cy = cosf(p->yaw), mx = sy * f + cy * r, mz = -cy * f + sy * r;
    float len = sqrtf(mx * mx + mz * mz);
    if (len > 0) { mx /= len; mz /= len; }
    float x = p->pos[0], z = p->pos[2], y = p->pos[1];
    int swim = !p->fly && y < -0.75f;
    float v = p->fly ? (p->sprint ? FLY_FAST : FLY) : swim ? (p->sprint ? SWIM * 1.6f : SWIM) : (k & K_DOWN) ? SNEAK : p->sprint ? SPRINT : WALK;
    float grip = (p->fly ? 7 : p->grounded || swim ? 16 : 6) * dt; // quick on the ground, softer in the air
    p->vel[0] += (mx * v - p->vel[0]) * grip; p->vel[1] += (mz * v - p->vel[1]) * grip;
    if (len == 0 && hypotf(p->vel[0], p->vel[1]) < 0.05f) p->vel[0] = p->vel[1] = 0;
    float dx = p->vel[0] * dt, dz = p->vel[1] * dt, step = hypotf(dx, dz);

    if (p->fly) {
        x += dx; z += dz;
        y += (!!(k & K_JUMP) - !!(k & K_DOWN)) * (p->sprint ? 45 : 22) * dt;
        float g = fmaxf(floor_at(s, x, z, y), -0.8f);
        if (y <= g) { y = g; if (k & K_DOWN) { p->fly = 0; push_out(s, &x, &z); y = fmaxf(floor_at(s, x, z, y), -0.8f); } } // touch down to land
        y = fminf(y, 300);
    } else {
        // Try the full step, then slide along one axis if the slope is too steep.
        float try[3][2] = {{dx, dz}, {dx, 0}, {0, dz}}; int moved = step == 0;
        for (int i = 0; i < 3 && !moved; i++) {
            float nx = x + try[i][0], nz = z + try[i][1], d = hypotf(try[i][0], try[i][1]);
            if (d > 0 && floor_at(s, nx, nz, y) - fmaxf(y, -0.8f) <= d * 1.5f + 0.02f) { x = nx; z = nz; moved = 1; }
        }
        if (!moved) p->vel[0] = p->vel[1] = 0;
        push_out(s, &x, &z);
        float g = fmaxf(floor_at(s, x, z, y), -0.8f); // -0.8: floating with your head out
        p->vy -= 22 * dt; y += p->vy * dt;
        // Stay glued to the ground when moving downhill.
        int glue = p->grounded && p->vy <= 0 && y - g < step * 1.6f + 0.03f;
        p->grounded = 0;
        if (y <= g || glue) { y = g; p->vy = 0; p->grounded = 1; }
        if (p->grounded && (k & K_JUMP)) { p->vy = 7.4f; p->grounded = 0; }
    }
    float lim = WORLD / 2 - 5;
    p->pos[0] = fminf(fmaxf(x, -lim), lim); p->pos[2] = fminf(fmaxf(z, -lim), lim); p->pos[1] = y;
}

const GameApi *game_api(void) {
    static const GameApi api = { sizeof(State), init, world_build, tick, place };
    return &api;
}

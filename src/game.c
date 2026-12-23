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
    p->yaw = yaw; p->pitch = pitch; p->vy = 0; p->fly = 0;
}

static void init(State *s, int keep) {
    Player saved = s->player;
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

static void tick(State *s, const Input *in) {
    Player *p = &s->player;
    const float dt = 1.0f / TICK_HZ;
    memcpy(p->prev, p->pos, sizeof p->pos);
    p->yaw = remainderf(p->yaw + in->yaw, 6.2831853f);
    p->pitch = fminf(fmaxf(p->pitch + in->pitch, -1.5f), 1.5f);
    if ((in->keys & K_FLY) && !(p->held & K_FLY)) { p->fly = !p->fly; p->vy = 0; }
    p->held = in->keys;

    float f = !!(in->keys & K_FWD) - !!(in->keys & K_BACK), r = !!(in->keys & K_RIGHT) - !!(in->keys & K_LEFT);
    float sy = sinf(p->yaw), cy = cosf(p->yaw), mx = sy * f + cy * r, mz = -cy * f + sy * r;
    float len = sqrtf(mx * mx + mz * mz);
    if (len > 0) { mx /= len; mz /= len; }
    float x = p->pos[0], z = p->pos[2], y = p->pos[1];

    if (p->fly) {
        float v = (in->keys & K_RUN ? 60 : 18) * dt;
        x += mx * v; z += mz * v;
        y += (!!(in->keys & K_JUMP) - !!(in->keys & K_DOWN)) * v;
        y = fminf(fmaxf(y, fmaxf(floor_at(s, x, z, y), -0.8f)), 300);
    } else {
        int swim = y < -0.75f;
        float v = (swim ? 2.2f : in->keys & K_RUN ? 8.5f : 4.6f) * dt;
        // Try the full step, then slide along one axis if the slope is too steep.
        float try[3][2] = {{mx * v, mz * v}, {mx * v, 0}, {0, mz * v}};
        for (int i = 0; i < 3 && len > 0; i++) {
            float nx = x + try[i][0], nz = z + try[i][1], step = hypotf(try[i][0], try[i][1]);
            if (step > 0 && floor_at(s, nx, nz, y) - fmaxf(y, -0.8f) <= step * 1.5f + 0.02f) { x = nx; z = nz; break; }
        }
        push_out(s, &x, &z);
        float g = fmaxf(floor_at(s, x, z, y), -0.8f); // -0.8: floating with your head out
        p->vy -= 20 * dt; y += p->vy * dt;
        p->grounded = 0;
        // Stay glued to the ground when walking downhill.
        if (y <= g || (p->vy <= 0 && p->vy > -1.5f && y - g < 0.12f)) { y = g; p->vy = 0; p->grounded = 1; }
        if (p->grounded && (in->keys & K_JUMP)) { p->vy = 6.5f; p->grounded = 0; }
    }
    float lim = WORLD / 2 - 5;
    p->pos[0] = fminf(fmaxf(x, -lim), lim); p->pos[2] = fminf(fmaxf(z, -lim), lim); p->pos[1] = y;
    p->tick++;
}

const GameApi *game_api(void) {
    static const GameApi api = { sizeof(State), init, world_build, tick, place };
    return &api;
}

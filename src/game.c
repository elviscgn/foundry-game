// Player movement. All state lives in State; nothing here may keep static data.
#include "game.h"
#include "noise.h"
#include <string.h>

float ground_at(const State *s, float x, float z) {
    float u, w; const int i = cell_at(x, &u), j = cell_at(z, &w);
    float a = s->h[j][i], b = s->h[j][i + 1], c = s->h[j + 1][i], d = s->h[j + 1][i + 1];
    // Same two triangles the mesh draws.
    if ((i + j) & 1) return u > w ? a + (b - a) * u + (d - b) * w : a + (c - a) * w + (d - c) * u;
    return u + w < 1 ? a + (b - a) * u + (c - a) * w : d + (c - d) * (1 - u) + (b - d) * (1 - w);
}

// The highest deck of a pier or bridge under your feet, or -1000.
static float deck_at(const State *s, float x, float z, float feet) {
    float best = -1000; for (int i = 0; i < s->ndecks; i++) { const Deck *d = &s->decks[i]; float dx = d->x1 - d->x0, dz = d->z1 - d->z0, l = hyp(dx, dz) + 1e-6f, t = ((x - d->x0) * dx + (z - d->z0) * dz) / (l * l), off = fabsf((x - d->x0) * dz - (z - d->z0) * dx) / l, y = mixf(d->y0, d->y1, clampf(t, 0, 1));
        if (t >= -.3f / l && t <= 1 + .3f / l && off < d->hw && feet > y - .6f) best = fmaxf(best, y); }
    return best;
}
// The floor under a point, looking down from knee height. 1000 means solid there: a wall.
static float floor_at(const State *s, float x, float z, float feet) {
    float g = ground_at(s, x, z), y = feet + 0.6f;
    if (y < g && solid_at(s, x, y, z) > 0) return y - g > -0.6f ? g : 1000;
    if (solid_at(s, x, fminf(y, g) - 0.05f, z) <= 0) { // dug out below: search for the floor
        y = fminf(y, g); while (y > DIG_Y0 && solid_at(s, x, y, z) <= 0) y -= 0.1f;
        float lo = y, hi = y + 0.1f; for (int i = 0; i < 6; i++) { float m = (lo + hi) / 2; if (solid_at(s, x, m, z) > 0) lo = m; else hi = m; } g = lo;
    } else if (y < g) g = 1000;
    return g > 999 ? g : fmaxf(g, deck_at(s, x, z, feet));
}

// Is there room for your body here? Checks chest and head, a little ahead of where you're going.
static int room(const State *s, float x, float y, float z, float dx, float dz) {
    float l = hyp(dx, dz), ax = l > 0 ? dx / l * .32f : 0, az = l > 0 ? dz / l * .32f : 0;
    for (int i = 0; i < 6; i++) { float side = (float)(i % 3 - 1) * .8f, h = i < 3 ? .95f : 1.75f; if (solid_at(s, x + ax - az * side, y + h, z + az + ax * side) > 0) return 0; }
    return 1;
}

static void push_out(const State *s, float *x, float *z);
static int walled(const State *s, float x, float z) { for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; const float dx = x - b->x, dz = z - b->z; if (fabsf(dx * b->c + dz * b->s) < b->hw + .3f && fabsf(-dx * b->s + dz * b->c) < b->hd + .3f) return 1; } return 0; }
void player_place(State *s, float x, float z, float yaw, float pitch) {
    Player *p = &s->player; push_out(s, &x, &z);
    const float x0 = x, z0 = z; for (int i = 1; i < 600 && (walled(s, x, z) || (i > 1 && ground_at(s, x, z) < .4f)); i++) { const float r = .9f * sqrtf((float)i); x = x0 + cosf(i * 2.4f) * r; z = z0 + sinf(i * 2.4f) * r; } // out of one building into the next: look around for a free spot
    p->pos[0] = x; p->pos[2] = z; p->pos[1] = floor_at(s, x, z, fmaxf(ground_at(s, x, z), 0) + 100); // look down from above whatever is there, however high
    memcpy(p->prev, p->pos, sizeof p->pos);
    p->yaw = yaw; p->pitch = pitch; p->vy = p->vel[0] = p->vel[1] = 0; p->fly = p->sprint = 0;
    cam_ready(s); Cam *c = &s->world.cam; c->mode = CAM_FOOT; c->now.foot = c->prev.foot = 1;
}

// Rebuilds everything that isn't saved. What you dug, where you are and where you look stay put.
static void wake(State *s) {
    memset((char *)s + offsetof(State, version), 0, sizeof *s - offsetof(State, version)); s->version = STATE_VERSION; s->size = sizeof *s;
    if (s->world.kind >= LANDS) s->world.kind = 0;
    world_make(s); play_ready(s); abroad_wake(s); dig_wake(s); cam_ready(s); globe_ready(s); arms_ready(s);
}
void game_wake(State *s) { wake(s); s->remade = 1; }
static void start(State *s, uint32_t kind, uint32_t seed) {
    float known[KNOWS]; memcpy(known, s->ui.known, sizeof known); memset(s, 0, offsetof(State, version)); memcpy(s->ui.known, known, sizeof known); s->world.kind = kind % LANDS; s->world.seed = seed; s->world.food.village = 1; wake(s);
    const Site *t = &s->site; player_place(s, t->harbour[0] + t->inland[0] * 40, t->harbour[1] + t->inland[1] * 40, atan2f(t->inland[0], -t->inland[1]), -.05f); s->world.cam = (Cam){0}; cam_ready(s); // you start above
}
static int build(State *s, Mesh *m) {
    models_build(m); works_build(m, s); palette(s->world.kind, m->pal); m->half = m->used = m->ndug = m->fx_count = 0; memset(m->col, 0, sizeof m->col); return m->nv + 1 >= dyn_first(0) || m->nix + 1 >= ICAP;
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

static void walk(State *s, const Input *in, uint32_t hit) {
    Player *p = &s->player;
    const float dt = 1.0f / TICK_HZ;
    memcpy(p->prev, p->pos, sizeof p->pos);
    p->yaw = remainderf(p->yaw + in->yaw, 6.2831853f);
    p->pitch = fminf(fmaxf(p->pitch + in->pitch, -1.5f), 1.5f);
    uint32_t k = in->keys;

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
    float *know = s->ui.known; know[KNOW_WALK] += (len > 0) * dt; know[KNOW_LOOK] += (in->yaw != 0 || in->pitch != 0) * dt; know[KNOW_DIG] += !!(k & K_DIG) * dt;
    float x = p->pos[0], z = p->pos[2], y = p->pos[1];
    int sea = ground_at(s, x, z) < 0.3f, swim = !p->fly && sea && y < -0.75f; // a dry tunnel can go below sea level
    float v = p->fly ? (p->sprint ? FLY_FAST : FLY) : swim ? (p->sprint ? SWIM * 1.6f : SWIM) : (k & K_DOWN) ? SNEAK : p->sprint ? SPRINT : WALK;
    float grip = (p->fly ? 7 : p->grounded || swim ? 16 : 6) * dt; // quick on the ground, softer in the air
    p->vel[0] += (mx * v - p->vel[0]) * grip; p->vel[1] += (mz * v - p->vel[1]) * grip;
    if (len == 0 && hyp(p->vel[0], p->vel[1]) < 0.05f) p->vel[0] = p->vel[1] = 0;
    float dx = p->vel[0] * dt, dz = p->vel[1] * dt, step = hyp(dx, dz);

    const float bed = sea ? -0.8f : -1000; // -0.8: floating with your head out
    if (p->fly) {
        x += dx; z += dz;
        y += (!!(k & K_JUMP) - !!(k & K_DOWN)) * (p->sprint ? 45 : 22) * dt;
        float g = fmaxf(floor_at(s, x, z, y), bed); if (g > 999) g = ground_at(s, x, z);
        if (y <= g) { y = g; if (k & K_DOWN) { p->fly = 0; push_out(s, &x, &z); y = fmaxf(floor_at(s, x, z, y), bed); if (y > 999) y = ground_at(s, x, z); } } // touch down to land
        y = fminf(y, 700);
    } else {
        // Try the full step, then slide along one axis if the slope is too steep.
        float try[3][2] = {{dx, dz}, {dx, 0}, {0, dz}}; int moved = step == 0;
        for (int i = 0; i < 3 && !moved; i++) {
            float nx = x + try[i][0], nz = z + try[i][1], d = hyp(try[i][0], try[i][1]);
            float to = floor_at(s, nx, nz, y), up = to - fmaxf(y, bed);
            int dug = to < ground_at(s, nx, nz) - 0.05f || y < ground_at(s, x, z) - 0.05f; // rough floors: step up onto ledges
            if (d > 0 && up <= (dug && p->grounded ? 0.55f : d * 1.5f + 0.02f) && room(s, nx, fmaxf(y, to), nz, try[i][0], try[i][1])) { x = nx; z = nz; moved = 1; }
        }
        if (!moved) p->vel[0] = p->vel[1] = 0;
        push_out(s, &x, &z);
        float g = fmaxf(floor_at(s, x, z, y), bed); if (g > 999) { float up = ground_at(s, x, z); g = up - y < 2 ? up : y; } // pushed into a bank: climb out
        p->vy -= 22 * dt; float ny = y + p->vy * dt; if (p->vy > 0 && solid_at(s, x, ny + 1.8f, z) > 0) { p->vy = 0; ny = y; } // bumped your head
        y = ny;
        // Stay glued to the ground when moving downhill.
        int glue = p->grounded && p->vy <= 0 && y - g < step * 1.6f + 0.03f;
        p->grounded = 0;
        if (y <= g || glue) { y = g; p->vy = 0; p->grounded = 1; }
        if (p->grounded && (k & K_JUMP)) { p->vy = 7.4f; p->grounded = 0; }
    }
    float lim = land_size(s->world.kind) / 2 - 5;
    p->pos[0] = fminf(fmaxf(x, -lim), lim); p->pos[2] = fminf(fmaxf(z, -lim), lim); p->pos[1] = y;

    // Pickaxe: hold to keep swinging, the hit lands partway through.
    if (s->gunner.on) p->swing = 0, p->rest = 0; else if (p->swing || (k & K_DIG)) { p->swing++; p->rest = 3 * TICK_HZ; }
    if (p->rest) p->rest--;
    p->axe = clampf(p->axe + (p->rest ? 7 : -3) * dt, 0, 1);
    if (p->swing == SWING_HIT) {
        float cp = cosf(p->pitch), eye[3] = {p->pos[0], y + 1.68f, p->pos[2]}, dir[3] = {sinf(p->yaw) * cp, sinf(p->pitch), -cosf(p->yaw) * cp};
        dig_strike(s, eye, dir, p->admin ? 2.6f : 1.15f);
    }
    if (p->swing >= SWING_LEN) p->swing = 0;
}

static void tick(State *s, const Input *in) {
    Player *p = &s->player; const float dt = 1.0f / TICK_HZ;
    uint32_t hit = in->keys & ~p->held; p->held = in->keys; p->tick++;
    const Input still = {0}; const int away = globe_tick(s, in, hit); // out at the globe, nobody walks and the island's camera waits
    if (cam_tick(s, away ? &still : in, away ? 0 : hit)) walk(s, away ? &still : in, away ? 0 : hit); else memcpy(p->prev, p->pos, sizeof p->pos);
    if (in->order.what == DO_UNROAD) play_unroad(s, in->order.who); play_tick(s, &in->order); gunner_tick(s, away ? &still : in); abroad_tick(s, &in->order);
    for (int i = 0; i < 48; i++) { Chip *c = &s->chips[i]; if (!c->life) continue; c->life--; c->v[1] -= 14 * dt; for (int a = 0; a < 3; a++) c->p[a] += c->v[a] * dt; if (solid_at(s, c->p[0], c->p[1], c->p[2]) > 0) { c->v[0] *= .5f; c->v[2] *= .5f; c->v[1] = fabsf(c->v[1]) * .3f; } }
}

static void view(State *s, float a, float look_x, float look_y, View3 *v) { cam_view(s, a, look_x, look_y, v); globe_view(s, a, v); }
static int update(State *s, Mesh *m, int slot, float ahead) { // ahead: how far the picture is past the last step, in steps
    int changed = dig_update(s, m), rise = 0; live(s, m, slot, ahead); for (int i = 0; i < WORKS; i++) rise += s->world.play.works[i].on ? s->world.play.works[i].rise : 0; for (int i = 0; i < PLANTS; i++) rise += s->world.trade.power.plant[i].on ? s->world.trade.power.plant[i].rise : 0; for (int i = 0; i < WIRES; i++) rise += s->world.trade.power.wire[i].on ? s->world.trade.power.wire[i].rise : 0;
    for (int i = 0; i < s->town.nhome; i++) { const Home *h = &s->town.home[i]; rise += h->is && h->born && s->world.play.tick - h->born < RISES ? 61 : 0; }
    if (rise != s->rising && (!rise || rise < s->rising - 60 || rise > s->rising)) s->rising = rise, changed = 1; // what is being built throws a longer shadow twice a second
    Vtx *v = m->v + fx_first(slot); uint32_t n = 0;
    for (int i = 0; i < 48; i++) { const Chip *c = &s->chips[i]; if (!c->life) continue;
        float r = .05f * fminf(c->life / 25.f, 1) * (.7f + (i % 5) * .2f), a = c->life * .13f + i; const float T[4][3] = {{cosf(a), .3f, sinf(a)}, {-sinf(a), .4f, cosf(a)}, {-.6f * cosf(a), -.9f, -.5f}, {.2f, .9f, -cosf(a)}};
        static const uint8_t F[12] = {0, 1, 2, 0, 1, 3, 1, 2, 3, 0, 2, 3};
        for (int q = 0; q < 12; q++) { const float *t = T[F[q]]; v[n++] = (Vtx){{c->p[0] + t[0] * r, c->p[1] + t[1] * r, c->p[2] + t[2] * r}, {(int8_t)(t[0] * 70), 90, (int8_t)(t[2] * 70), MAT_SOLID}, {c->col >> 16 & 255, c->col >> 8 & 255, c->col & 255, 0}}; } }
    m->fx_count = n; return changed;
}

const GameApi *game_api(void) {
    static const GameApi api = { LAYOUT, start, wake, build, tick, update, player_place, view, scene_see, letters_make, ui_draw, pilot, globe_build, globe_see };
    return &api;
}

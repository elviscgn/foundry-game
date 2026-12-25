// The whole Earth as a toy planet: every country is a slab that can rise on its own. The map comes from assets/earth.bin (tools/earth.c).
#include "game.h"
#include "earth.h"
#include "countries.h"
#include "noise.h"
#include <string.h>
#ifndef EARTH_FILE
#define EARTH_FILE "assets/earth.bin"
#endif
__asm__(".section __TEXT,__const\n.globl _earth_map\n.p2align 4\n_earth_map:\n.incbin \"" EARTH_FILE "\"\n.text\n");
extern const Earth earth_map;
#define HOME_LON 42.3f // where our islands are drawn: five times their size, so a little out to sea
#define HOME_LAT -6.0f
#define NEAREST .16f   // how close the eye comes to the ground, in radii of the Earth
#define FARTHEST 3.1f
#define RAD .0174532925f

static float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(const float a[3], const float b[3], float o[3]) { const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0]; o[0] = x; o[1] = y; o[2] = z; }
static void unit3(float a[3]) { const float l = sqrtf(dot3(a, a)) + 1e-20f; a[0] /= l; a[1] /= l; a[2] /= l; }

// ---- the shape, made once ----
typedef struct { int next; uint8_t who; float v[3]; int n; } Side; // what a point knows about one country or province there: which way is inwards
static Side side_pool[4 * EARTH_POINTS]; static int side_head[2][EARTH_POINTS], sides;
static Side *side_of(int kind, int point, uint8_t who) {
    for (int i = side_head[kind][point]; i; i = side_pool[i].next) if (side_pool[i].who == who) return &side_pool[i];
    if (sides == 4 * EARTH_POINTS) sides--; Side *q = &side_pool[++sides]; *q = (Side){.next = side_head[kind][point], .who = who}; side_head[kind][point] = sides; return q;
}
static void dir_of(int point, float o[3]) { const int16_t *p = earth_map.point[point].p; for (int a = 0; a < 3; a++) o[a] = p[a]; unit3(o); }
static void inward(const EarthEdge *e, int side, float o[3]) { float a[3], b[3], along[3], up[3]; dir_of(e->a, a); dir_of(e->b, b); for (int k = 0; k < 3; k++) along[k] = b[k] - a[k], up[k] = a[k] + b[k]; cross3(up, along, o); unit3(o); if (side) for (int k = 0; k < 3; k++) o[k] = -o[k]; }
static void put3(int8_t o[3], const float v[3]) { for (int a = 0; a < 3; a++) o[a] = (int8_t)lrintf(clampf(v[a], -1, 1) * 127); }

static int left_out(const uint16_t *p, int n, int country) { // Antarctica, and what lies across the edge of the flat map
    float lo = 9, hi = -9; for (int k = 0; k < n; k++) { float d[3]; dir_of(p[k], d); const float l = remainderf(atan2f(d[0], d[2]) - MAP_LON, 6.2831853f); lo = fminf(lo, l); hi = fmaxf(hi, l); } return country == EARTH_ICE || hi - lo > 3; }
const Earth *globe_map(void) { return &earth_map; }
void globe_build(GlobeMesh *m, const Mesh *models) {
    const Earth *E = &earth_map; uint32_t nv = 0, ni = 0; memset(side_head, 0, sizeof side_head); sides = 0; GlobeVtx *v = m->v; uint32_t *ix = m->ix;
    // How the ground leans at every point.
    static float n[EARTH_POINTS][3]; memset(n, 0, sizeof n);
    for (uint32_t i = 0; i < E->faces; i++) { const EarthFace *f = &E->face[i]; float q[3][3], u[3], w[3], c[3]; for (int k = 0; k < 3; k++) { dir_of(f->p[k], q[k]); const float r = 1 + RELIEF * E->point[f->p[k]].high; for (int a = 0; a < 3; a++) q[k][a] *= r; } for (int a = 0; a < 3; a++) u[a] = q[1][a] - q[0][a], w[a] = q[2][a] - q[0][a]; cross3(u, w, c); const float s = dot3(c, q[0]) < 0 ? -1 : 1; for (int k = 0; k < 3; k++) for (int a = 0; a < 3; a++) n[f->p[k]][a] += c[a] * s; }
    // The tops: a point on a border is there once for each country, so each can rise alone.
    static struct { int next; uint8_t who; uint32_t at; } copy[3 * EARTH_POINTS]; static int head[EARTH_POINTS]; memset(head, 0, sizeof head); int copies = 0;
    for (int out = 0; out < 2; out++) { m->part[0][out].first = ni; for (uint32_t i = 0; i < E->faces; i++) { const EarthFace *f = &E->face[i]; if (left_out(f->p, 3, f->country) != out) continue; for (int k = 0; k < 3; k++) { const int p = f->p[k]; int c = head[p]; while (c && copy[c].who != f->country) c = copy[c].next;
        if (!c) { c = ++copies; copy[c].next = head[p]; copy[c].who = f->country; copy[c].at = nv; head[p] = c; const EarthPoint *q = &E->point[p]; unit3(n[p]); GlobeVtx *o = &v[nv++]; *o = (GlobeVtx){.p = {q->p[0], q->p[1], q->p[2]}, .high = q->high, .kind = G_TOP, .col = {q->col[0], q->col[1], q->col[2]}, .green = q->green, .country = f->country}; put3(o->n, n[p]); }
        ix[ni++] = copy[c].at; } } m->part[0][out].count = ni - m->part[0][out].first; }
    // Which way is inwards at every point of a border. Where two pieces of a line meet, half way between both, so that lines and walls have no gaps and no spikes.
    static uint32_t list[2][2][6 * 2 * EARTH_EDGES]; uint32_t nl[2][2] = {{0}}; // walls and lines, kept and left out
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < E->edges; i++) { const EarthEdge *e = &E->edge[i]; const int outer = e->left != e->right; for (int s = 0; s < 2; s++) { const uint8_t c = s ? e->right : e->left; if (c == 255) continue; const uint8_t who = outer ? c : e->province[s]; float in[3]; inward(e, s, in);
        if (!pass) { for (int k = 0; k < 2; k++) { Side *q = side_of(!outer, k ? e->b : e->a, who); q->n++; for (int a = 0; a < 3; a++) q->v[a] += in[a]; } continue; }
        const int kind = !outer ? G_PROVINCE : (s ? e->left : e->right) == 255 ? G_COAST : G_BORDER; uint32_t line[4], wall[4];
        for (int k = 0; k < 2; k++) { const int p = k ? e->b : e->a; const EarthPoint *q = &E->point[p]; float mid[3]; memcpy(mid, side_of(!outer, p, who)->v, sizeof mid); unit3(mid); float fit = dot3(mid, in); if (fit < .4f) { memcpy(mid, in, sizeof mid); fit = 1; }
            GlobeVtx o = {.p = {q->p[0], q->p[1], q->p[2]}, .high = q->high, .green = (uint8_t)kind, .col = {q->col[0], q->col[1], q->col[2]}, .country = c, .miter = (uint8_t)lrintf(64 / fit)}; put3(o.n, mid);
            for (int d = 0; d < 2; d++) { o.kind = d ? G_IN : G_OUT; line[k * 2 + d] = nv; v[nv++] = o; }
            if (outer) for (int d = 0; d < 2; d++) { o.kind = d ? G_FOOT : G_WALL; wall[k * 2 + d] = nv; v[nv++] = o; } }
        const uint32_t *F[2] = {wall, line}; const uint16_t ends[2] = {e->a, e->b}; const int out = left_out(ends, 2, c);
        for (int d = !outer; d < 2; d++) { const uint32_t *q = F[d], t[6] = {q[0], q[1], q[2], q[2], q[1], q[3]}; memcpy(list[d][out] + nl[d][out], t, sizeof t); nl[d][out] += 6; }
    } }
    for (int d = 0; d < 2; d++) for (int o = 0; o < 2; o++) { m->part[d + 1][o] = (Span){ni, nl[d][o]}; memcpy(ix + ni, list[d][o], nl[d][o] * sizeof *ix); ni += nl[d][o]; } m->nv = nv; m->nix = ni; m->shore = E->shore[0][0]; globe_plant(models);
}

// ---- which country is where ----
static uint32_t grid[720][1440]; static float inland[720][1440]; static int gridded; // inland: how far the sea is, in 4 km
static void nearer(int y, int x, int dy, int dx, float up, float side) { const int b = y + dy; if (b < 0 || b > 719) return; const float d = inland[b][(x + dx + 1440) % 1440] + (dy ? dx ? hyp(up, side) : up : side); if (d < inland[y][x]) inland[y][x] = d; }
static void where(void) { // a quarter of a degree is plenty for a finger
    if (gridded) return; gridded = 1; memset(grid, 0, sizeof grid); const Earth *E = &earth_map;
    for (uint32_t i = 0; i < E->faces; i++) { const EarthFace *f = &E->face[i]; float q[3][3], lon[3], lat0 = 90, lat1 = -90, lon0, lon1; for (int k = 0; k < 3; k++) { dir_of(f->p[k], q[k]); const float la = asinf(q[k][1]) / RAD; lon[k] = atan2f(q[k][0], q[k][2]) / RAD; if (k) lon[k] = lon[0] + remainderf(lon[k] - lon[0], 360); lat0 = fminf(lat0, la); lat1 = fmaxf(lat1, la); }
        lon0 = fminf(lon[0], fminf(lon[1], lon[2])); lon1 = fmaxf(lon[0], fmaxf(lon[1], lon[2])); if (lat0 < -86 || lat1 > 86) { lon0 = -180; lon1 = 180; lat0 = lat0 < -86 ? -90 : lat0; } float e[3][3]; for (int k = 0; k < 3; k++) cross3(q[k], q[(k + 1) % 3], e[k]); const float s = dot3(e[0], q[2]) < 0 ? -1 : 1;
        for (int y = (int)fmaxf(floorf((lat0 + 90) * 4), 0); y <= (int)fminf((lat1 + 90) * 4, 719); y++) for (int x = (int)floorf((lon0 + 180) * 4); x <= (int)((lon1 + 180) * 4); x++) { float p[3]; earth_dir((x + .5f) / 4 - 180, (y + .5f) / 4 - 90, p); int in = 1; for (int k = 0; k < 3; k++) in &= dot3(e[k], p) * s >= -1e-6f; if (in) grid[y][((x % 1440) + 1440) % 1440] = i + 1; } }
    for (int y = 0; y < 720; y++) for (int x = 0; x < 1440; x++) inland[y][x] = grid[y][x] ? 1e4f : 0;
    for (int twice = 0; twice < 2; twice++) for (int back = 0; back < 2; back++) for (int j = 0; j < 720; j++) { const int y = back ? 719 - j : j, o = back ? 1 : -1; const float up = 6.95f, side = up * cosf(((y + .5f) / 4 - 90) * RAD); for (int i = 0; i < 1440; i++) { const int x = back ? 1439 - i : i; if (!grid[y][x]) continue; nearer(y, x, 0, o, up, side); for (int a = -1; a < 2; a++) nearer(y, x, o, a, up, side); } }
}
int globe_ground(const float p[3], Ground *g) { // what lies there. 0: the sea
    where(); const Earth *E = &earth_map; const float lat = asinf(clampf(p[1], -1, 1)) / RAD + 90, lon = atan2f(p[0], p[2]) / RAD + 180; const uint32_t f = grid[(int)clampf(lat * 4, 0, 719)][(int)clampf(lon * 4, 0, 1439)]; *g = (Ground){.country = 255}; if (!f) return 0;
    const EarthFace *t = &E->face[f - 1]; float q[3][3], e[3], w[3], sum = 0; for (int k = 0; k < 3; k++) dir_of(t->p[k], q[k]); for (int k = 0; k < 3; k++) { cross3(q[(k + 1) % 3], q[(k + 2) % 3], e); w[k] = dot3(e, p); sum += w[k]; } for (int k = 0; k < 3; k++) { const EarthPoint *o = &E->point[t->p[k]]; const float a = clampf(w[k] / (sum + (sum < 0 ? -1e-12f : 1e-12f)), 0, 1); g->high += a * o->high; for (int c = 0; c < 3; c++) g->col[c] += a * o->col[c]; }
    g->country = t->country; g->shore = inland[(int)clampf(lat * 4, 0, 719)][(int)clampf(lon * 4, 0, 1439)]; return 1;
}
static int country_at(const float p[3]) { where(); const int y = (int)clampf((asinf(clampf(p[1], -1, 1)) / RAD + 90) * 4, 0, 719), x = (int)clampf((atan2f(p[0], p[2]) / RAD + 180) * 4, 0, 1439); return grid[y][x] ? earth_map.face[grid[y][x] - 1].country : 255; }

// ---- looking at it ----
static GlobePose home_pose(float dist) { return (GlobePose){.lon = HOME_LON * RAD, .lat = HOME_LAT * RAD, .dist = dist}; }
// The same unrolling as in globe.metal: where a place is, with east, north and up there.
static float width_at(float lat, float b) { const float q = lat * lat * .4052847f; return mixf(.90f * (1 - .10f * q - .42f * q * q), 1, b); }
static void turned(float x, float y, float z, float o[3]) { const float c = cosf(MAP_LON), s = sinf(MAP_LON); o[0] = x * c + z * s; o[1] = y; o[2] = z * c - x * s; }
void globe_bent(float lon, float lat, float b, float p[3], float e[3], float n[3], float u[3]) {
    const float a = remainderf(lon - MAP_LON, 6.2831853f) * b * width_at(lat, b), f = lat * b, sa = sinf(a), ca = cosf(a), sf = sinf(f), cf = cosf(f), ha = sinf(a / 2), hf = sinf(f / 2);
    turned(sa * cf / b, sf / b, 1 - (2 * ca * hf * hf + 2 * ha * ha) / b, p); turned(ca, 0, -sa, e); turned(-sa * sf, cf, -ca * sf, n); turned(sa * cf, sf, ca * cf, u);
}
static void look(const GlobePose *g, float bend, View3 *v) { // the eye, and right, up and forwards
    const float t = clampf(g->tilt + .80f * (1 - ramp(.25f, 1.7f, g->dist)), 0, 1.25f), ct = cosf(g->turn), st = sinf(g->turn); float p[3], n[3], north[3], east[3]; globe_bent(g->lon, g->lat, bend, p, east, north, n); v->bend = bend;
    for (int a = 0; a < 3; a++) { const float f = north[a] * ct + east[a] * st, r = east[a] * ct - north[a] * st; v->right[a] = r; v->fwd[a] = f * sinf(t) - n[a] * cosf(t); v->up[a] = f * cosf(t) + n[a] * sinf(t); v->eye[a] = GLOBE_R * (p[a] - v->fwd[a] * g->dist); v->at[a] = GLOBE_R * p[a]; }
    v->fov = CAM_FOV; v->dist = g->dist; v->foot = 0; v->globe = 1;
    for (int a = 0; a < 3; a++) v->sun[a] = n[a] * .80f - v->right[a] * .55f + v->up[a] * .45f; unit3(v->sun); // over your left shoulder, so it is always day where you look
}
static int hit(const View3 *v, float cx, float cy, float o[3]) { // the place under the pointer
    const float t = tanf(v->fov / 2), b = v->bend; float d[3], q[3], Z[3], X[3]; turned(0, 0, 1, Z); turned(1, 0, 0, X); for (int a = 0; a < 3; a++) d[a] = v->fwd[a] + (v->right[a] * cx + v->up[a] * cy) * t, q[a] = v->eye[a] / GLOBE_R - Z[a]; unit3(d);
    const float B = b * dot3(q, d) + dot3(d, Z), C = b * dot3(q, q) + 2 * dot3(q, Z), D = B * B - b * C; if (D < 0 || B >= 0) return 0; const float s = C / (-B + sqrtf(D)); float u[3]; for (int a = 0; a < 3; a++) u[a] = b * (q[a] + d[a] * s) + Z[a]; unit3(u);
    const float lat = asinf(clampf(u[1], -1, 1)) / b, lon = atan2f(dot3(u, X), dot3(u, Z)) / (b * width_at(lat, b)); if (fabsf(lat) > 1.571f || fabsf(lon) > 3.1416f) return 0; o[0] = cosf(lat) * sinf(lon + MAP_LON); o[1] = sinf(lat); o[2] = cosf(lat) * cosf(lon + MAP_LON); return 1;
}
int globe_point(const View3 *v, const float p[3], float at[2]) { // where a place (its direction, as long as it is high) appears, in the units of cam_point. 0: behind the ball
    const float r = sqrtf(dot3(p, p)), t = tanf(v->fov / 2); float q[3], e[3], n[3], u[3], d[3]; globe_bent(atan2f(p[0], p[2]), asinf(clampf(p[1] / r, -1, 1)), v->bend, q, e, n, u); for (int a = 0; a < 3; a++) d[a] = (q[a] + u[a] * (r - 1)) * GLOBE_R - v->eye[a];
    const float f = dot3(d, v->fwd); if (f < .5f) return 0; at[0] = dot3(d, v->right) / (f * t); at[1] = dot3(d, v->up) / (f * t); return dot3(d, u) < -.02f * GLOBE_R * fminf(v->dist, 1);
}
static float bend_of(float opened) { return fmaxf(1 - ramp(0, 1, opened), .002f); }
void globe_show(State *s, int view) { // another way to look at it: spreads from the middle of the picture
    Globe *g = &s->globe; if ((int)g->view == view) return; g->view = (uint32_t)view; g->u.was = g->u.wave > 1.2f ? g->u.look : g->u.was; g->u.look = (float)view; g->u.wave = 0; const float cl = cosf(g->now.lat); g->u.at[0] = cl * sinf(g->now.lon); g->u.at[1] = sinf(g->now.lat); g->u.at[2] = cl * cosf(g->now.lon);
}
void globe_flat(State *s, int flat) { // unroll it, or close it again
    Globe *g = &s->globe; if (g->flat == (uint32_t)flat) return; g->flat = (uint32_t)flat; g->trip = 0; g->spin[0] = g->spin[1] = 0; if (g->now.dist < 1.2f) return; // close by you keep looking at the same place
    g->from = g->now; g->goal = flat ? (GlobePose){.lon = MAP_LON, .lat = .20f, .dist = 4.35f} : (GlobePose){.lon = g->now.lon, .lat = g->now.lat, .dist = 2.2f}; g->trip = 1e-4f; g->takes = 1.3f;
}
static void wealth(State *s, float part) { // the richer a country, the higher it stands
    Globe *g = &s->globe; for (int i = 0; i < COUNTRIES; i++) { const float x = s->world.play.made ? world_gdp(s, i) : 850, to = .003f + .019f * clampf(logf(fmaxf(x, 300) / 300) / logf(100), 0, 1.4f); g->u.lift[i] += (to - g->u.lift[i]) * part; } g->u.lift[EARTH_ICE] = .004f;
}
static void colours(State *s) { // no two neighbours alike. Red is ours alone
    static const uint32_t TINT[9] = {0x2a9d8f, 0xe98a55, 0x5b7fc7, 0xb3c15a, 0xcf7a96, 0x56a5c9, 0x8d78bd, 0xe8d3a2, 0x5fa86a}; Globe *g = &s->globe; static uint8_t near[49][49]; memset(near, 0, sizeof near); const Earth *E = &earth_map;
    for (uint32_t i = 0; i < E->edges; i++) { const EarthEdge *e = &E->edge[i]; if (e->left != 255 && e->right != 255 && e->left != e->right) near[e->left][e->right] = near[e->right][e->left] = 1; }
    int col[49]; memset(col, -1, sizeof col); for (int i = 1; i < COUNTRIES; i++) { float best = -1e9f; int pick = 0; for (int c = 0; c < 9; c++) { float good = 0; for (int j = 1; j < i; j++) if (col[j] == c) { const float d = hyp(remainderf(COUNTRY[i].lon - COUNTRY[j].lon, 360), COUNTRY[i].lat - COUNTRY[j].lat); good -= near[i][j] ? 1000 : 60 / (d + 5); } if (good > best) best = good, pick = c; } col[i] = pick; g->u.tint[i] = TINT[pick]; }
    g->u.tint[0] = 0xf0563a; g->u.tint[EARTH_ICE] = 0xf4fbff;
}
void globe_ready(State *s) { Globe *g = &s->globe; if (!g->now.dist) g->now = g->prev = g->goal = home_pose(2.2f), g->u.wave = 4; wealth(s, 1); colours(s); }

int globe_tick(State *s, const Input *in, uint32_t pressed) { // 1 while the island's camera should stand still
    Globe *g = &s->globe; const float dt = 1.0f / TICK_HZ; Cam *c = &s->world.cam; if (!g->now.dist) globe_ready(s);
    if (s->world.kind != LAND_ZANZIBAR) { g->on = 0; g->mix = g->mix_prev = g->pull = 0; return 0; } // only your own country is on the Earth
    // The way out: the key, or simply zooming out further and further.
    if (pressed & K_GLOBE) g->on ^= 1, g->pull = 0;
    for (int i = 0; i < VIEWS && g->on; i++) if (pressed & K_SHOW << i) globe_show(s, i);
    if (g->on && pressed & K_SHOW << VIEWS) globe_flat(s, !g->flat);
    if (g->on && pressed & K_NORTH) g->goal.turn = roundf(g->goal.turn / 6.2831853f) * 6.2831853f, g->goal.tilt = 0;
    if (!g->on && g->mix <= 0) { const int edge = c->mode == CAM_ABOVE && in->zoom < 0 && c->goal.dist >= cam_farthest(s) * .999f; g->pull = edge ? g->pull - in->zoom : fmaxf(g->pull - .3f * dt, 0); if (g->pull > .45f) g->on = 1, g->pull = 0; }
    g->mix_prev = g->mix; const float to = g->mix + (g->on ? dt : -dt) / GLOBE_TIME; if (g->mix < .5f && to >= .5f) { g->now = g->prev = home_pose(.22f); g->goal = home_pose(2.2f); g->trip = 0; } g->mix = clampf(to, 0, 1);
    wealth(s, .01f); g->u.wave = fminf(g->u.wave + dt * (.6f + 2.6f * g->u.wave), 4); g->opened_prev = g->opened; g->opened = clampf(g->opened + (g->flat ? dt : -dt) / 1.4f, 0, 1); if (!g->on && g->flat) globe_flat(s, 0);
    if (!g->on && g->mix >= .5f) g->goal = home_pose(.2f); g->prev = g->now; if (g->mix < .5f) return g->on || g->mix > 0;
    GlobePose *q = &g->goal, *n = &g->now; const uint32_t k = in->keys; const float bend = bend_of(g->opened); View3 v; look(n, bend, &v);
    if (g->on && g->mix > .8f) {
        const float slow = fminf(n->dist, 1.2f), f = !!(k & K_FWD) - !!(k & K_BACK), r = !!(k & K_RIGHT) - !!(k & K_LEFT), l = hyp(f, r); const int slid = in->slide[0] != 0 || in->slide[1] != 0; if (g->trip > 0 && (l > 0 || slid || in->zoom != 0 || (k & K_GRAB))) { g->trip = 0; *q = *n; }
        q->turn += in->yaw * 1.4f + (!!(k & K_TURNL) - !!(k & K_TURNR)) * 1.3f * dt; q->tilt = clampf(q->tilt + in->pitch * 1.2f, -.8f, .6f);
        if (l > 0) { const float w = slow * ((k & (K_RUN | K_DOWN)) ? 1.6f : .8f) * dt / l, a = cosf(n->turn), b = sinf(n->turn); q->lat += (f * a - r * b) * w; q->lon += (r * a + f * b) * w / fmaxf(cosf(q->lat), .2f); }
        if (slid) { const float w = n->dist * tanf(v.fov / 2), a = cosf(n->turn), b = sinf(n->turn), R = -in->slide[0] * w, F = -in->slide[1] * w, y = F * a - R * b, x = (R * a + F * b) / fmaxf(cosf(n->lat), .3f); q->lat += y; q->lon += x; n->lat += y; n->lon += x; g->spin[0] = g->spin[1] = 0; }
        if (in->zoom != 0) { const float d = clampf(q->dist * expf(-in->zoom), NEAREST, g->flat ? 4.4f : FARTHEST), part = 1 - d / q->dist; float at[3]; q->dist = d;
            if (hit(&v, in->cx, in->cy, at)) { const float lon = atan2f(at[0], at[2]), lat = asinf(at[1]), w = part > 0 ? part * fminf(1, 2.2f * n->dist) : 0; q->lon += remainderf(lon - q->lon, 6.2831853f) * w; q->lat += (lat - q->lat) * w; }
            const float off = hyp(remainderf(q->lon - HOME_LON * RAD, 6.2831853f), q->lat - HOME_LAT * RAD); g->pull = in->zoom > 0 && q->dist <= NEAREST * 1.001f && off < .16f ? g->pull + in->zoom : 0; if (g->pull > .35f) g->on = 0, g->pull = 0; } // all the way in on home: land there
        if (in->go[2] > 0) { g->from = *n; g->goal = (GlobePose){.lon = n->lon + remainderf(in->go[0] * RAD - n->lon, 6.2831853f), .lat = in->go[1] * RAD, .dist = in->go[2], .turn = n->turn - remainderf(n->turn, 6.2831853f)}; g->trip = 1e-4f; g->takes = .7f + .9f * hyp(q->lon - n->lon, q->lat - n->lat) * .7f; }
        if (k & K_GRAB) { float at[3]; const int on = hit(&v, in->cx, in->cy, at); if (!g->grab) { g->grab = on ? 1 : 2; g->held[0] = atan2f(at[0], at[2]); g->held[1] = asinf(clampf(at[1], -1, 1)); g->held[2] = 0; }
            if (g->grab == 1 && on) { const float x = remainderf(g->held[0] - atan2f(at[0], at[2]), 6.2831853f), y = g->held[1] - asinf(at[1]), most = 5 * slow * dt, m = hyp(x, y), w = m > most ? most / m : 1; n->lon += x * w; n->lat += y * w; g->spin[0] = mixf(g->spin[0], x * w / dt, .15f); g->spin[1] = mixf(g->spin[1], y * w / dt, .15f); q->lon = n->lon; q->lat = n->lat; } }
        else { g->grab = 0; q->lon += g->spin[0] * dt; q->lat += g->spin[1] * dt; g->spin[0] *= 1 - 3.2f * dt; g->spin[1] *= 1 - 3.2f * dt; } // it keeps turning a little when you let go
    }
    q->lat = clampf(q->lat, -1.35f, 1.35f); const float e = 1 - expf(-(g->on ? 7.f : 5.f) * dt);
    if (g->trip > 0) { g->trip = fminf(g->trip + dt / g->takes, 1); const float f = ramp(0, 1, g->trip), far = hyp(q->lon - g->from.lon, q->lat - g->from.lat); n->lon = mixf(g->from.lon, q->lon, f); n->lat = mixf(g->from.lat, q->lat, f); n->dist = g->from.dist * powf(q->dist / g->from.dist, f) + sinf(f * 3.14159f) * far * .45f; n->turn = mixf(g->from.turn, q->turn, f); n->tilt = mixf(g->from.tilt, q->tilt, f); if (g->trip >= 1) g->trip = 0; }
    else { n->lon += remainderf(q->lon - n->lon, 6.2831853f) * e; n->lat += (q->lat - n->lat) * e; n->dist *= powf(q->dist / n->dist, e); n->turn += (q->turn - n->turn) * e; n->tilt += (q->tilt - n->tilt) * e; }
    q->lat = clampf(q->lat, -1.35f, 1.35f); n->lat = clampf(n->lat, -1.35f, 1.35f); if (n->lon > 3.1415927f || n->lon < -3.1415927f) { const float w = n->lon > 0 ? -6.2831853f : 6.2831853f; n->lon += w; g->prev.lon += w; q->lon += w; g->from.lon += w; }
    if (g->flat) { q->lon = MAP_LON + clampf(remainderf(q->lon - MAP_LON, 6.2831853f), -2.9f, 2.9f); q->lat = clampf(q->lat, MAP_SOUTH + .1f, MAP_NORTH - .1f); } // the edge of the sheet
    float at[3]; g->hover = g->on && !(k & K_GRAB) && hit(&v, in->cx, in->cy, at) ? country_at(at) : 255; if (g->hover == EARTH_ICE) g->hover = 255;
    return 1;
}
void globe_view(State *s, float a, View3 *v) { // comes after the island's view, and takes over half way
    Globe *g = &s->globe; const float m = mixf(g->mix_prev, g->mix, a); v->globe = 0; v->away = ramp(0, .3f, m); v->cloud = m <= 0 || m >= 1 ? 0 : 1 - ramp(.08f, .46f, fabsf(m - .5f)); if (m <= 0) return;
    if (m < .5f) { const float t = m * 2; v->eye[1] += 2600 * t * t; v->pitch = mixf(v->pitch, -1.45f, t); return; }
    GlobePose q; const float *A = (const float *)&g->prev, *B = (const float *)&g->now; for (unsigned i = 0; i < sizeof q / sizeof(float); i++) ((float *)&q)[i] = mixf(A[i], B[i], a); look(&q, bend_of(mixf(g->opened_prev, g->opened, a)), v);
}

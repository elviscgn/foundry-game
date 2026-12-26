// What you put on the land: fish factories, and the roads that link them. Finds out where they can go, levels the ground, and works out the way the lorries take.
#include "game.h"
#include "models.h"
#include "noise.h"
#include <stdlib.h>
#include <string.h>

#define HW 3.4f          // half the width of your roads
#define YARD_X 23.0f     // half the size of a fish factory's yard
#define YARD_Z 18.0f
static float high(const State *s, float x, float z) { float u, v; const int i = cell_at(x, &u), j = cell_at(z, &v); const float *f = &s->h[j][i]; return mixf(mixf(f[0], f[1], u), mixf(f[GRID], f[GRID + 1], u), v); }
void quay_at(const State *s, float along, float back, float *x, float *z) { const Yard *y = &s->town.port; *x = y->x + y->ax * along - y->ox * back; *z = y->z + y->az * along - y->oz * back; }
static float quay_out(const State *s, float x, float z) { const Yard *y = &s->town.port; const float dx = x - y->x, dz = z - y->z, a = fabsf(dx * y->ax + dz * y->az) - y->half, o = -(dx * y->ox + dz * y->oz), b = fmaxf(-o, o - y->deep); return fmaxf(a, b) < 0 ? fmaxf(a, b) : hyp(fmaxf(a, 0), fmaxf(b, 0)); }
static float to_piece(const float *x, const float *z, int i, float px, float pz, float *t) { const float dx = x[i + 1] - x[i], dz = z[i + 1] - z[i], l = dx * dx + dz * dz + 1e-6f; *t = clampf(((px - x[i]) * dx + (pz - z[i]) * dz) / l, 0, 1); return hyp(px - x[i] - dx * *t, pz - z[i] - dz * *t); }
typedef struct { float d, x, z, y, dx, dz; int way; } Near; // the nearest road: metres from its edge, and the spot on its middle line
static Near near_road(const State *s, float x, float z, float within) {
    Near o = {within, 0, 0, 0, 0, 0, -1}; const Town *t = &s->town;
    for (int k = 0; k < t->nway; k++) { const Way *a = &t->way[k]; for (int e = 0; e < a->n - 1; e++) { if (fabsf(a->x[e] - x) > within + 24 || fabsf(a->z[e] - z) > within + 24 || a->air[e]) continue; float f, d = to_piece(a->x, a->z, e, x, z, &f) - a->hw; if (d < o.d) { const float dx = a->x[e + 1] - a->x[e], dz = a->z[e + 1] - a->z[e], l = hyp(dx, dz) + 1e-6f; o = (Near){d, a->x[e] + dx * f, a->z[e] + dz * f, mixf(a->y[e], a->y[e + 1], f), dx / l, dz / l, k}; } } }
    return o;
}
int lay_clear(const State *s, float x, float z, float within) {
    if (near_road(s, x, z, within).way >= 0) return 0; const float r = (within + 2) * (within + 2);
    for (uint32_t k = 0; k < s->world.railway.count; k++) { const Road *q = &s->world.railway.line[k]; for (int i = 0; i < q->n; i++) if ((q->x[i] - x) * (q->x[i] - x) + (q->z[i] - z) * (q->z[i] - z) < r) return 0; }
    for (int i = 0; i < s->track.n; i++) if ((s->track.x[i] - x) * (s->track.x[i] - x) + (s->track.z[i] - z) * (s->track.z[i] - z) < r) return 0;
    return 1;
}
static int within(const Block *b, float x, float z, float more) { const float dx = x - b->x, dz = z - b->z; return fabsf(dx * b->c + dz * b->s) < b->hw + more && fabsf(-dx * b->s + dz * b->c) < b->hd + more; }
static void local(float turn, float x, float z, float lx, float lz, float *px, float *pz) { const float c = cosf(turn), s = sinf(turn); *px = x + lx * c - lz * s; *pz = z + lx * s + lz * c; }

typedef struct { float x, z, turn, y, hx, hz; } Lot; // the level ground of one building
static Lot works_lot(const Works *w) { return (Lot){w->x, w->z, w->turn, w->y, YARD_X, YARD_Z}; }
static Lot plant_lot(const Plant *);
static Block lot_block(const Lot *l, float more) { return (Block){l->x, l->z, l->hx + more, l->hz + more, cosf(l->turn), sinf(l->turn), 0}; }
// What a press on the picture touches: the whole yard of a building with everything on it, not a spot in its middle. 1 on: buildings, then power plants, then the port. 0: none
static float pierces(const float eye[3], const float dir[3], float x, float y, float z, float c, float s, float hx, float hz, float tall) { // how far along the ray a turned box is, or -1
    const float dx = eye[0] - x, dz = eye[2] - z, o[3] = {dx * c + dz * s, eye[1] - y, -dx * s + dz * c}, d[3] = {dir[0] * c + dir[2] * s, dir[1], -dir[0] * s + dir[2] * c}, lo[3] = {-hx, -1, -hz}, hi[3] = {hx, tall, hz}; float in = 0, out = 1e9f;
    for (int a = 0; a < 3; a++) { if (fabsf(d[a]) < 1e-6f) { if (o[a] < lo[a] || o[a] > hi[a]) return -1; continue; } const float p = (lo[a] - o[a]) / d[a], q = (hi[a] - o[a]) / d[a]; in = fmaxf(in, fminf(p, q)); out = fminf(out, fmaxf(p, q)); } return in <= out ? in : -1;
}
int lay_touch(const State *s, const float eye[3], const float dir[3]) {
    const Play *p = &s->world.play; int hit = 0; float near = 1e9f;
    for (int i = 0; i < WORKS + PLANTS; i++) { if (i < WORKS ? !p->works[i].on : !s->world.trade.power.plant[i - WORKS].on) continue; const Lot l = i < WORKS ? works_lot(&p->works[i]) : plant_lot(&s->world.trade.power.plant[i - WORKS]); const float t = pierces(eye, dir, l.x, l.y, l.z, cosf(l.turn), sinf(l.turn), l.hx + 2, l.hz + 2, i < WORKS ? 13 : 7); if (t >= 0 && t < near) near = t, hit = i + 1; }
    const Yard *y = &s->town.port; const float t = pierces(eye, dir, y->x - y->ox * y->deep / 2, y->y, y->z - y->oz * y->deep / 2, y->ax, y->az, y->half, y->deep / 2, 9); if (t >= 0 && t < near) hit = WORKS + PLANTS + 1; return hit;
}
static int meets(const Block *a, const Block *b) { // two rectangles that lie on each other
    const float dx = b->x - a->x, dz = b->z - a->z, c = fabsf(a->c * b->c + a->s * b->s), n = fabsf(a->c * b->s - a->s * b->c);
    return fabsf(dx * a->c + dz * a->s) < a->hw + b->hw * c + b->hd * n && fabsf(-dx * a->s + dz * a->c) < a->hd + b->hw * n + b->hd * c && fabsf(dx * b->c + dz * b->s) < b->hw + a->hw * c + a->hd * n && fabsf(-dx * b->s + dz * b->c) < b->hd + a->hw * n + a->hd * c;
}

// ---- industrial zones: a street with level plots on both sides ----
#define PITCH (2 * YARD_X + 4)            // from one plot to the next along the street
#define PLOT_OUT (HW + 1.2f + YARD_Z)     // from the middle of the street to the middle of a plot
int zone_plot(const Zone *z, int i, float *x, float *y, float *turn) { // the middle of plot i, and which way its gate looks. 0: there is none
    if (!z->on || i >= 2 * z->rows || !(z->plots >> i & 1)) return 0; const float along = 7 + YARD_X + (float)(i / 2) * PITCH, side = i & 1 ? -PLOT_OUT : PLOT_OUT; *x = z->x + z->dx * along - z->dz * side; *y = z->z + z->dz * along + z->dx * side; const float g = i & 1 ? -1 : 1; *turn = atan2f(-z->dz * g, -z->dx * g); return 1;
}
int zone_taken(const Play *p, float x, float z) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && hyp(p->works[k].x - x, p->works[k].z - z) < 6) return k + 1; return 0; }
int zone_at(const Play *p, float x, float z, int *plot) { // the zone whose plot this is in, from 1
    for (int k = 0; k < ZONES; k++) for (int i = 0; i < 2 * p->zone[k].rows; i++) { float px, pz, turn; if (!zone_plot(&p->zone[k], i, &px, &pz, &turn)) continue; const float dx = x - px, dz = z - pz, c = cosf(turn), s = sinf(turn); if (fabsf(dx * c + dz * s) < YARD_X + 2 && fabsf(-dx * s + dz * c) < YARD_Z + 2) { if (plot) *plot = i; return k + 1; } } return 0;
}
int zone_free(const Play *p, int k, int *first) { int n = 0; float x, z, t; for (int i = 2 * p->zone[k].rows - 1; i >= 0; i--) if (zone_plot(&p->zone[k], i, &x, &z, &t) && !zone_taken(p, x, z)) { n++; if (first) *first = i; } return n; } // plots with nothing on them yet
#define FREE_PLOTS(P) for (int zk = 0; zk < ZONES; zk++) for (int zi = 0; zi < 2 * (P)->zone[zk].rows; zi++) for (float zx, zz, zt, zo = zone_plot(&(P)->zone[zk], zi, &zx, &zz, &zt) && !zone_taken(P, zx, zz); zo; zo = 0)

static Lot rail_lot(const Rail *r) { return (Lot){r->x, r->z, r->turn, r->y, STATION_X, STATION_Z}; }
static float off_track(const State *s, float x, float z, float *y) { // metres to the middle of the railway track, and how high it lies there
    const Track *t = &s->track; float best = 1e9f, f; for (int i = 0; i + 1 < t->n; i += 2) { const int k = i + 2 < t->n ? i + 2 : i + 1; if (fabsf(t->x[i] - x) > best + 5 || fabsf(t->z[i] - z) > best + 5) continue; const float px[2] = {t->x[i], t->x[k]}, pz[2] = {t->z[i], t->z[k]}, d = to_piece(px, pz, 0, x, z, &f); if (d < best) { best = d; if (y) *y = mixf(t->y[i], t->y[k], f); } } return best;
}
static float off_built(const State *s, float x, float z), off_lot(const void *me, float x, float z);
// ---- where a building can stand ----
static int fits(const State *s, float x, float z, float turn, float hx, float hz) { // a whole yard, on this spot
    float lo = 1e9f, hi = -1e9f; int why = SITE_OK;
    for (int j = -3; j <= 3; j++) for (int i = -4; i <= 4; i++) { float px, pz; local(turn, x, z, i / 4.f * (hx + 2), j / 3.f * (hz + 2), &px, &pz); const float h = high(s, px, pz); lo = fminf(lo, h); hi = fmaxf(hi, h); if (h < 1.1f) why = SITE_WET; if (why) continue; if (near_road(s, px, pz, 12).d < 2 || quay_out(s, px, pz) < 1) why = SITE_ROAD; }
    const Town *t = &s->town; if (!why && t->nstreet) { const Way *a = &t->street[t->avenue].all; const Block yard = {x, z, hx, hz, cosf(turn), sinf(turn), 0}; for (int i = 0; i < a->n; i++) if (within(&yard, a->x[i], a->z[i], a->hw + 3)) return SITE_ROAD; } // the main street stays free to its far end: every other street hangs on it
    if (why) return why; if (hi - lo > 9 * hyp(hx, hz) / hyp(YARD_X, YARD_Z)) return SITE_STEEP;
    const Block me = {x, z, hx, hz, cosf(turn), sinf(turn), 0}; for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; if (hyp(b->x - x, b->z - z) > 32 + hyp(b->hw, b->hd)) continue; for (int e = 0; e < 9; e++) { float px, pz; local(atan2f(b->s, b->c), b->x, b->z, (float)(e % 3 - 1) * b->hw, (float)(e / 3 - 1) * b->hd, &px, &pz); if (within(&me, px, pz, 1)) return SITE_TAKEN; local(turn, x, z, (float)(e % 3 - 1) * hx, (float)(e / 3 - 1) * hz, &px, &pz); if (within(b, px, pz, 1)) return SITE_TAKEN; } }
    for (int k = 0; k < WORKS; k++) if (s->world.play.works[k].on) { const Lot l = works_lot(&s->world.play.works[k]); const Block b = lot_block(&l, 0); if (meets(&me, &b)) return SITE_TAKEN; }
    FREE_PLOTS(&s->world.play) { const Block b = {zx, zz, YARD_X, YARD_Z, cosf(zt), sinf(zt), 0}; if (meets(&me, &b)) return SITE_TAKEN; }
    for (uint32_t j = 0; j < s->world.railway.count; j++) {
        const Road *r = &s->world.railway.line[j];
        for (int i = 0; i < r->n; i++) if (within(&me, r->x[i], r->z[i], 2)) return SITE_TAKEN;
    }
    if (s->world.trade.rail.on) { const Lot l = rail_lot(&s->world.trade.rail); const Block b = lot_block(&l, 1); if (meets(&me, &b)) return SITE_TAKEN; for (int i = 0; i < s->track.n; i++) if (within(&me, s->track.x[i], s->track.z[i], 3)) return SITE_TAKEN; }
    for (int i = 0; i < s->nblocks; i++) if (hyp(s->blocks[i].x - x, s->blocks[i].z - z) < 14) return SITE_TAKEN;
    const int a = (int)((x + WORLD / 2) / (PATCH * CELL)), b = (int)((z + WORLD / 2) / (PATCH * CELL)); if (a < 1 || b < 1 || a >= NPATCH - 1 || b >= NPATCH - 1 || s->opened[b][a]) return SITE_TAKEN;
    return SITE_OK;
}
int lay_site(const State *s, float x, float z, float *turn) {
    int i; const Play *p = &s->world.play; const int in = zone_at(p, x, z, &i); if (in) { float px, pz; zone_plot(&p->zone[in - 1], i, &px, &pz, turn); return hyp(px - x, pz - z) > 1 || zone_taken(p, px, pz) ? SITE_TAKEN : SITE_OK; } // a plot is ready: level, and with its gate on the street
    const Near r = near_road(s, x, z, 400); if (r.way < 0) return SITE_FAR; // the gate looks at the nearest road, along or straight at it
    float fx = r.x - x, fz = r.z - z, l = hyp(fx, fz); if (l < 1) { fx = -r.dz; fz = r.dx; l = 1; } const float side = fx * -r.dz + fz * r.dx > 0 ? 1 : -1; if (l < 90) { fx = -r.dz * side; fz = r.dx * side; } else { fx /= l; fz /= l; }
    *turn = atan2f(-fx, fz); return fits(s, x, z, *turn, YARD_X, YARD_Z);
}
static Lot plant_lot(const Plant *p) { return (Lot){p->x, p->z, p->turn, p->y, p->kind == SOLAR ? SOLAR_X : ENGINE_X, p->kind == SOLAR ? SOLAR_Z : ENGINE_Z}; }
int lay_plot(const State *s, int kind, float x, float z, float *turn) { // for a power plant: it needs no road, only room. It stands the way its neighbours do, and never before a gate
    const Near r = near_road(s, x, z, 60); const Works *by = NULL; float best = 160; for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; if (w->on && hyp(w->x - x, w->z - z) < best) best = hyp(w->x - x, w->z - z), by = w; }
    *turn = by ? by->turn : r.way >= 0 ? atan2f(r.dz, r.dx) : 0; const Plant me = {.kind = (uint8_t)kind, .x = x, .z = z, .turn = *turn}; const Lot l = plant_lot(&me); const Block a = lot_block(&l, 0);
    for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; if (!w->on) continue; Block gate = {0, 0, 9, 16, cosf(w->turn), sinf(w->turn), 0}; local(w->turn, w->x, w->z, 0, YARD_Z + 16, &gate.x, &gate.z); if (meets(&a, &gate)) return SITE_ROAD; }
    return fits(s, x, z, *turn, l.hx, l.hz);
}

// ---- the way of a new road: the cheapest over the land, round houses and water, until it meets another road ----
enum { SQ = 5, SIDE = 260 }; // squares of 5 m
typedef struct { float f; int at; } Step;
static void push(Step *h, int *n, Step v) { int i = (*n)++; while (i && h[(i - 1) / 2].f > v.f) { h[i] = h[(i - 1) / 2]; i = (i - 1) / 2; } h[i] = v; }
static Step pop(Step *h, int *n) { const Step o = h[0], v = h[--*n]; int i = 0; for (;;) { int k = 2 * i + 1; if (k >= *n) break; if (k + 1 < *n && h[k + 1].f < h[k].f) k++; if (h[k].f >= v.f) break; h[i] = h[k]; i = k; } h[i] = v; return o; }
static int find_way(const State *s, const Order *o, const Works *yet, const Lot *rail, Road *out, float *metres) { // rail: the way is for a train, to this station: it keeps further off, climbs less and joins nothing. // from u, v or the gate of a building, to x, z. yet: a building that is not there yet
    static float cost[SIDE * SIDE]; static int from[SIDE * SIDE]; static uint8_t shut[SIDE * SIDE], dear[SIDE * SIDE]; const float hw = rail ? HW + 1 : HW, steep = rail ? 4 : 1; static Step heap[SIDE * SIDE * 6]; static float px[SIDE * 8], pz[SIDE * 8];
    const Play *p = &s->world.play; out->n = 0; out->joined = 0; out->works = (uint8_t)o->who; *metres = 0; float ax = o->u, az = o->v, gx = ax, gz = az; int lead = 0;
    if (o->who < WORKS || yet) { const Works *w = yet ? yet : &p->works[o->who]; if (!w->on) return SITE_FAR; int last = -1; for (uint32_t i = 0; !yet && i < p->nroad; i++) if (p->road[i].works == o->who && !p->road[i].joined) last = (int)i;
        if (last >= 0) { ax = gx = p->road[last].x[p->road[last].n - 1]; az = gz = p->road[last].z[p->road[last].n - 1]; } else { local(w->turn, w->x, w->z, 0, YARD_Z, &gx, &gz); local(w->turn, w->x, w->z, 0, YARD_Z + 9, &ax, &az); lead = 1; } }
    float ex = o->x, ez = o->z; const float reach = hyp(ex - ax, ez - az); if (reach > SIDE * SQ * .7f) return SITE_FAR;
    const float x0 = (ax + ex) / 2 - SIDE * SQ / 2.f, z0 = (az + ez) / 2 - SIDE * SQ / 2.f;
    #define AT(x, z) ((int)clampf(((z) - z0) / SQ, 1, SIDE - 2) * SIDE + (int)clampf(((x) - x0) / SQ, 1, SIDE - 2))
    for (int q = 0; q < SIDE * SIDE; q++) { cost[q] = 1e9f; from[q] = -1; const int i = q % SIDE, j = q / SIDE; const float x = x0 + (i + .5f) * SQ, z = z0 + (j + .5f) * SQ; shut[q] = !i || !j || i == SIDE - 1 || j == SIDE - 1 || fabsf(x) > WORLD / 2 - 40 || fabsf(z) > WORLD / 2 - 40 || high(s, x, z) < .7f; }
    #define SHUT(bx, bz, hw, hd, c, sn, more) do { const Block B = {bx, bz, hw, hd, c, sn, 0}; const float r = hyp(hw, hd) + more; for (int j = (int)fmaxf((bz - r - z0) / SQ, 0); j <= (int)fminf((bz + r - z0) / SQ, SIDE - 1); j++) for (int i = (int)fmaxf((bx - r - x0) / SQ, 0); i <= (int)fminf((bx + r - x0) / SQ, SIDE - 1); i++) if (within(&B, x0 + (i + .5f) * SQ, z0 + (j + .5f) * SQ, more)) shut[j * SIDE + i] = 1; } while (0)
    for (int k = 0; k < s->nblocks; k++) { const Block *b = &s->blocks[k]; if (fabsf(b->x - x0 - SIDE * SQ / 2.f) < SIDE * SQ / 2.f + 30 && fabsf(b->z - z0 - SIDE * SQ / 2.f) < SIDE * SQ / 2.f + 30) SHUT(b->x, b->z, b->hw, b->hd, b->c, b->s, hw + 1.2f); }
    for (int k = 0; k < WORKS; k++) if (p->works[k].on) { const Works *w = &p->works[k]; SHUT(w->x, w->z, YARD_X, YARD_Z, cosf(w->turn), sinf(w->turn), HW + 1); }
    FREE_PLOTS(p) SHUT(zx, zz, YARD_X, YARD_Z, cosf(zt), sinf(zt), HW - .5f);
    if (yet) SHUT(yet->x, yet->z, YARD_X, YARD_Z, cosf(yet->turn), sinf(yet->turn), HW + 1);
    const Rail *line = &s->world.trade.rail; if (rail || line->on) { const Lot l = rail ? *rail : rail_lot(line); SHUT(l.x, l.z, l.hx, l.hz, cosf(l.turn), sinf(l.turn), (rail ? 2.5f : HW)); } if (rail) for (int k = 0; k < PLANTS; k++) if (s->world.trade.power.plant[k].on) { const Lot l = plant_lot(&s->world.trade.power.plant[k]); SHUT(l.x, l.z, l.hx, l.hz, cosf(l.turn), sinf(l.turn), hw); }
    // A road and the track may cross, but neither should run along on top of the other.
    memset(dear, 0, sizeof dear); 
    #define DEAR(px, pz, r) do { for (int j = (int)fmaxf((pz - (r) - z0) / SQ, 0); j <= (int)fminf((pz + (r) - z0) / SQ, SIDE - 1); j++) for (int i = (int)fmaxf((px - (r) - x0) / SQ, 0); i <= (int)fminf((px + (r) - x0) / SQ, SIDE - 1); i++) dear[j * SIDE + i] = 1; } while (0)
    if (rail) { for (int k = 0; k < s->town.nway; k++) { const Way *a = &s->town.way[k]; for (int e = 0; e + 1 < a->n; e++) { const int m = 1 + (int)(hyp(a->x[e + 1] - a->x[e], a->z[e + 1] - a->z[e]) / 4); for (int q = 0; q < m; q++) { const float qx = mixf(a->x[e], a->x[e + 1], (float)q / (float)m), qz = mixf(a->z[e], a->z[e + 1], (float)q / (float)m); DEAR(qx, qz, a->hw + 1); } } } }
    else for (int k = 0; k < s->track.n; k++) DEAR(s->track.x[k], s->track.z[k], 5);
    const int start = AT(ax, az); int goal = AT(ex, ez), n = 0; shut[start] = 0;
    if (shut[goal]) { float best = 1e9f; int g = -1; for (int r = 1; r < 12; r++) for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { const int q = goal + j * SIDE + i; if (q < 0 || q >= SIDE * SIDE || shut[q]) continue; const float d = hyp(i, j); if (d < best) { best = d; g = q; } } if (g < 0) return SITE_TAKEN; goal = g; ex = x0 + (g % SIDE + .5f) * SQ; ez = z0 + (g / SIDE + .5f) * SQ; }
    static const int8_t D[16][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {2, 1}, {1, 2}, {-2, 1}, {-1, 2}, {2, -1}, {1, -2}, {-2, -1}, {-1, -2}};
    const int gi = goal % SIDE, gj = goal / SIDE; cost[start] = 0; push(heap, &n, (Step){0, start});
    while (n) { const Step t = pop(heap, &n); if (t.at == goal) break; const int i = t.at % SIDE, j = t.at / SIDE; if (t.f > cost[t.at] + hyp(gi - i, gj - j) * SQ + .01f) continue; const float h = high(s, x0 + (i + .5f) * SQ, z0 + (j + .5f) * SQ);
        for (int k = 0; k < 16; k++) { const int a = i + D[k][0], b = j + D[k][1]; if (a < 1 || b < 1 || a > SIDE - 2 || b > SIDE - 2) continue; const int q = b * SIDE + a; if (shut[q] || (k > 7 && (shut[(j + D[k][1] / 2) * SIDE + i + D[k][0] / 2] || shut[(j + (D[k][1] + (D[k][1] > 0)) / 2) * SIDE + i + (D[k][0] + (D[k][0] > 0)) / 2]))) continue;
            const float l = hyp(D[k][0], D[k][1]) * SQ, up = fabsf(high(s, x0 + (a + .5f) * SQ, z0 + (b + .5f) * SQ) - h) / l, c = cost[t.at] + l * (1 + steep * (7 * up + 60 * up * up)) * (dear[q] ? 3.5f : 1); if (c < cost[q] && n < SIDE * SIDE * 6 - 1) { cost[q] = c; from[q] = t.at; push(heap, &n, (Step){c + hyp(gi - a, gj - b) * SQ, q}); } } }
    if (from[goal] < 0 && goal != start) return SITE_WET;
    int m = 0; for (int q = goal; q >= 0 && m < SIDE * 7; q = from[q]) { px[m] = x0 + (q % SIDE + .5f) * SQ; pz[m++] = z0 + (q / SIDE + .5f) * SQ; } px[0] = ex; pz[0] = ez; px[m - 1] = ax; pz[m - 1] = az; if (m == 1) { px[1] = ax; pz[1] = az; m = 2; }
    if (lead) { px[m] = gx; pz[m++] = gz; } // from the goal back to the start; now turned round, walked in even steps and smoothed
    float *x = out->x, *z = out->z; int c = 0; float left = 0; x[c] = px[m - 1]; z[c++] = pz[m - 1];
    for (int i = m - 1; i > 0 && c < ROADP; i--) { const float dx = px[i - 1] - px[i], dz = pz[i - 1] - pz[i], l = hyp(dx, dz); float d = 4 - left; for (; d <= l && c < ROADP; d += 4) { x[c] = px[i] + dx * d / l; z[c++] = pz[i] + dz * d / l; } left = l - (d - 4); }
    if (c >= ROADP) return SITE_FAR; if (left > 1.5f || c < 2) { x[c] = ex; z[c++] = ez; }
    const int hold = lead ? 3 : 1; for (int q = 0; q < 16 && !rail; q++) { float ox = x[0], oz = z[0]; for (int i = 1; i < c - 1; i++) { const float tx = x[i], tz = z[i]; if (i >= hold) { x[i] = .4f * tx + .3f * (ox + x[i + 1]); z[i] = .4f * tz + .3f * (oz + z[i + 1]); } ox = tx; oz = tz; } }
    // It ends where it meets another road, on that road's middle line.
    if (rail) { out->n = (uint16_t)c; return SITE_OK; }
    Near r = {0}; for (int i = lead ? 1 : 3; i < c; i++) { r = near_road(s, x[i], z[i], i == c - 1 ? 13 : .6f); if (r.way < 0) continue; x[i] = r.x; z[i] = r.z; if (i > 2 && hyp(x[i - 1] - r.x, z[i - 1] - r.z) < 2.5f) { x[i - 1] = r.x; z[i - 1] = r.z; i--; } c = i + 1; out->joined = 1; break; }
    if (!out->joined) { const float d = quay_out(s, x[c - 1], z[c - 1]); (void)d; }
    out->n = (uint16_t)c; for (int i = 1; i < c; i++) *metres += hyp(x[i] - x[i - 1], z[i] - z[i - 1]); return c < 2 || *metres < 6 ? SITE_ROAD : SITE_OK;
}
int lay_find(const State *s, const Order *o, Road *out, float *metres) {
    const Play *p = &s->world.play; const int in = o->who < WORKS && p->works[o->who].on ? zone_at(p, p->works[o->who].x, p->works[o->who].z, NULL) : 0; if (!in) return find_way(s, o, NULL, NULL, out, metres);
    const Zone *z = &p->zone[in - 1]; const Road *r = &p->road[z->road]; static Road other; int why = SITE_FAR; float best = 1e9f; out->n = 0; *metres = 0; // a building in a zone: one road from an end of its street, for all of them
    for (int e = 0; e < 2; e++) { const int i = e ? r->n - 1 : 0; float m; const Order q = {.what = DO_ROAD, .who = WORKS, .x = o->x, .z = o->z, .u = r->x[i], .v = r->z[i]}; const int w = find_way(s, &q, NULL, NULL, &other, &m); if (w != SITE_OK) { if (best > 1e8f) why = w; continue; } const float ex = other.x[other.n - 1] - r->x[0], ez = other.z[other.n - 1] - r->z[0]; if (other.joined && fabsf(-ex * z->dz + ez * z->dx) < 1 && ex * z->dx + ez * z->dz > -1 && ex * z->dx + ez * z->dz < hyp(r->x[r->n - 1] - r->x[0], r->z[r->n - 1] - r->z[0]) + 1) continue; if (m < best) best = m, *out = other, *metres = m, why = SITE_OK; }
    return why;
}
int lay_street_of(const State *s, const Order *o, Zone *out, Road *r, float *metres) { // an industrial street from x, z towards u, v, as far as the land allows
    float x = o->x, z = o->z; memset(out, 0, sizeof *out); r->n = 0; r->joined = 0; r->works = WORKS; *metres = 0; const Near n = near_road(s, x, z, 40); if (n.way >= 0) x = n.x, z = n.z; float dx = o->u - x, dz = o->v - z; const float l = hyp(dx, dz); if (l < 20) return SITE_FAR; dx /= l; dz /= l;
    *out = (Zone){.on = 1, .rows = (uint8_t)clampf((l + 20) / PITCH, 1, 8), .x = x, .z = z, .dx = dx, .dz = dz}; int why = SITE_OK; const int rows = out->rows; const float end = 7 + (float)rows * PITCH;
    float open = end; for (float d = 0; d <= end; d += 4) { const float px = x + dx * d, pz = z + dz * d, h = high(s, px, pz); int no = h < 1.1f ? SITE_WET : quay_out(s, px, pz) < 6 ? SITE_ROAD : off_built(s, px, pz) < HW + 1 ? SITE_TAKEN : 0; if (!no && d > (n.way >= 0 ? 26 : 0) && near_road(s, px, pz, 12).d < HW + 1) no = SITE_ROAD; for (int i = 0; !no && i < s->nblocks; i++) if (within(&s->blocks[i], px, pz, HW + 1)) no = SITE_TAKEN; if (no) { why = no; open = d - 6; break; } }
    out->rows = (uint8_t)clampf((open - 7 + 2) / PITCH, 0, 8); int most = 0;
    for (int i = 0; i < 2 * out->rows; i++) { float px, pz, t; out->plots |= 1u << i; zone_plot(out, i, &px, &pz, &t); int no = fits(s, px, pz, t, YARD_X, YARD_Z); for (int e = 0; !no && e < 9; e++) { float ex, ez; local(t, px, pz, (float)(e % 3 - 1) * YARD_X, (float)(e / 3 - 1) * YARD_Z, &ex, &ez); if (off_built(s, ex, ez) < 2) no = SITE_TAKEN; } if (no) out->plots &= ~(1u << i), why = why ? why : no; else most = i / 2 + 1; }
    out->rows = (uint8_t)most; if (!most) return why ? why : SITE_FAR; const int c = (int)((7 + (float)most * PITCH) / 4) + 1; for (int i = 0; i < c; i++) r->x[i] = x + dx * 4 * (float)i, r->z[i] = z + dz * 4 * (float)i; r->n = (uint16_t)c; *metres = 4 * (float)(c - 1); return SITE_OK;
}
int lay_reach(const State *s, float x, float z, float turn, float *metres) { // could the lorries get out of a building here, and how long would its road to the harbour be? With the building in its own way, as it will be
    static Road r; const Yard *y = &s->town.port; const Works w = {.on = 1, .x = x, .z = z, .turn = turn}; const Order o = {.what = DO_ROAD, .who = WORKS, .x = y->x - y->ox * 53 - y->ax * 8, .z = y->z - y->oz * 53 - y->az * 8}; return find_way(s, &o, &w, NULL, &r, metres);
}

// ---- changing the land ----
static void touched(State *s, float x0, float z0, float x1, float z1) { float *f = s->fresh; if (f[2] <= f[0]) { f[0] = x0; f[1] = z0; f[2] = x1; f[3] = z1; } else { f[0] = fminf(f[0], x0); f[1] = fminf(f[1], z0); f[2] = fmaxf(f[2], x1); f[3] = fmaxf(f[3], z1); } }
static void settle(State *s, float x0, float z0, float x1, float z1) { // light, plants and detail follow the new ground
    const int i0 = (int)clampf((x0 + WORLD / 2) / CELL, 1, GRID - 2), i1 = (int)clampf((x1 + WORLD / 2) / CELL + 1, 1, GRID - 2), j0 = (int)clampf((z0 + WORLD / 2) / CELL, 1, GRID - 2), j1 = (int)clampf((z1 + WORLD / 2) / CELL + 1, 1, GRID - 2);
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) { const float gx = (s->h[j][i - 1] - s->h[j][i + 1]) / (2 * CELL), gz = (s->h[j - 1][i] - s->h[j + 1][i]) / (2 * CELL), k = 1 / sqrtf(gx * gx + gz * gz + 1); s->land[j][i][0] = (uint8_t)lrintf(127.5f + 127 * gx * k); s->land[j][i][1] = (uint8_t)lrintf(127.5f + 127 * gz * k); }
    for (int b = j0 / PATCH; b <= j1 / PATCH && b < NPATCH; b++) for (int a = i0 / PATCH; a <= i1 / PATCH && a < NPATCH; a++) scene_patch(s, a, b);
    touched(s, x0, z0, x1, z1);
}
static void clear_plants(State *s, float x0, float z0, float x1, float z1, float (*off)(const void *, float, float), const void *me, float keep) { // whatever grows where you build
    const float R = PATCH * CELL; const int a0 = (int)((x0 + WORLD / 2) / R), a1 = (int)((x1 + WORLD / 2) / R), b0 = (int)((z0 + WORLD / 2) / R), b1 = (int)((z1 + WORLD / 2) / R);
    for (int b = b0 < 0 ? 0 : b0; b <= b1 && b < NPATCH; b++) for (int a = a0 < 0 ? 0 : a0; a <= a1 && a < NPATCH; a++) for (uint32_t n = s->cell[b * NPATCH + a]; n < s->cell[b * NPATCH + a + 1]; n++) { Inst *k = &s->inst[n]; const int m = s->what[n]; if (!(is_plant(m) || (m >= M_ROCK && m < M_ROCK + 5) || m == M_LAMP || m == M_STALL || m == M_PARASOL || m == M_CAR || m == M_BUS)) continue; const float d = off(me, k->p[0], k->p[2]); if (d < (is_plant(m) ? keep + 1.6f * hyp(k->c, k->s) : keep)) k->h = k->c = k->s = 0; }
}
static void clear_house(State *s, int i) { // the town may have been drawn differently since you built here: what you built stays, the hut in its way goes
    const Block b = s->blocks[i]; const float R = PATCH * CELL, r = hyp(b.hw, b.hd); const int a0 = (int)((b.x - r + WORLD / 2) / R), a1 = (int)((b.x + r + WORLD / 2) / R), b0 = (int)((b.z - r + WORLD / 2) / R), b1 = (int)((b.z + r + WORLD / 2) / R); int found = 0;
    for (int pass = 0; pass < 2; pass++) for (int j = b0 < 0 ? 0 : b0; j <= b1 && j < NPATCH; j++) for (int q = a0 < 0 ? 0 : a0; q <= a1 && q < NPATCH; q++) for (uint32_t n = s->cell[j * NPATCH + q]; n < s->cell[j * NPATCH + q + 1]; n++) { Inst *k = &s->inst[n]; const int m = s->what[n]; if (!within(&b, k->p[0], k->p[2], .5f)) continue; if (!pass) found |= (m >= M_STONE && m < M_STONE + 10) || (m >= M_SWAHILI && m < M_SWAHILI + 4); else if (found) k->h = k->c = k->s = 0; }
    if (found) { memmove(&s->blocks[i], &s->blocks[i + 1], (size_t)(s->nblocks - i - 1) * sizeof b); s->nblocks--; }
}
static float off_lot(const void *me, float x, float z) { const Lot *w = me; const float c = cosf(w->turn), s = sinf(w->turn), dx = x - w->x, dz = z - w->z, a = fabsf(dx * c + dz * s) - w->hx, b = fabsf(-dx * s + dz * c) - w->hz; return fmaxf(a, b) < 0 ? fmaxf(a, b) : hyp(fmaxf(a, 0), fmaxf(b, 0)); }
static float off_road(const void *me, float x, float z) { const Way *a = me; float best = 1e9f, t; for (int e = 0; e < a->n - 1; e++) best = fminf(best, to_piece(a->x, a->z, e, x, z, &t)); return best - a->hw; }
#define NODES(X0, Z0, X1, Z1) for (int j = (int)clampf(ceilf(((Z0) + WORLD / 2) / CELL), 0, GRID - 1); j <= (int)clampf(((Z1) + WORLD / 2) / CELL, 0, GRID - 1); j++) for (int i = (int)clampf(ceilf(((X0) + WORLD / 2) / CELL), 0, GRID - 1); i <= (int)clampf(((X1) + WORLD / 2) / CELL, 0, GRID - 1); i++)
static void bare(State *s, int i, int j, float d) { uint8_t *l = s->land[j][i], *g = s->soil[j][i]; l[3] = (uint8_t)(l[3] * ramp(2, 7, d)); g[3] = (uint8_t)fminf(g[3], 255 * clampf(d / 8, 0, 1)); g[1] = (uint8_t)fmaxf(g[1], 255 * .55f * ramp(6, 1, d)); g[0] = (uint8_t)(g[0] * ramp(1, 5, d)); }

// ---- the town: houses, and the streets they need ----
static int crowded(const State *s, float x, float z, float turn, float hx, float hz) { // would this lie where the town can grow, now or later? Fields keep off that, whatever stands there today
    const Town *t = &s->town; const Block me = {x, z, hx, hz, cosf(turn), sinf(turn), 0}, wide = {x, z, hx + 2, hz + 2, me.c, me.s, 0};
    for (int i = 0; i < t->nhome; i++) { const Home *h = &t->home[i]; if (hyp(h->x - x, h->z - z) < 14) return 1; const Block b = {h->x, h->z, 7.4f, 7.4f, cosf(h->turn), sinf(h->turn), 0}; if (meets(&wide, &b)) return 1; }
    for (int k = 0; k < t->nstreet; k++) { const Way *a = &t->street[k].all; for (int i = 0; i < a->n; i++) if (within(&me, a->x[i], a->z[i], a->hw + 6)) return 1; } return 0;
}
static float off_built(const State *s, float x, float z) { // metres to the nearest yard you built: works, fields, plants
    float d = 1e9f; FREE_PLOTS(&s->world.play) { const Lot l = {zx, zz, zt, 0, YARD_X, YARD_Z}; d = fminf(d, off_lot(&l, x, z)); } for (int k = 0; k < WORKS; k++) if (s->world.play.works[k].on) { const Works *w = &s->world.play.works[k]; const Lot l = works_lot(w); d = fminf(d, off_lot(&l, x, z)); if (w->size == FARM) for (int e = 0; e < PLOTS; e++) if (s->field[e].on) { const Lot f = {s->field[e].x, s->field[e].z, w->turn, 0, YARD_X, YARD_Z}; d = fminf(d, off_lot(&f, x, z)); } }
    for (int k = 0; k < PLANTS; k++) if (s->world.trade.power.plant[k].on) { const Lot l = plant_lot(&s->world.trade.power.plant[k]); d = fminf(d, off_lot(&l, x, z)); } if (s->world.trade.rail.on) { const Lot l = rail_lot(&s->world.trade.rail); d = fminf(fminf(d, off_lot(&l, x, z)), off_track(s, x, z, NULL) - 2.2f); } return d;
}
int lay_free(const State *s, int home) { // could this house be built now? Nothing of yours is in its way, nor on the piece of street it needs
    const Town *t = &s->town; const Home *h = &t->home[home]; if (s->nblocks > MAX_BLOCKS - 120 || off_built(s, h->x, h->z) < 13) return 0;
    for (int k = t->nbare; k < t->nway; k++) if (off_road(&t->way[k], h->x, h->z) < 8.5f) return 0;
    for (uint32_t j = 0; j < s->world.railway.count; j++) { const Road *r = &s->world.railway.line[j]; for (int i = 0; i < r->n; i++) if (hyp(r->x[i] - h->x, r->z[i] - h->z) < 9) return 0; } // nor on the rails
    const Block me = {h->x, h->z, 6.2f, 5.4f, cosf(h->turn), sinf(h->turn), 0}; for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; if (hyp(b->x - h->x, b->z - h->z) < 9 + hyp(b->hw, b->hd) && meets(&me, b)) return 0; }
    for (int i = 0; i < WIRES; i++) { const Cable *c = &s->cable[i]; if (s->world.trade.power.wire[i].on) for (int e = 0; e + 1 < c->n; e++) { const float dx = c->x[e + 1] - c->x[e], dz = c->z[e + 1] - c->z[e], f = clampf(((h->x - c->x[e]) * dx + (h->z - c->z[e]) * dz) / fmaxf(dx * dx + dz * dz, .01f), 0, 1); if (hyp(c->x[e] + dx * f - h->x, c->z[e] + dz * f - h->z) < 9.5f) return 0; } } // not under a power line
    Reach r[3]; town_path(t, h, r); for (int k = 0; k < 3; k++) { if (r[k].street < 0) continue; const Street *a = &t->street[r[k].street]; for (int i = r[k].a < r[k].b ? r[k].a : r[k].b, e = r[k].a < r[k].b ? r[k].b : r[k].a; i <= e; i++) if ((i < a->lo || i > a->hi) && off_built(s, a->all.x[i], a->all.z[i]) < a->all.hw + 2) return 0; }
    return 1;
}
void lay_house(State *s, int home) {
    static const float TOP[4] = {4.5f, 4.5f, 6, 11}; const Home *h = &s->town.home[home]; const Lot l = {h->x, h->z, h->turn, h->y, 6.4f, 5}; if (s->nblocks < MAX_BLOCKS) s->blocks[s->nblocks++] = (Block){h->x, h->z, 5.4f, 4.2f, cosf(h->turn), sinf(h->turn), h->y + TOP[h->kind < 4 ? h->kind : 0]};
    clear_plants(s, h->x - 14, h->z - 14, h->x + 14, h->z + 14, off_lot, &l, 1); NODES(h->x - 13, h->z - 13, h->x + 13, h->z + 13) { const float d = fmaxf(off_lot(&l, i * CELL - WORLD / 2, j * CELL - WORLD / 2), 0); if (d > 5) continue; uint8_t *a = s->land[j][i], *g = s->soil[j][i]; a[3] = (uint8_t)(a[3] * ramp(1, 5, d)); g[1] = (uint8_t)fmaxf(g[1], 255 * .5f * ramp(4.5f, 0, d)); } // trodden earth round the door
    touched(s, h->x - 14, h->z - 14, h->x + 14, h->z + 14);
}
void lay_taller(State *s, int home) { // five floors where the house stood: the same walls, only higher
    const Home *h = &s->town.home[home]; for (int i = 0; i < s->nblocks; i++) if (s->blocks[i].x == h->x && s->blocks[i].z == h->z) { s->blocks[i].top = h->y + (h->kind == 5 ? 34 : 17); return; }
}
void lay_street(State *s, int street, int from, int to) { // from point to point of what is open of it
    const Way *w = &s->town.way[street]; if (w->n < 2) return; if (from < 0) from = 0; if (to > w->n - 1) to = w->n - 1; float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f; for (int e = from; e <= to; e++) x0 = fminf(x0, w->x[e]), x1 = fmaxf(x1, w->x[e]), z0 = fminf(z0, w->z[e]), z1 = fmaxf(z1, w->z[e]);
    for (int e = from; e < to; e++) { if (w->air[e]) continue; const float x = (w->x[e] + w->x[e + 1]) / 2, z = (w->z[e] + w->z[e + 1]) / 2, R = w->hw + 11; NODES(x - R, z - R, x + R, z + R) { float f; const float d = fmaxf(to_piece(w->x, w->z, e, i * CELL - WORLD / 2, j * CELL - WORLD / 2, &f) - w->hw, 0); if (d < 8) bare(s, i, j, d); } }
    clear_plants(s, x0 - 12, z0 - 12, x1 + 12, z1 + 12, off_road, w, 1.2f); touched(s, x0 - 14, z0 - 14, x1 + 14, z1 + 14);
}

static void lay_yard(State *s, const Lot *w) { // flat ground, and nothing left standing on it
    const float far_ = hyp(w->hx, w->hz) + 17, x0 = w->x - far_, x1 = w->x + far_, z0 = w->z - far_, z1 = w->z + far_;
    NODES(x0, z0, x1, z1) { const float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2, d = off_lot(w, x, z); if (d > 17) continue; const float full = ramp(15, 1.5f, d) * (d < 1.5f ? 1 : ramp(0, .5f, s->soil[j][i][3] / 255.f)); if (s->h[j][i] > .5f || full > .6f) s->h[j][i] = mixf(s->h[j][i], w->y - .06f, full); if (d < 8) bare(s, i, j, fmaxf(d, 0)); }
    const Block me = lot_block(w, 0); for (int q = s->nblocks - 1; q >= 0; q--) { const Block b = s->blocks[q]; int hit = 0; if (hyp(b.x - w->x, b.z - w->z) > 32 + hyp(b.hw, b.hd)) continue; for (int e = 0; e < 9; e++) { float px, pz; local(atan2f(b.s, b.c), b.x, b.z, (float)(e % 3 - 1) * b.hw, (float)(e / 3 - 1) * b.hd, &px, &pz); hit |= within(&me, px, pz, 0); } if (hit) clear_house(s, q); }
    clear_plants(s, x0, z0, x1, z1, off_lot, w, 1.5f); settle(s, x0 - 4, z0 - 4, x1 + 4, z1 + 4);
}
static const float PLOT[PLOTS][2] = {{-1, 0}, {1, 0}, {0, -1}, {-1, -1}, {1, -1}};
static void plot(const Works *w, int e, float *x, float *z) { local(w->turn, w->x, w->z, PLOT[e][0] * (2 * YARD_X + 3), PLOT[e][1] * (2 * YARD_Z + 2), x, z); }
int lay_fields(const State *s, float x, float z) { Works w = {.x = x, .z = z}; if (lay_site(s, x, z, &w.turn)) return 0; int n = 0; for (int e = 0; e < PLOTS; e++) { float px, pz; plot(&w, e, &px, &pz); n += !crowded(s, px, pz, w.turn, YARD_X, YARD_Z) && !fits(s, px, pz, w.turn, YARD_X, YARD_Z); } return n; } // how much wheat has room round a farm here
static float lay_value(int fields, float road) { return fields ? 80 * (float)fields - road : -500 - road; }
void lay_works(State *s, int n) {
    const Works *w = &s->world.play.works[n]; const Lot lot = works_lot(w); int room[PLOTS] = {0}; const int first = w->size == FARM && s->world.food.village; if (first) for (int e = 0; e < PLOTS; e++) { float x, z; plot(w, e, &x, &z); room[e] = !crowded(s, x, z, w->turn, YARD_X, YARD_Z) && !fits(s, x, z, w->turn, YARD_X, YARD_Z); } // all at once, before any ground is levelled: as many fields as the tip promised. Older games keep the fields they had
    lay_yard(s, &lot); float px, pz; local(w->turn, w->x, w->z, 0, -8, &px, &pz); if (s->nblocks < MAX_BLOCKS) s->blocks[s->nblocks++] = (Block){px, pz, 19, 7.5f, cosf(w->turn), sinf(w->turn), w->y + 9};
    if (w->size == BASE) { const float r = 78; clear_plants(s, w->x - r, w->z - r, w->x + r, w->z + r, off_lot, &lot, 40); } // open land all round it: the guns stand there and must see the sky
    if (w->size != FARM) return;
    for (int e = 0; e < PLOTS; e++) { Works f = *w; Field *q = &s->field[e]; plot(w, e, &f.x, &f.z); q->on = (first ? room[e] : !crowded(s, f.x, f.z, f.turn, YARD_X, YARD_Z) && !fits(s, f.x, f.z, f.turn, YARD_X, YARD_Z)) && s->nblocks < MAX_BLOCKS; if (!q->on) continue; f.y = 0; for (int i = 0; i < 9; i++) { local(f.turn, f.x, f.z, (float)(i % 3 - 1) * 15, (float)(i / 3 - 1) * 12, &px, &pz); f.y += high(s, px, pz) / 9; }
        f.y = fmaxf(f.y, 1.6f); *q = (Field){f.x, f.y, f.z, 1}; const Lot field = works_lot(&f); lay_yard(s, &field); s->blocks[s->nblocks++] = (Block){f.x, f.z, YARD_X - 1, YARD_Z - 1, cosf(f.turn), sinf(f.turn), f.y + .9f}; }
}
static void level(State *s, Way *a, const uint8_t *pin, int rounds, int road) { // the land under a road or the track: as high as its middle line, smoothed, and cleared. pin: points that keep their height
    const int c = a->n; const float hw = a->hw; float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f; for (int i = 0; i < c; i++) x0 = fminf(x0, a->x[i]), x1 = fmaxf(x1, a->x[i]), z0 = fminf(z0, a->z[i]), z1 = fmaxf(z1, a->z[i]);
    float y[WAYP]; memcpy(y, a->y, sizeof y); for (int q = 0; q < rounds; q++) { float b[WAYP]; memcpy(b, y, sizeof b); for (int i = 1; i < c - 1; i++) if (!pin[i]) y[i] = .5f * b[i] + .25f * (b[i - 1] + b[i + 1]); } memcpy(a->y, y, sizeof y);
    x0 -= 20; z0 -= 20; x1 += 20; z1 += 20; const float R = hw + 13;
    // How much each corner of the land gives way: not where another road or a yard already lies.
    const int I0 = (int)clampf((x0 + WORLD / 2) / CELL, 0, GRID - 1), J0 = (int)clampf((z0 + WORLD / 2) / CELL, 0, GRID - 1), I1 = (int)clampf((x1 + WORLD / 2) / CELL + 1, 0, GRID - 1), J1 = (int)clampf((z1 + WORLD / 2) / CELL + 1, 0, GRID - 1), W = I1 - I0 + 1, H = J1 - J0 + 1; float *g = calloc((size_t)(W * H) * 4, sizeof *g);
    for (int q = 0; q < W * H; q++) g[q * 4 + 3] = 99;
    for (int e = 0; e < c - 1; e++) NODES((a->x[e] + a->x[e + 1]) / 2 - R - 2, (a->z[e] + a->z[e + 1]) / 2 - R - 2, (a->x[e] + a->x[e + 1]) / 2 + R + 2, (a->z[e] + a->z[e + 1]) / 2 + R + 2) { if (i < I0 || j < J0 || i > I1 || j > J1) continue; float f, *q = &g[((j - J0) * W + i - I0) * 4]; const float d = to_piece(a->x, a->z, e, i * CELL - WORLD / 2, j * CELL - WORLD / 2, &f), k = 1 / powf(.6f + d, 3); q[0] += k * mixf(a->y[e], a->y[e + 1], f); q[1] += k; q[2] = fmaxf(q[2], ramp(10, 0, fmaxf(d - hw - 1, 0))); q[3] = fminf(q[3], fmaxf(d - hw, 0)); }
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) { const float *q = &g[((j - J0) * W + i - I0) * 4]; if (q[2] > 0) { const float was = s->soil[j][i][3] / 255.f, x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2; float full = q[2] * ramp(0, .8f, was); const float d = quay_out(s, x, z); full *= ramp(0, 5, d); if (road && s->track.n && full > 0) full *= ramp(1.6f, 4.5f, off_track(s, x, z, NULL)); if (full > 0 && (s->h[j][i] > .4f || full > .6f)) s->h[j][i] = mixf(s->h[j][i], q[0] / q[1], full); } if (q[3] < 8) bare(s, i, j, q[3]); }
    free(g); 
    for (int q = s->nblocks - 1; q >= 0; q--) { const Block b = s->blocks[q]; int hit = 0; for (int e = 0; e < c && !hit; e++) hit = within(&b, a->x[e], a->z[e], hw); if (hit) clear_house(s, q); }
    clear_plants(s, x0, z0, x1, z1, off_road, a, 1.2f); settle(s, x0, z0, x1, z1);
}
static void junctions(State *s, int me);
void lay_road(State *s, int n) {
    const Road *r = &s->world.play.road[n]; Town *t = &s->town; if (t->nway >= WAYS) return; Way *a = &t->way[t->nway]; memset(a, 0, sizeof *a); a->hw = HW; a->kind = ROAD; const int c = a->n = r->n < WAYP ? r->n : WAYP; float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for (int i = 0; i < c; i++) { a->x[i] = r->x[i]; a->z[i] = r->z[i]; x0 = fminf(x0, a->x[i]); x1 = fmaxf(x1, a->x[i]); z0 = fminf(z0, a->z[i]); z1 = fmaxf(z1, a->z[i]); a->y[i] = fmaxf(high(s, a->x[i], a->z[i]), 1.6f); } (void)x0; (void)x1;
    for (int e = 0; e < 2; e++) { const int i = e ? c - 1 : 0; const Near q = near_road(s, a->x[i], a->z[i], 1); if (q.way >= 0) a->y[i] = q.y; } // it starts and ends as high as the roads it meets, or the yard
    if (r->works < WORKS) { const Works *w = &s->world.play.works[r->works]; const Lot lot = works_lot(w); if (off_lot(&lot, a->x[0], a->z[0]) < 1) a->y[0] = a->y[1] = w->y; }
    if (r->joined & ROAD_DRAWN) { for (int k = 0; k < WORKS; k++) if (s->world.play.works[k].on && c > 3) { const Works *w = &s->world.play.works[k]; const Lot lot = works_lot(w); if (off_lot(&lot, a->x[c - 1], a->z[c - 1]) < 1) a->y[c - 1] = a->y[c - 2] = w->y; } for (int i = 2; i < c - 2; i++) { const Near q = near_road(s, a->x[i], a->z[i], 0); if (q.way >= 0) a->y[i] = q.y; } } // level with what it crosses
    uint8_t pin[WAYP] = {0}; if (s->track.n) for (int i = 0; i < c; i++) { float h; if (off_track(s, a->x[i], a->z[i], &h) < HW + 1.5f) a->y[i] = h, pin[i] = 1; } // level with the rails where it crosses them
    t->nway++; level(s, a, pin, 30, 1); if (r->joined & ROAD_DRAWN) junctions(s, t->nway - 1); else for (int e = 0; e < 2; e++) if (t->ncross < 96 && (e ? r->joined : 0)) t->cross[t->ncross++] = (Cross){a->x[c - 1], a->z[c - 1], 5.6f};
    roads_paint(s, (int)(z0 - 24 + WORLD / 2), (int)(z1 + 24 + WORLD / 2));
}

#include "curves.h"
#include "tracks.h"
#include "draw.h"
#include "rounder.h"

// ---- the round trip of the lorries ----
typedef struct { float x[LOOPP], z[LOOPP], y[LOOPP]; int n; } Line;
static void add(Line *l, float x, float y, float z) { if (l->n < LOOPP) { l->x[l->n] = x; l->y[l->n] = y; l->z[l->n++] = z; } }
static float far[WAYS * WAYP]; static int prev[WAYS * WAYP]; // what the search below found: metres to every point of every road, and where it came from
static int nearest(const Town *t, float x, float z, float within) { int at = -1; for (int k = 0; k < t->nway; k++) for (int i = 0; i < t->way[k].n; i++) { const float d = hyp(t->way[k].x[i] - x, t->way[k].z[i] - z); if (d < within) { within = d; at = k * WAYP + i; } } return at; }
static int search(const State *s, const Works *w) { // from the gate of a building outwards, over all the roads
    const Town *t = &s->town; const int N = WAYS * WAYP; static int queue[WAYS * WAYP]; static uint8_t in[WAYS * WAYP]; static struct { int a, b; float d; } link[4000]; int nlink = 0;
    for (int i = 0; i < N; i++) { far[i] = 1e9f; prev[i] = -1; in[i] = 0; }
    #define LINK(A, B, D) do { if (nlink < 4000) { link[nlink].a = (A); link[nlink].b = (B); link[nlink++].d = (D); } } while (0)
    for (int k = 0; k < t->nway; k++) for (int e = 0; e < 2; e++) { const Way *a = &t->way[k]; if (a->n < 2) continue; const int i = e ? a->n - 1 : 0; for (int q = 0; q < t->nway; q++) if (q != k) { const Way *b = &t->way[q]; int at = -1; float best = b->hw + a->hw + 3; for (int f = 0; f < b->n; f++) { const float d = hyp(b->x[f] - a->x[i], b->z[f] - a->z[i]); if (d < best) { best = d; at = f; } } if (at >= 0) LINK(k * WAYP + i, q * WAYP + at, best + .1f); } }
    for (int c = 0; c < t->ncross; c++) { int hit[8], nh = 0; for (int k = 0; k < t->nway && nh < 8; k++) { const Way *a = &t->way[k]; int at = -1; float best = 6; for (int i = 0; i < a->n; i++) { const float d = hyp(a->x[i] - t->cross[c].x, a->z[i] - t->cross[c].z); if (d < best) { best = d; at = i; } } if (at >= 0) hit[nh++] = k * WAYP + at; } for (int a = 0; a < nh; a++) for (int b = a + 1; b < nh; b++) LINK(hit[a], hit[b], 4); }
    float gx, gz; local(w->turn, w->x, w->z, 0, YARD_Z, &gx, &gz); const int start = nearest(t, gx, gz, 9); if (start < 0) return 0;
    int head = 0, tail = 0, count = 1; far[start] = 0; queue[tail++] = start; in[start] = 1; while (count) { const int q = queue[head]; head = (head + 1) % N; count--; in[q] = 0; const int k = q / WAYP, i = q % WAYP; const Way *a = &t->way[k];
        #define REACH(Q, D) do { const int r = (Q); const float d = far[q] + (D); if (d < far[r] - .01f) { far[r] = d; prev[r] = q; if (!in[r]) { in[r] = 1; queue[tail] = r; tail = (tail + 1) % N; count++; } } } while (0)
        if (i) REACH(q - 1, hyp(a->x[i - 1] - a->x[i], a->z[i - 1] - a->z[i])); if (i < a->n - 1) REACH(q + 1, hyp(a->x[i + 1] - a->x[i], a->z[i + 1] - a->z[i])); for (int e = 0; e < nlink; e++) { if (link[e].a == q) REACH(link[e].b, link[e].d); if (link[e].b == q) REACH(link[e].a, link[e].d); } }
    return 1;
}
static int lay_round(State *s, const Works *w, Loop *o) { // to the harbour and back. Call search first
    const Town *t = &s->town; const int N = WAYS * WAYP; memset(o, 0, sizeof *o); float hx, hz; quay_at(s, -8.1f, 53, &hx, &hz); const int goal = nearest(t, hx, hz, 9); if (goal < 0 || far[goal] > 1e8f) return 0;
    static int road[WAYS * WAYP]; int m = 0; for (int q = goal; q >= 0 && m < N; q = prev[q]) road[m++] = q; if (m > LOOPP / 2) return 0; // from the harbour back to the gate
    static float rx[WAYS * WAYP], ry[WAYS * WAYP], rz[WAYS * WAYP]; for (int i = 0; i < m; i++) { const Way *a = &t->way[road[m - 1 - i] / WAYP]; const int e = road[m - 1 - i] % WAYP; rx[i] = a->x[e]; ry[i] = a->y[e]; rz[i] = a->z[e]; }
    for (int q = 0; q < 2; q++) for (int i = 1; i < m - 1; i++) { rx[i] = .5f * rx[i] + .25f * (rx[i - 1] + rx[i + 1]); rz[i] = .5f * rz[i] + .25f * (rz[i - 1] + rz[i + 1]); }
    if (m < 3) return 0;
    static Line l; l.n = 0; const float KEEP = HW * .5f, port_y = t->port.y; int dock = 0; // they keep left
    #define IN_WORKS(a, b) do { float X, Z; local(w->turn, w->x, w->z, a, b, &X, &Z); add(&l, X, w->y, Z); } while (0)
    #define ON_QUAY(a, b) do { float X, Z; quay_at(s, a, b, &X, &Z); add(&l, X, port_y, Z); } while (0)
    IN_WORKS(0, 4); IN_WORKS(5, 4.2f); IN_WORKS(9, 6); IN_WORKS(9.4f, 10); IN_WORKS(6, 13.6f); IN_WORKS(2.6f, 16);
    for (int side = 0; side < 2; side++) { for (int e = 0; e < m; e++) { const int i = side ? m - 1 - e : e, u = i ? i - 1 : 0, v = i < m - 1 ? i + 1 : i; float dx = rx[v] - rx[u], dz = rz[v] - rz[u]; const float d = hyp(dx, dz) + 1e-6f; dx /= d; dz /= d; if (side) { dx = -dx; dz = -dz; } add(&l, rx[i] + dz * KEEP, ry[i], rz[i] - dx * KEEP); } 
        if (!side) { ON_QUAY(-6.4f, 44); ON_QUAY(-3, 36); ON_QUAY(2, 30); ON_QUAY(3.5f, 26); ON_QUAY(0, 23.4f); dock = l.n; ON_QUAY(-6, 23.2f); ON_QUAY(-12, 23.4f); ON_QUAY(-16, 26); ON_QUAY(-16, 31); ON_QUAY(-12.5f, 38); ON_QUAY(-9.8f, 44); } }
    IN_WORKS(-2.6f, 16); IN_WORKS(-6, 13.6f); IN_WORKS(-9.4f, 10); IN_WORKS(-9, 6); IN_WORKS(-5, 4.2f); IN_WORKS(0, 4);
    // Even steps, round corners, and how fast each may be taken.
    float dockx = l.x[dock], dockz = l.z[dock], left = 0, *x = o->x, *z = o->z, *y = o->y; int c = 0; x[c] = l.x[0]; y[c] = l.y[0]; z[c++] = l.z[0];
    for (int i = 0; i < l.n - 1 && c < LOOPP; i++) { const float dx = l.x[i + 1] - l.x[i], dz = l.z[i + 1] - l.z[i], d = hyp(dx, dz); if (d < 1e-3f) continue; float f = 2 - left; for (; f <= d && c < LOOPP; f += 2) { x[c] = l.x[i] + dx * f / d; z[c] = l.z[i] + dz * f / d; y[c++] = mixf(l.y[i], l.y[i + 1], f / d); } left = d - (f - 2); }
    if (c >= LOOPP || c < 20) return 0;
    for (int q = 0; q < 5; q++) { float ox = x[0], oz = z[0], oy = y[0]; for (int i = 1; i < c - 1; i++) { const float tx = x[i], tz = z[i], ty = y[i]; x[i] = .5f * tx + .25f * (ox + x[i + 1]); z[i] = .5f * tz + .25f * (oz + z[i + 1]); y[i] = .5f * ty + .25f * (oy + y[i + 1]); ox = tx; oz = tz; oy = ty; } }
    float best = 1e9f; for (int i = 0; i < c; i++) { const float d = hyp(x[i] - dockx, z[i] - dockz); if (d < best) { best = d; o->port = i * 2.f; } }
    for (int i = 0; i < c; i++) { const int u = i > 2 ? i - 2 : 0, v = i < c - 3 ? i + 2 : c - 1; const float ax = x[i] - x[u], az = z[i] - z[u], bx = x[v] - x[i], bz = z[v] - z[i], turn = fabsf(atan2f(ax * bz - az * bx, ax * bx + az * bz)) / 4 + 1e-4f; o->v[i] = clampf(sqrtf(4.5f / turn), 4, 15); }
    for (int i = c - 2; i >= 0; i--) o->v[i] = fminf(o->v[i], sqrtf(o->v[i + 1] * o->v[i + 1] + 2 * 4 * 2));
    o->n = c; o->len = (c - 1) * 2.f; return 1;
}
void lay_plant(State *s, int i, int new) {
    Plant *p = &s->world.trade.power.plant[i]; Lot l = plant_lot(p); if (new) { float y = 0; for (int e = 0; e < 25; e++) { float px, pz; local(l.turn, l.x, l.z, (float)(e % 5 - 2) / 2 * l.hx, (float)(e / 5 - 2) / 2 * l.hz, &px, &pz); y += high(s, px, pz) / 25; } p->y = l.y = fmaxf(y, 1.9f); }
    lay_yard(s, &l); if (s->nblocks < MAX_BLOCKS) { s->blocks[s->nblocks] = lot_block(&l, 0); s->blocks[s->nblocks++].top = l.y + 3; }
}

// ---- power lines ----
// A line goes as straight as it can. Every pole tries a few places to the side, and the whole row is chosen together: no pole on a road, in a yard or in a house, no wire through a roof, and no zigzag.
enum { ASIDE = 13 };
static const float SIDE_STEP[ASIDE] = {0, 2, -2, 4, -4, 6.5f, -6.5f, 9.5f, -9.5f, 13, -13, 17, -17};
static Lot end_lot(const State *s, int e) { if (e < WORKS) return works_lot(&s->world.play.works[e]); if (e == TOWN) return (Lot){s->town.post.x, s->town.post.z, 0, high(s, s->town.post.x, s->town.post.z), .1f, .1f}; return plant_lot(&s->world.trade.power.plant[e - WORKS]); }
static float leaves(const Lot *l, float dx, float dz) { const float c = cosf(l->turn), n = sinf(l->turn); return fminf((l->hx + 1.3f) / fmaxf(fabsf(dx * c + dz * n), 1e-4f), (l->hz + 1.3f) / fmaxf(fabsf(-dx * n + dz * c), 1e-4f)); } // metres from its middle to just outside its fence
static void hook(const State *s, int e, float x, float z, float *hx, float *hy, float *hz) { // where the line is fixed to a building: the wall nearest to its last pole, or the box beside a plant
    const Lot l = end_lot(s, e); if (e == TOWN) { *hx = l.x; *hz = l.z; *hy = l.y + HANGS; return; } if (e >= WORKS) { const int sun = s->world.trade.power.plant[e - WORKS].kind == SOLAR; local(l.turn, l.x, l.z, sun ? 14.6f : 6.4f, sun ? -9.8f : -4.2f, hx, hz); *hy = l.y + (sun ? 3.3f : 3.7f); return; }
    const float c = cosf(l.turn), n = sinf(l.turn), dx = x - l.x, dz = z - l.z; const float lx = clampf(dx * c + dz * n, -19.1f, 19.1f), lz = clampf(-dx * n + dz * c, -15.6f, -.4f); local(l.turn, l.x, l.z, lx, lz, hx, hz); *hy = l.y + 6.4f;
}
static int lamp_at(const State *s, float x, float z) { if (high(s, x, z) < .8f || near_road(s, x, z, 6).d < .8f || quay_out(s, x, z) < 1 || (s->track.n && off_track(s, x, z, NULL) < 3)) return 0; for (int k = 0; k < s->nblocks; k++) if (within(&s->blocks[k], x, z, .6f)) return 0; return 1; }
void lay_lamps(State *s) { // where the poles along the town's streets stand: on one side, the other side where a street comes in, and joined to the nearest pole that has power already
    Town *t = &s->town; s->nlamp = 0; if (t->nhome <= 0) return;
    { const Way *a = &t->street[t->avenue].all; int e = 0; for (int i = 1; i + 1 < a->n; i++) if (hyp(a->x[i] - t->heart.x, a->z[i] - t->heart.z) < hyp(a->x[e] - t->heart.x, a->z[e] - t->heart.z)) e = i; const float dx = a->x[e + 1] - a->x[e], dz = a->z[e + 1] - a->z[e], l = fmaxf(hyp(dx, dz), .1f), off = a->hw + 1.5f; t->post = (Pt){t->heart.x - dz / l * off, t->heart.z + dx / l * off}; s->lamp[s->nlamp++] = (Lamp){t->post.x, high(s, t->post.x, t->post.z), t->post.z, atan2f(dz, dx), 0, -1}; } // the line comes in on the avenue, in the middle of town
    for (int n = 0; n < t->nstreet; n++) { const int k = n ? n <= t->avenue ? n - 1 : n : t->avenue; const Way *a = &t->way[k]; float at = 9, run = 0; int last = -1; for (int e = 0; e + 1 < a->n; e++) { const float dx = a->x[e + 1] - a->x[e], dz = a->z[e + 1] - a->z[e], l = hyp(dx, dz); if (l < .1f) continue;
        for (; at < run + l && s->nlamp < LAMPS; at += 5) { const float f = (at - run) / l, off = a->hw + 1.5f; int side = 1; float x = 0, z = 0; for (; side >= -1; side -= 2) { x = mixf(a->x[e], a->x[e + 1], f) - dz / l * off * (float)side; z = mixf(a->z[e], a->z[e + 1], f) + dx / l * off * (float)side; if (hyp(x - t->post.x, z - t->post.z) > 16 && lamp_at(s, x, z)) break; } if (side < -1) continue;
            Lamp *q = &s->lamp[s->nlamp]; *q = (Lamp){x, high(s, x, z), z, atan2f(dz, dx), 0, last}; if (last < 0) { float near = 60; for (int i = 0; i < s->nlamp; i++) { const float d = hyp(s->lamp[i].x - x, s->lamp[i].z - z); if (d < near) near = d, q->to = i; } } else if (hyp(s->lamp[last].x - x, s->lamp[last].z - z) > 75) q->to = -1; last = s->nlamp++; at += 29; } run += l; } }
    for (int i = 0; i < s->nlamp; i++) s->lamp[i].far = hyp(s->lamp[i].x - t->post.x, s->lamp[i].z - t->post.z);
}
void lay_cables(State *s) {
    lay_lamps(s);
    static float cost[POSTS][ASIDE]; static int from[POSTS][ASIDE]; static Pt at[POSTS][ASIDE]; static float hy[POSTS][ASIDE]; static int near[400]; memset(s->cable, 0, sizeof s->cable);
    for (int i = 0; i < WIRES; i++) { const Wire *w = &s->world.trade.power.wire[i]; Cable *o = &s->cable[i]; if (!w->on) continue; const Lot a = end_lot(s, w->a), b = end_lot(s, w->b); float dx = b.x - a.x, dz = b.z - a.z; const float l = hyp(dx, dz); if (l < 1) continue; dx /= l; dz /= l;
        float out = leaves(&a, dx, dz), in = l - leaves(&b, -dx, -dz); int n = 1; if (in - out > 9) n = 2 + (int)((in - out) / 43); else out = in = (out + in) / 2; if (n > POSTS - 2) n = POSTS - 2;
        int m = 0; for (int k = 0; k < s->nblocks && m < 400; k++) { const Block *q = &s->blocks[k]; const float px = q->x - a.x, pz = q->z - a.z, r = hyp(q->hw, q->hd) + 19, along = px * dx + pz * dz; if (along > -r && along < l + r && fabsf(-px * dz + pz * dx) < r) near[m++] = k; }
        for (int j = 0; j < n; j++) for (int e = 0; e < ASIDE; e++) { const float t = n == 1 ? out : mixf(out, in, (float)j / (float)(n - 1)), x = a.x + dx * t - dz * SIDE_STEP[e], z = a.z + dz * t + dx * SIDE_STEP[e]; at[j][e] = (Pt){x, z}; const float h = high(s, x, z); hy[j][e] = fmaxf(h, 0) + HANGS;
            float c = fabsf(SIDE_STEP[e]) * .5f + (h < .6f ? 60 : 0); if (near_road(s, x, z, 5).d < 1.1f || (s->track.n && off_track(s, x, z, NULL) < 3)) c += 400; if (s->world.trade.rail.on) { const Lot y = rail_lot(&s->world.trade.rail); if (off_lot(&y, x, z) < .4f) c += 400; } for (int k = 0; k < m; k++) if (within(&s->blocks[near[k]], x, z, .9f)) { c += 400; break; } for (int k = 0; k < WORKS; k++) if (s->world.play.works[k].on) { const Lot y = works_lot(&s->world.play.works[k]); if (off_lot(&y, x, z) < .4f) c += 400; } FREE_PLOTS(&s->world.play) { const Lot y = {zx, zz, zt, 0, YARD_X, YARD_Z}; if (off_lot(&y, x, z) < .4f) c += 400; }
            if (!j) { cost[j][e] = c; continue; } cost[j][e] = 1e9f;
            for (int q = 0; q < ASIDE; q++) { const float bend = SIDE_STEP[e] - SIDE_STEP[q]; float v = cost[j - 1][q] + c + bend * bend * .06f; if (v >= cost[j][e]) continue; const float ox = at[j - 1][q].x, oz = at[j - 1][q].z, span = hyp(x - ox, z - oz); for (float d = 2; d < span; d += 3) { const float f = d / span, px = mixf(ox, x, f), pz = mixf(oz, z, f); for (int k = 0; k < m; k++) if (within(&s->blocks[near[k]], px, pz, .7f)) { v += 25; break; } /* however low: a house grows taller, and the line stays where it is */ }
                if (v < cost[j][e]) cost[j][e] = v, from[j][e] = q; } }
        int e = 0; for (int q = 1; q < ASIDE; q++) if (cost[n - 1][q] < cost[n - 1][e]) e = q; o->n = n + 2; for (int j = n - 1; j >= 0; j--) { o->x[j + 1] = at[j][e].x; o->z[j + 1] = at[j][e].z; o->y[j + 1] = hy[j][e]; e = from[j][e]; }
        hook(s, w->a, o->x[1], o->z[1], &o->x[0], &o->y[0], &o->z[0]); hook(s, w->b, o->x[n], o->z[n], &o->x[n + 1], &o->y[n + 1], &o->z[n + 1]); }
}
void lay_crane(State *s) { const Yard *y = &s->town.port; const float turn = atan2f(-y->ox, y->oz); for (int e = 0; e < 4 && s->nblocks < MAX_BLOCKS; e++) { float x, z; quay_at(s, y->half * -.22f + (e & 1 ? 7.5f : -7.5f), 11 + (e & 2 ? 8 : -8), &x, &z); s->blocks[s->nblocks++] = (Block){x, z, 1.4f, 1.6f, cosf(turn), sinf(turn), y->y + 20}; } } // its four feet
void lay_zone(State *s, int road) { // the plots along a street that was just laid
    const Play *p = &s->world.play; for (int k = 0; k < ZONES; k++) if (p->zone[k].on && p->zone[k].road == road) { const Way *a = &s->town.way[s->town.nway - 1]; for (int i = 0; i < 2 * p->zone[k].rows; i++) { Lot l = {.hx = YARD_X, .hz = YARD_Z}; if (!zone_plot(&p->zone[k], i, &l.x, &l.z, &l.turn)) continue; float gx, gz, f, best = 1e9f; local(l.turn, l.x, l.z, 0, YARD_Z, &gx, &gz); for (int e = 0; e < a->n - 1; e++) { const float d = to_piece(a->x, a->z, e, gx, gz, &f); if (d < best) best = d, l.y = mixf(a->y[e], a->y[e + 1], f); } lay_yard(s, &l); } }
}
// Route longer branches through open ground. The final approach is kept
// perpendicular to the edge of the yard so the wagon enters through its gate.
void lay_branch(State *s, int k) {
    Track *t = &s->track;
    Road *path = &t->branch[k];
    path->n = 0;
    const int i = s->world.trade.rail_link[k] - 1;
    if (i < 0 || i >= t->n) return;
    const Works *w = &s->world.play.works[k];
    const float dx = t->x[i]-w->x, dz = t->z[i]-w->z;
    if (hyp(dx, dz) < 55) return;
    const float c = cosf(w->turn), sn = sinf(w->turn);
    const float x = dx*c + dz*sn, z = dz*c - dx*sn;
    const int side = fabsf(x) >= fabsf(z) ? (x > 0 ? 1 : -1) : 0;
    Order o = {.who = WORKS, .u = t->x[i], .v = t->z[i]};
    local(w->turn, w->x, w->z, side ? 32.f*side : x < 0 ? -9 : 9, side ? 6 : z < 0 ? -28 : 28, &o.x, &o.z);
    const Lot yard = rail_lot(&s->world.trade.rail);
    float m;
    if (find_way(s, &o, NULL, &yard, path, &m) != SITE_OK || path->n < 3) { path->n = 0; return; }
    for (int q = 0; q < 8; q++) {
        float ax = path->x[0], az = path->z[0];
        for (int j = 1; j+1 < path->n; j++) {
            const float bx = path->x[j], bz = path->z[j];
            path->x[j] = .5f*bx + .25f*(ax+path->x[j+1]);
            path->z[j] = .5f*bz + .25f*(az+path->z[j+1]);
            ax = bx; az = bz;
        }
    }
}

static void gates(State *s);
void lay_loops(State *s) {
    for (int k = 0; k < WORKS; k++) { Works *w = &s->world.play.works[k]; Loop *o = &s->loop[k]; memset(o, 0, sizeof *o); w->linked = w->on && on_foot(w->size); if (!w->on || w->linked || !search(s, w)) continue; // to school you walk
        w->linked = (uint8_t)lay_round(s, w, o); }
    for (int k = 0; k < WORKS; k++) if (s->world.trade.rail_link[k] && s->world.trade.rail_link[k] <= s->track.n && s->world.play.works[k].on) { s->world.play.works[k].linked = 1; lay_branch(s, k); }
    track_routes(s);
    gates(s);
}
void lay_wake(State *s) { // after loading: everything again, in the order it was built
    Play *p = &s->world.play; const Power *w = &s->world.trade.power; int craned = 0; memset(s->fresh, 0, sizeof s->fresh);
    const Rail *line = &s->world.trade.rail; s->track.n = 0; int done = 0, railed = !line->on; grow_again(s, done);
    #define RAILS() do { if (!railed && done == line->after) { railed = 1; lay_rail(s, 0); grow_again(s, ++done); } } while (0) // in its turn as well
    RAILS(); for (uint32_t i = 0; i <= p->nlaid; i++) { for (int k = 0; k < PLANTS; k++) if (w->plant[k].on && (w->plant[k].after == i || (i == p->nlaid && w->plant[k].after > i))) { lay_plant(s, k, 0); grow_again(s, ++done); RAILS(); } if (i == p->nlaid) break;
        if (p->laid[i] == CRANE_LAID) { lay_crane(s); craned = 1; } else if (p->laid[i] < 100) lay_works(s, p->laid[i]); else lay_road(s, p->laid[i] - 100), lay_zone(s, p->laid[i] - 100); grow_again(s, ++done); RAILS(); } if (!railed) lay_rail(s, 0); grow_again(s, 1 << 20);
    if (p->ship.crane && !craned) lay_crane(s); /* saved before cranes were in the list */ round_track(s); for (uint32_t j = 0; j < s->world.railway.count; j++) lay_bed(s, (int)j); lay_loops(s); lay_cables(s);
}

int lay_spots(const State *s, Pt spot[8], float road[8]) { // the places nearest to the harbour where a fish factory fits and a road reaches it, best first
    const Yard *y = &s->town.port; float len[8] = {0}; int spots = 0;
    for (int ring = 1; ring <= 14; ring++) for (int j = -ring; j <= ring; j++) for (int i = -ring; i <= ring; i += abs(j) == ring ? 1 : 2 * ring) { const float x = y->x + i * 34.f, z = y->z + j * 34.f; float turn, m; if (spots == 8 && hyp(x - y->x, z - y->z) * 1.3f - 60 > len[7]) continue; if (lay_site(s, x, z, &turn) != SITE_OK) continue; float near = 1e9f; for (int k = 0; k < spots; k++) near = fminf(near, hyp(spot[k].x - x, spot[k].z - z)); if (near < 60) continue;
        if (lay_reach(s, x, z, turn, &m) != SITE_OK) continue; const float all = m; m += .3f * hyp(x - y->x, z - y->z);
        if (spots == 8 && len[7] < m) continue; int k = spots < 8 ? spots++ : 7; while (k > 0 && len[k - 1] > m) { len[k] = len[k - 1]; spot[k] = spot[k - 1]; road[k] = road[k - 1]; k--; } len[k] = m; spot[k] = (Pt){x, z}; road[k] = all; }
    return spots;
}
int lay_farmland(const State *s, Pt spot[8], float road[8]) { // the best places for a farm: room for wheat, and not far from the port. One more field is worth 80 m of road
    const Yard *y = &s->town.port; float worth[8]; int n = 0;
    for (int ring = 2; ring <= 15; ring++) for (int j = -ring; j <= ring; j++) for (int i = -ring; i <= ring; i += abs(j) == ring ? 1 : 2 * ring) { const float x = y->x + i * 34.f, z = y->z + j * 34.f, straight = hyp(x - y->x, z - y->z) - 60; float turn, m; if (n == 8 && lay_value(PLOTS, straight) < worth[7]) continue;
        const int f = lay_fields(s, x, z); if (!f || (n == 8 && lay_value(f, straight) < worth[7]) || lay_site(s, x, z, &turn) != SITE_OK || lay_reach(s, x, z, turn, &m) != SITE_OK) continue; const float v = lay_value(f, m);
        int near = -1; for (int k = 0; k < n && near < 0; k++) if (hyp(spot[k].x - x, spot[k].z - z) < 60) near = k; if (near >= 0) { if (worth[near] >= v) continue; for (int k = near; k < n - 1; k++) spot[k] = spot[k + 1], road[k] = road[k + 1], worth[k] = worth[k + 1]; n--; }
        if (n == 8 && worth[7] >= v) continue; int k = n < 8 ? n++ : 7; while (k > 0 && worth[k - 1] < v) { spot[k] = spot[k - 1]; road[k] = road[k - 1]; worth[k] = worth[k - 1]; k--; } spot[k] = (Pt){x, z}; road[k] = m; worth[k] = v; }
    return n;
}

// ---- the railway ----
void rail_point(const Track *t, float at, float *x, float *y, float *z) { const float q = clampf(at / 2, 0, (float)t->n - 1.001f); const int i = (int)q; const float f = q - (float)i; *x = mixf(t->x[i], t->x[i + 1], f); *y = mixf(t->y[i], t->y[i + 1], f); *z = mixf(t->z[i], t->z[i + 1], f); }
int lay_station(const State *s, float x, float z, float *turn) { // along the street your buildings look at, and never before a gate
    if (s->world.trade.rail.on) return SITE_TAKEN; const Near r = near_road(s, x, z, 60); const Works *by = NULL; float best = 200; for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; if (w->on && hyp(w->x - x, w->z - z) < best) best = hyp(w->x - x, w->z - z), by = w; }
    *turn = by ? by->turn : r.way >= 0 ? atan2f(r.dz, r.dx) : 0; const Block a = {x, z, STATION_X, STATION_Z, cosf(*turn), sinf(*turn), 0};
    for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; if (!w->on) continue; Block gate = {0, 0, 9, 14, cosf(w->turn), sinf(w->turn), 0}; local(w->turn, w->x, w->z, 0, YARD_Z + 14, &gate.x, &gate.z); if (meets(&a, &gate)) return SITE_ROAD; }
    for (int k = 0; k < PLANTS; k++) if (s->world.trade.power.plant[k].on) { const Lot l = plant_lot(&s->world.trade.power.plant[k]); const Block b = lot_block(&l, 1); if (meets(&a, &b)) return SITE_TAKEN; }
    return fits(s, x, z, *turn, STATION_X, STATION_Z);
}
static int clear_way(const State *s, const float *x, const float *z, int from, int to, float more) { // could rails lie here?
    const Play *p = &s->world.play; for (int i = from; i < to; i++) { if (high(s, x[i], z[i]) < .5f) return 0; for (int k = 0; k < s->nblocks; k++) if (within(&s->blocks[k], x[i], z[i], more)) return 0;
        for (int k = 0; k < WORKS; k++) if (p->works[k].on) { const Lot l = works_lot(&p->works[k]); if (off_lot(&l, x[i], z[i]) < more) return 0; } FREE_PLOTS(p) { const Lot l = {zx, zz, zt, 0, YARD_X, YARD_Z}; if (off_lot(&l, x[i], z[i]) < more) return 0; } } return 1;
}
int lay_track(const State *s, float x, float z, float turn, Rail *out, float *metres) { // from the empty half of the quay to a station here, into whichever end is nearer
    static const float LANE[6] = {34, 26, 44, 51, -34, -46}; static Road r; static float px[ROADP * 2], pz[ROADP * 2], qx[ROADP * 2], qz[ROADP * 2]; const Yard *y = &s->town.port; const Lot lot = {x, z, turn, 0, STATION_X, STATION_Z}; int why = SITE_TAKEN; *metres = 1e9f; out->n = 0; if (y->half <= 0) return SITE_FAR;
    // A clear quay can still lead into a dead end beyond the docks.
    for (int l = 0; l < 6 && !out->n; l++) {
        const float lane = LANE[l]; int n = 0; for (float b = 33; b <= y->deep + 10; b += 4) quay_at(s, LANE[l], b, &px[n], &pz[n]), n++; if (!clear_way(s, px, pz, 0, n, 2.4f)) continue;
        for (int way = 0; way < 6; way++) { static const float RUN[3] = {42, 26, 14}; const int e = way & 1 ? 1 : -1; const float run = RUN[way / 2]; if (way > 1 && !(way & 1) && out->n) break; int n = 0; for (float b = 33; b <= y->deep + run - 6; b += 4) quay_at(s, lane, b, &px[n], &pz[n]), n++; const int first = n; float ex, ez; local(turn, x, z, (float)e * (STATION_X + run), RAIL_Z, &ex, &ez); float m; const Order o = {.what = DO_ROAD, .who = WORKS, .x = ex, .z = ez, .u = px[n - 1], .v = pz[n - 1]};
            const int w = find_way(s, &o, NULL, &lot, &r, &m); if (w != SITE_OK) { if (out->n == 0) why = w; continue; } if (hyp(r.x[r.n - 1] - ex, r.z[r.n - 1] - ez) > 9) continue;
            for (int i = 1; i < r.n - 1; i++) px[n] = r.x[i], pz[n++] = r.z[i]; const int last = n; for (float a = STATION_X + run; a >= -STATION_X + 2; a -= 4) local(turn, x, z, (float)e * a, RAIL_Z, &px[n], &pz[n]), n++; if (n > ROADP) { why = SITE_FAR; continue; }
            // The rounder the better, as long as it stays clear of everything.
            const int slack = (int)(run / 4) - 2; if (first - slack < 4 || !clear_way(s, px, pz, 4, first, 2.1f)) continue; for (int rounds = 640; rounds >= 10; rounds /= 2) { memcpy(qx, px, sizeof px); memcpy(qz, pz, sizeof pz); for (int q = 0; q < rounds; q++) { float ox = qx[first - slack - 1], oz = qz[first - slack - 1]; for (int i = first - slack; i < last + slack; i++) { const float tx = qx[i], tz = qz[i]; qx[i] = .5f * tx + .25f * (ox + qx[i + 1]); qz[i] = .5f * tz + .25f * (oz + qz[i + 1]); ox = tx; oz = tz; } }
                float bend = 0; m = 0; for (int i = 1; i < n; i++) { m += hyp(qx[i] - qx[i - 1], qz[i] - qz[i - 1]); if (i + 1 < n) { const float a = qx[i] - qx[i - 1], b = qz[i] - qz[i - 1], c = qx[i + 1] - qx[i], d = qz[i + 1] - qz[i]; bend = fmaxf(bend, fabsf(atan2f(a * d - b * c, a * c + b * d)) / fmaxf(hyp(c, d), 1)); } }
                if (bend > .055f || !clear_way(s, qx, qz, first - slack, last + slack, 2.1f)) continue; if (m < 2 * TRAIN_LONG + 30 || m > 2 * TRACKP - 8) { why = SITE_FAR; break; }
                if (m < *metres) { *metres = m; why = SITE_OK; out->n = (uint32_t)n; memcpy(out->px, qx, (size_t)n * sizeof *qx); memcpy(out->pz, qz, (size_t)n * sizeof *qz); } break; } }
    }
    out->x = x; out->z = z; out->turn = turn; return out->n ? SITE_OK : why;
}
int lay_schools(const State *s, Pt spot[8], float road[8]) { // room for a school as close to the middle of town as it gets
    const Pt c = s->town.heart; float len[8] = {0}; int n = 0; for (int ring = 0; ring <= 26; ring++) { if (n == 8 && (float)ring * 20 > len[7]) break; for (int j = -ring; j <= ring; j++) for (int i = -ring; i <= ring; i += abs(j) == ring || !ring ? 1 : 2 * ring) { const float x = c.x + (float)i * 20, z = c.z + (float)j * 20, m = hyp(x - c.x, z - c.z); float turn; if ((n == 8 && m >= len[7]) || lay_site(s, x, z, &turn) != SITE_OK || zone_at(&s->world.play, x, z, NULL)) continue; int close = 0; for (int k = 0; k < n; k++) close |= hyp(spot[k].x - x, spot[k].z - z) < 55; if (close) continue;
        int k = n < 8 ? n++ : 7; while (k > 0 && len[k - 1] > m) { len[k] = len[k - 1]; spot[k] = spot[k - 1]; k--; } len[k] = m; spot[k] = (Pt){x, z}; } } for (int k = 0; k < n; k++) road[k] = 0; return n;
}
int lay_stations(const State *s, Pt *spot, float *metres, int most) { // the best places for the station: close to as many buildings as it can be
    const Play *p = &s->world.play; const Yard *y = &s->town.port; enum { TRY = 24 }; Pt at[TRY]; float worth[TRY]; int n = 0, got = 0; static Rail r; if (s->world.trade.rail.on) return 0;
    // Cover the full service radius. Keep distant single factories eligible.
    for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (!w->on || !w->linked || on_foot(w->size)) continue; for (int j = -7; j <= 7; j++) for (int i = -6; i <= 6; i++) { float x, z, turn; local(w->turn, w->x, w->z, (float)i * 28, (float)j * 21, &x, &z); const float off = hyp(x - y->x, z - y->z); if (off < 150) continue; float v = -off * .0005f; for (int q = 0; q < WORKS; q++) { const Works *o = &p->works[q]; const float d = hyp(o->x - x, o->z - z); if (o->on && o->linked && !on_foot(o->size) && d < RAIL_NEAR - 4) v += 1 - d / RAIL_NEAR * .25f; }
        if (v <= 0 || (n == TRY && v <= worth[TRY - 1]) || lay_station(s, x, z, &turn) != SITE_OK) continue; int near = -1; for (int q = 0; q < n && near < 0; q++) if (hyp(at[q].x - x, at[q].z - z) < 45) near = q; if (near >= 0) { if (worth[near] >= v) continue; for (int q = near; q < n - 1; q++) at[q] = at[q + 1], worth[q] = worth[q + 1]; n--; }
        int q = n < TRY ? n++ : TRY - 1; while (q > 0 && worth[q - 1] < v) at[q] = at[q - 1], worth[q] = worth[q - 1], q--; at[q] = (Pt){x, z}; worth[q] = v; } }
    for (int i = 0; i < n && got < most; i++) { float turn, m; if (lay_station(s, at[i].x, at[i].z, &turn) == SITE_OK && lay_track(s, at[i].x, at[i].z, turn, &r, &m) == SITE_OK) spot[got] = at[i], metres[got++] = m; } return got;
}
void lay_rail(State *s, int new) { // the yard of the station, the bed of the track, and the rails every 2 m
    Rail *r = &s->world.trade.rail; Track *t = &s->track; t->n = 0; Lot l = rail_lot(r); if (new) { float y = 0; for (int e = 0; e < 25; e++) { float px, pz; local(l.turn, l.x, l.z, (float)(e % 5 - 2) / 2 * l.hx, (float)(e / 5 - 2) / 2 * l.hz, &px, &pz); y += high(s, px, pz) / 25; } r->y = l.y = fmaxf(y, 1.9f); }
    lay_yard(s, &l); float bx, bz; local(l.turn, l.x, l.z, 0, 4.4f, &bx, &bz); if (s->nblocks < MAX_BLOCKS) s->blocks[s->nblocks++] = (Block){bx, bz, 11, 2.6f, cosf(l.turn), sinf(l.turn), l.y + 6.5f};
    static Way a; memset(&a, 0, sizeof a); a.hw = 1.9f; a.n = (int)r->n; uint8_t pin[WAYP] = {0}; for (int i = 0; i < a.n; i++) { a.x[i] = r->px[i]; a.z[i] = r->pz[i]; a.y[i] = fmaxf(high(s, a.x[i], a.z[i]), 1.5f); if (quay_out(s, a.x[i], a.z[i]) < 1) a.y[i] = s->town.port.y, pin[i] = 2; else if (off_lot(&l, a.x[i], a.z[i]) < 1) a.y[i] = l.y, pin[i] = 2; else { const Near q = near_road(s, a.x[i], a.z[i], 1); if (q.way >= 0) a.y[i] = q.y, pin[i] = 1; } }
    #define EASE(i, j) do { const float most = .055f * hyp(a.x[i] - a.x[j], a.z[i] - a.z[j]); a.y[i] = clampf(a.y[i], a.y[j] - most, a.y[j] + most); } while (0)
    for (int q = 0; q < 3; q++) { for (int i = 1; i < a.n; i++) if (pin[i] != 2) EASE(i, i - 1); for (int i = a.n - 2; i >= 0; i--) if (pin[i] != 2) EASE(i, i + 1); } // no train climbs a step: next to the port a crossing gives way a little
    level(s, &a, pin, 160, 0); float left = 0; int n = 0; t->len = 0; for (int i = 0; i + 1 < a.n; i++) { const float d = hyp(a.x[i + 1] - a.x[i], a.z[i + 1] - a.z[i]); float q = left; for (; q < d && n < TRACKP; q += 2) { const float f = q / d; t->x[n] = mixf(a.x[i], a.x[i + 1], f); t->y[n] = mixf(a.y[i], a.y[i + 1], f); t->z[n++] = mixf(a.z[i], a.z[i + 1], f); } left = q - d; } t->n = n; t->len = 2 * (float)(n - 1);
}
static void gates(State *s) { // where roads cross the track, and at which metre of their round the lorries get there
    Track *t = &s->track; t->ngate = t->ncross = 0; if (!t->n) return; enum { C = 4, N = (int)WORLD / C }; static int16_t at[N * N]; memset(at, 0, sizeof at);
    #define CELL_OF(x, z) ((int)clampf(((z) + WORLD / 2) / C, 1, N - 2) * N + (int)clampf(((x) + WORLD / 2) / C, 1, N - 2))
    for (int i = 0; i < t->n; i++) { const int q = CELL_OF(t->x[i], t->z[i]); for (int j = -1; j <= 1; j++) for (int e = -1; e <= 1; e++) if (!at[q + j * N + e]) at[q + j * N + e] = (int16_t)(i + 1); }
    #define MEETS(X, Z) ({ int m_ = -1; const int q_ = at[CELL_OF(X, Z)]; if (q_) { float b_ = 1.5f; for (int e_ = q_ - 5; e_ < q_ + 5; e_++) if (e_ >= 0 && e_ < t->n && hyp(t->x[e_] - (X), t->z[e_] - (Z)) < b_) b_ = hyp(t->x[e_] - (X), t->z[e_] - (Z)), m_ = e_; } m_; })
    for (int k = 0; k < WORKS; k++) { const Loop *o = &s->loop[k]; float last = -99; for (int i = 0; i < o->n && t->ngate < GATES; i++) { const int m = MEETS(o->x[i], o->z[i]); if (m < 0 || 2 * (float)i - last < 14) continue; last = 2 * (float)i; t->gate[t->ngate].works = k; t->gate[t->ngate].at = last; t->gate[t->ngate++].s = 2 * (float)m; } }
    for (int k = 0; k < s->town.nway; k++) { const Way *a = &s->town.way[k]; for (int e = 0; e + 1 < a->n; e++) { const float d = hyp(a->x[e + 1] - a->x[e], a->z[e + 1] - a->z[e]); for (float q = 0; q < d; q += 1) { const float x = mixf(a->x[e], a->x[e + 1], q / d), z = mixf(a->z[e], a->z[e + 1], q / d); const int m = MEETS(x, z); if (m < 1 || m + 1 >= t->n || t->ncross >= 24) continue; int seen = 0; for (int i = 0; i < t->ncross; i++) seen |= fabsf(t->cross[i].s - 2 * (float)m) < 9; if (seen) continue; t->cross[t->ncross].x = t->x[m]; t->cross[t->ncross].y = t->y[m]; t->cross[t->ncross].z = t->z[m]; t->cross[t->ncross].turn = atan2f(t->z[m + 1] - t->z[m - 1], t->x[m + 1] - t->x[m - 1]); t->cross[t->ncross++].s = 2 * (float)m; } } }
}

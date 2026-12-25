// The town. In this order: streets that follow the beach, the port, the mine and its road; then the land under them
// is levelled, the road map is painted, and buildings, boats and people's things fill what is left.
#include "world.h"
#include "home.h"
#include "noise.h"
#include "models.h"
#include <dispatch/dispatch.h>
#include <stdlib.h>
#include <string.h>

enum { MID = 72, LINE = 2 * MID + 1, ROWS = 6, SIDE = 15 }; // the shore is sampled every 4 m, MID each way; a side street every SIDE samples
#define STEP 4.0f
#define PAVED 2.4f // width of a pavement
static const float ROW_AT[2][ROWS] = {{30, 82, 134, 184, 1e4f, 1e4f}, {30, 104, 178, 250, 324, 398}}; // on Zanzibar further apart, with alleys between them: streets along the shore: metres from the waterline
static const int REACH[2][ROWS] = {{64, 47, 37, 27, 0, 0}, {64, 62, 62, 62, 62, 62}};   // how far each may go, in samples

typedef struct { State *s; Make *w; Town *t; uint32_t kind, sd; Pt line[LINE], in[LINE]; int lo[ROWS], hi[ROWS], rows, side; uint32_t paint; float beach; int out; } Plan; // out: the first road that leaves town, or 0 // side: 1 when the port is towards higher samples. beach: from deep water to the waterline. paint: the colour of the last house, so that neighbours differ

#define ROW ROW_AT[p->kind == LAND_ZANZIBAR]
static float field(const float *f, float x, float z) {
    float u, v; const int i = cell_at(x, &u); f += cell_at(z, &v) * GRID + i;
    return mixf(mixf(f[0], f[1], u), mixf(f[GRID], f[GRID + 1], u), v);
}
static float high(const Plan *p, float x, float z) { return field(&p->s->h[0][0], x, z); }
static float steep(const Plan *p, float x, float z, float r) { return hyp(high(p, x + r, z) - high(p, x - r, z), high(p, x, z + r) - high(p, x, z - r)) / (2 * r); }
static Pt spot(const Plan *p, float i, float v) { // sample i along the shore, v metres from the waterline
    i = clampf(i, 0, LINE - 1.001f); int k = (int)i; float f = i - k; Pt a = p->line[k], b = p->line[k + 1], n = p->in[k], m = p->in[k + 1]; v -= ROW[0];
    const Pt q = {mixf(a.x, b.x, f) + mixf(n.x, m.x, f) * v, mixf(a.z, b.z, f) + mixf(n.z, m.z, f) * v}; const float w = p->kind == LAND_ZANZIBAR ? ramp(20, ROW[1] - ROW[0], v) : 0; if (w <= 0) return q;
    const Pt o = p->line[MID], u = p->in[MID]; const float along = (i - MID) * STEP; return (Pt){mixf(q.x, o.x + u.x * v - u.z * along, w), mixf(q.z, o.z + u.z * v + u.x * along, w)}; // behind the front the streets run straight: along a bent shore they would squeeze together
}
#define NODES(cx, cz, r) for (int j = (int)fmaxf(ceilf(((cz) - (r) + WORLD / 2) / CELL), 0); j <= (int)fminf(((cz) + (r) + WORLD / 2) / CELL, GRID - 1); j++) for (int i = (int)fmaxf(ceilf(((cx) - (r) + WORLD / 2) / CELL), 0); i <= (int)fminf(((cx) + (r) + WORLD / 2) / CELL, GRID - 1); i++) // land corners near a spot

// ---- streets ----
static void shoreline(Plan *p) { // a smooth line that stays ROW[0] metres from the waterline
    const Site *t = &p->s->site; const float *sea = p->w->sea, off = ROW[0] + p->beach;
    for (int side = -1; side <= 1; side += 2) {
        Pt a = {t->harbour[0] + t->inland[0] * off, t->harbour[1] + t->inland[1] * off}; float tx = -t->inland[1] * side, tz = t->inland[0] * side;
        for (int k = 0; k <= MID; k++) { if (k) { a.x += tx * STEP; a.z += tz * STEP; }
            for (int e = 0; e < 3; e++) { float gx = field(sea, a.x + 6, a.z) - field(sea, a.x - 6, a.z), gz = field(sea, a.x, a.z + 6) - field(sea, a.x, a.z - 6), l = hyp(gx, gz) + 1e-3f, m = clampf(off - field(sea, a.x, a.z), -3, 3); gx /= l; gz /= l; a.x += gx * m; a.z += gz * m;
                if (e == 2 && k) { tx = .7f * tx - .3f * gz * side; tz = .7f * tz + .3f * gx * side; l = hyp(tx, tz) + 1e-3f; tx /= l; tz /= l; } }
            p->line[MID + side * k] = a; }
    }
    Pt b[LINE]; for (int n = 0; n < 150; n++) { memcpy(b, p->line, sizeof b); for (int i = 1; i < LINE - 1; i++) { p->line[i].x = .5f * b[i].x + .25f * (b[i - 1].x + b[i + 1].x); p->line[i].z = .5f * b[i].z + .25f * (b[i - 1].z + b[i + 1].z); } }
    for (int i = 0; i < LINE; i++) { Pt q = p->line[i > 0 ? i - 1 : 0], r = p->line[i < LINE - 1 ? i + 1 : i]; float x = r.x - q.x, z = r.z - q.z, l = hyp(x, z) + 1e-3f; p->in[i] = (Pt){z / l, -x / l}; }
}
static void measure_beach(Plan *p) { // how wide the shallows are, in the middle of the bay
    float d[33]; int n = 0; p->beach = 0; shoreline(p); for (int i = 0; i < 33; i++) { float v = 0; while (v < 90) { Pt q = spot(p, MID - 32 + i * 2, v); if (high(p, q.x, q.z) > 0) break; v += 2; } int k = n++; while (k && d[k - 1] > v) { d[k] = d[k - 1]; k--; } d[k] = v; }
    p->beach = clampf(d[16], 0, 70); shoreline(p);
}
enum { GOOD, WET, BAD };
static int land_for(const Plan *p, int i, float v) {
    Pt q = spot(p, i, v), a = spot(p, i - 1, v), b = spot(p, i + 1, v); float h = high(p, q.x, q.z); if (hyp(a.x - b.x, a.z - b.z) < STEP) return BAD; if (h < 1.1f) return WET; // the first test: streets on the inside of a bend get too tight
    return h < 70 && steep(p, q.x, q.z, 8) < .34f && field(p->w->sea, q.x, q.z) > 9 + p->beach ? GOOD : BAD;
}
static int run(const Plan *p, int k, int dir) { // how far row k can go this way. It may cross a river.
    int i = MID; const int stop = MID + dir * (p->kind == LAND_ZANZIBAR && k && dir == p->side ? 30 : REACH[p->kind == LAND_ZANZIBAR][k]); // the land behind the port is for fields
    while (i != stop) {
        int g = land_for(p, i + dir, ROW[k]); if (g == GOOD) { i += dir; continue; } if (g == BAD) break;
        int j = i + dir, n = 0, room = 0; while (j != stop && n < 15 && land_for(p, j, ROW[k]) == WET) { j += dir; n++; } while (room < 9 && j + dir * room != stop && land_for(p, j + dir * room, ROW[k]) == GOOD) room++;
        if (room < 9) break; i = j;
    }
    return i;
}
static Way *way(Plan *p, int kind, float hw) { if (p->t->nway >= WAYS) return NULL; Way *a = &p->t->way[p->t->nway++]; memset(a, 0, sizeof *a); a->kind = kind; a->hw = hw; return a; }
static void go(Way *a, Pt q) { if (a->n < WAYP) { a->x[a->n] = q.x; a->z[a->n++] = q.z; } }
static void meet(Plan *p, Pt q, float r) { if (p->t->ncross < 96) p->t->cross[p->t->ncross++] = (Cross){q.x, q.z, r}; }
static void streets(Plan *p) {
    for (p->rows = 0; p->rows < (p->kind == LAND_ZANZIBAR ? ROWS : 4); p->rows++) { int k = p->rows; if (k && land_for(p, MID, ROW[k]) != GOOD) break; p->lo[k] = run(p, k, -1); p->hi[k] = run(p, k, 1); if (k && p->hi[k] - p->lo[k] < 2 * SIDE - 4) break; }
    for (int k = 0; k < p->rows; k++) { Way *a = way(p, STREET, k ? 3.7f : 4.5f); for (int i = p->lo[k]; i <= p->hi[k]; i++) go(a, spot(p, i, ROW[k])); }
    for (int j = -4; j <= 4; j++) { // side streets; the avenue in the middle stops at the president's house
        int i = MID + j * (p->kind == LAND_ZANZIBAR ? 12 : SIDE), last = 0; while (last + 1 < p->rows && i > p->lo[last + 1] - 2 && i < p->hi[last + 1] + 2 && (j || !last)) { int ok = 1; for (float v = ROW[last]; v <= ROW[last + 1]; v += 6) ok &= land_for(p, i, v) == GOOD; if (!ok) break; last++; }
        if (p->kind == LAND_ZANZIBAR && j != p->side && j > -2 && j < 2) continue; // the palace and the fort stand there
        if (!last || i < p->lo[0] || i > p->hi[0]) continue;
        Way *a = way(p, STREET, j ? 3.5f : 5.4f); if (!a) break; if (j == p->side) p->t->avenue = p->t->nway - 1; for (float v = ROW[0]; v < ROW[last] + 1; v += (ROW[1] - ROW[0]) / 13) go(a, spot(p, i, v)); if (p->kind == LAND_ZANZIBAR) go(a, spot(p, i, ROW[last])); for (int k = 0; k <= last; k++) meet(p, spot(p, i, ROW[k]), j ? 5.2f : 6.6f);
    }
}

// ---- port and mine ----
static float yard_o(const Yard *y, float x, float z) { return -((x - y->x) * y->ox + (z - y->z) * y->oz); } // metres behind the front edge
static float yard_a(const Yard *y, float x, float z) { return (x - y->x) * y->ax + (z - y->z) * y->az; }
static Pt yard_at(const Yard *y, float a, float back) { return (Pt){y->x + y->ax * a - y->ox * back, y->z + y->az * a - y->oz * back}; }
static float yard_out(const Yard *y, float x, float z) { float a = fabsf(yard_a(y, x, z)) - y->half, o = yard_o(y, x, z), b = fmaxf(-o, o - y->deep); return a > 0 && b > 0 ? hyp(a, b) : fmaxf(a, b); } // metres outside, below 0 inside
static void plan_port(Plan *p) { // a straight quay where the water in front is open, reaching out from the beach
    const float HALF = p->kind == LAND_CHAIN || p->kind == LAND_ZANZIBAR ? 58 : 76; float best = 1e9f;
    for (int turn = 0; turn < 2 && best > 1e8f; turn++) { int side = turn ? -p->side : p->side; const int w = (int)(HALF / STEP);
        for (int c = 24 + w / 2; c <= MID - w; c++) {
            int m = MID + side * c; Pt a = p->line[m - w], b = p->line[m + w]; float x = b.x - a.x, z = b.z - a.z, l = hyp(x, z); if (l < HALF * 1.6f) continue; x /= l; z /= l; Yard y = {.x = (a.x + b.x) / 2, .z = (a.z + b.z) / 2, .ax = x, .az = z, .ox = -z, .oz = x, .y = 2.7f, .half = HALF};
            float f = 67, up = 0; for (; f < 112; f += 2) { int ok = 1; for (float t = -HALF - 6; t <= HALF + 6 && ok; t += 6) { Pt q = yard_at(&y, t, -f); ok = high(p, q.x, q.z) < -.7f; } if (ok) break; }
            for (float t = -HALF; t <= HALF; t += 8) for (float o = 4; o < f; o += 8) { Pt q = yard_at(&y, t, -o); up += fmaxf(high(p, q.x, q.z) - 4, 0); }
            float cost = f + up * .5f + fabsf(c - 42.f) * .7f + (f >= 112 ? 1e9f : 0); if (cost < best) { best = cost; p->side = side; y.x += y.ox * f; y.z += y.oz * f; y.deep = f - 9; p->t->port = y; }
        } }
    if (best > 1e8f) { p->t->port = (Yard){0}; return; }
    Yard *y = &p->t->port; for (int k = 0; k < (HALF > 60 ? 2 : 1); k++) { // the ways in from the shore road, between the sheds
        Pt a = yard_at(y, HALF > 60 ? (k ? 8.7f : -29.9f) : -8.1f, y->deep - 5), b = a; float d = 1e9f; for (int i = p->lo[0]; i <= p->hi[0]; i++) { Pt q = p->line[i]; float e = hyp(q.x - a.x, q.z - a.z); if (e < d) { d = e; b = q; } } if (d > 60) continue;
        Way *q = way(p, ROAD, 3.6f); if (!q) return; for (int i = 0; i <= 8; i++) go(q, (Pt){mixf(b.x, a.x, i / 8.f), mixf(b.z, a.z, i / 8.f)}); meet(p, b, 5.4f); }
}
static void plan_mine(Plan *p) { // flat ground at the foot of a cliff, not too close
    if (p->kind == LAND_ZANZIBAR) return; // nothing to dig for
    const Site *t = &p->s->site; Pt c = spot(p, MID, 90); float best = -1e9f; Yard y = {.y = 0, .half = 34, .deep = 44};
    const int O = land_from(p->kind); for (int j = O + 8; j < GRID - O - 8; j += 3) for (int i = O + 8; i < GRID - O - 8; i += 3) {
        float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2, d = hyp(x - c.x, z - c.z), h = p->s->h[j][i]; if (d < 215 || d > 640 || h < 3 || h > 60 || p->w->shore[j * GRID + i] < 40) continue;
        float fl = steep(p, x, z, 18); if (fl > .30f || steep(p, x, z, 7) > .4f) continue; float up = 0, ux = 0, uz = 0; for (int q = 0; q < 16; q++) { float a = q * .3927f, r = fmaxf(high(p, x + cosf(a) * 44, z + sinf(a) * 44), high(p, x + cosf(a) * 58, z + sinf(a) * 58)) - h; if (r > up) { up = r; ux = cosf(a); uz = sinf(a); } }
        float back = ((x - c.x) * t->inland[0] + (z - c.z) * t->inland[1]) / d, v = 1.7f * ramp(4, 30, up) - 2.2f * fl - d / 380 + .5f * back + .1f * rnd(i - O, j - O, p->sd + 3); if (v > best) { best = v; if (up < 3) { ux = (x - c.x) / d; uz = (z - c.z) / d; } y.x = x - ux * 20; y.z = z - uz * 20; y.ox = -ux; y.oz = -uz; y.ax = -uz; y.az = ux; y.y = h; }
    }
    if (best > -1e8f) p->t->mine = y;
}

enum { CELLS = (int)WORLD / 8 }; // the road to the mine is searched on squares of 8 m
typedef struct { float cost; int at; } Step;
static void push(Step *h, int *n, Step s) { int i = (*n)++; while (i && h[(i - 1) / 2].cost > s.cost) { h[i] = h[(i - 1) / 2]; i = (i - 1) / 2; } h[i] = s; }
static Step pop(Step *h, int *n) { Step o = h[0], s = h[--*n]; int i = 0; for (;;) { int c = 2 * i + 1; if (c >= *n) break; if (c + 1 < *n && h[c + 1].cost < h[c].cost) c++; if (h[c].cost >= s.cost) break; h[i] = h[c]; i = c; } h[i] = s; return o; }
static int joins(const Plan *p, int k) { return p->t->way[k].kind == STREET || (p->out && k >= p->out); }
static void road_from(Plan *p, Pt e, const Yard *y) { // the cheapest way from a place, or from a yard's gate, to the streets
    const int N = CELLS * CELLS; float *cost = malloc(sizeof *cost * (size_t)N); int *from = malloc(sizeof *from * (size_t)N), n = 0, hit = -1; uint8_t *goal = calloc((size_t)N, 1); Step *h = malloc(sizeof *h * (size_t)N * 8);
    #define SQ(x) (int)clampf(((x) + WORLD / 2) / 8, 0, CELLS - 1)
    for (int i = 0; i < N; i++) cost[i] = 1e9f; for (int k = 0; k < p->t->nway; k++) { const Way *a = &p->t->way[k]; if (joins(p, k)) for (int i = 0; i < a->n; i++) goal[SQ(a->z[i]) * CELLS + SQ(a->x[i])] = 1; }
    int s0 = SQ(e.z) * CELLS + SQ(e.x); cost[s0] = 0; from[s0] = -1; push(h, &n, (Step){0, s0});
    while (n) { Step q = pop(h, &n); if (q.cost > cost[q.at]) continue; if (goal[q.at]) { hit = q.at; break; } int i = q.at % CELLS, j = q.at / CELLS; float x = i * 8 + 4 - WORLD / 2, z = j * 8 + 4 - WORLD / 2, a = high(p, x, z);
        for (int k = 0; k < 16; k++) { static const int8_t D[16][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}, {2, 1}, {1, 2}, {-1, 2}, {-2, 1}, {-2, -1}, {-1, -2}, {1, -2}, {2, -1}}; int u = i + D[k][0], v = j + D[k][1]; if (u < 1 || v < 1 || u >= CELLS - 1 || v >= CELLS - 1) continue;
            float X = u * 8 + 4 - WORLD / 2, Z = v * 8 + 4 - WORLD / 2, b = high(p, X, Z), l = hyp(X - x, Z - z), g = fabsf(b - a) / l; if (b < -4 || (y && yard_out(y, X, Z) < 5)) continue; float c = q.cost + l * (1 + 9 * g + 60 * g * g + 2.5f * steep(p, X, Z, 7)) + (b < 1.2f ? 60 : 0) + (p->t->port.half > 0 && yard_out(&p->t->port, X, Z) < 10 ? 400 : 0);
            int o = v * CELLS + u; if (c < cost[o] && n < N * 8 - 1) { cost[o] = c; from[o] = q.at; push(h, &n, (Step){c, o}); } } }
    if (hit >= 0) {
        static Pt q[CELLS * 4], b[CELLS * 4]; int m = 0; for (int i = hit; i >= 0 && m < CELLS * 4 - 2; i = from[i]) q[m++] = (Pt){(i % CELLS) * 8 + 4 - WORLD / 2, (i / CELLS) * 8 + 4 - WORLD / 2};
        Pt first = q[0]; float d = 1e9f; for (int k = 0; k < p->t->nway; k++) { const Way *a = &p->t->way[k]; if (joins(p, k)) for (int i = 0; i < a->n; i++) { float f = hyp(a->x[i] - q[0].x, a->z[i] - q[0].z); if (f < d) { d = f; first = (Pt){a->x[i], a->z[i]}; } } } q[0] = first; q[m++] = e;
        for (int k = 0; k < 14; k++) { memcpy(b, q, sizeof(Pt) * (size_t)m); for (int i = 1; i < m - 1; i++) { q[i].x = .4f * b[i].x + .3f * (b[i - 1].x + b[i + 1].x); q[i].z = .4f * b[i].z + .3f * (b[i - 1].z + b[i + 1].z); } }
        float len = 0; for (int i = 1; i < m; i++) len += hyp(q[i].x - q[i - 1].x, q[i].z - q[i - 1].z); const int parts = (int)fminf(len / 4, WAYP - 3); Way *a = way(p, ROAD, 3.4f); if (a) { float at = 0, next = 0; for (int i = 1; i < m; i++) { float l = hyp(q[i].x - q[i - 1].x, q[i].z - q[i - 1].z); while (next <= at + l && a->n <= parts) { float f = (next - at) / fmaxf(l, 1e-3f); go(a, (Pt){mixf(q[i - 1].x, q[i].x, f), mixf(q[i - 1].z, q[i].z, f)}); next += len / parts; } at += l; } if (y) go(a, yard_at(y, 0, 6)); meet(p, first, 5.6f); }
    }
    #undef SQ
    free(cost); free(from); free(goal); free(h);
}

static void mine_road(Plan *p) { const Yard *y = &p->t->mine; if (y->half > 0) road_from(p, yard_at(y, 0, -4), y); }

// ---- levelling ----
static void profile(Plan *p, Way *a) { // the road's own height, and where it needs a bridge
    const Yard *const port = &p->t->port, *const mine = &p->t->mine; const int last = a->n - 1; if (last < 1) return;
    if (a->kind == ROAD && port->half > 0 && yard_out(port, a->x[last], a->z[last]) < 0) { // down to the quay in one slope, whatever stood there before the port
        const Way *shore = &p->t->way[0]; float near = 1e9f, from = 3; for (int e = 0; e < shore->n; e++) { float d = hyp(shore->x[e] - a->x[0], shore->z[e] - a->z[0]); if (d < near) near = d, from = shore->y[e]; }
        for (int i = 0; i <= last; i++) a->y[i] = mixf(from, port->y, ramp(0, last - 1.5f, (float)i)); return; }
    float raw[WAYP]; int hold[WAYP]; for (int i = 0; i < a->n; i++) { raw[i] = high(p, a->x[i], a->z[i]); hold[i] = a->kind == ROAD && mine->half > 0 && yard_out(mine, a->x[i], a->z[i]) < 0; if (hold[i]) raw[i] = mine->y; }
    for (int i = 0; i < a->n; i++) if (raw[i] < 1.2f) { int k = i; while (k < a->n && raw[k] < 1.2f) k++; int u = i - 1, v = k; float low = 9; for (int e = i; e < k; e++) low = fminf(low, raw[e]); if (low > -.7f && u >= 0 && v < a->n) { for (int e = i; e < k; e++) raw[e] = 1.6f; i = k - 1; continue; } // only damp: fill it up
        if (u < 0 || v >= a->n) { if (u < 0) { memmove(a->x, a->x + v, sizeof(float) * (size_t)(a->n - v)); memmove(a->z, a->z + v, sizeof(float) * (size_t)(a->n - v)); memmove(raw, raw + v, sizeof(float) * (size_t)(a->n - v)); memmove(hold, hold + v, sizeof(int) * (size_t)(a->n - v)); a->n -= v; i = -1; } else a->n = i; continue; }
        u = u > 0 ? u - 1 : u; v = v < a->n - 1 ? v + 1 : v; float y = fmaxf(3.6f, fmaxf(raw[u], raw[v])); for (int e = u; e <= v; e++) { float f = (float)(e - u) / (v - u); a->x[e] = mixf(a->x[u], a->x[v], f); a->z[e] = mixf(a->z[u], a->z[v], f); raw[e] = y; a->air[e] = e < v; } i = v; }
    float y[WAYP]; memcpy(y, raw, sizeof y); for (int n = 0; n < 26; n++) { float b[WAYP]; memcpy(b, y, sizeof b); for (int i = 0; i < a->n; i++) { int u = i ? i - 1 : 0, v = i < a->n - 1 ? i + 1 : i; if (!a->air[i] && !a->air[u] && !hold[i]) y[i] = .5f * b[i] + .25f * (b[u] + b[v]); } } // bridges stay level
    for (int i = 0; i < a->n; i++) a->y[i] = fmaxf(y[i], 2.2f);
    for (int i = 0; i < a->n - 1; i++) if (a->air[i]) { int k = i; while (k < a->n - 1 && a->air[k]) k++; State *s = p->s; if (s->ndecks < MAX_DECKS) s->decks[s->ndecks++] = (Deck){a->x[i], a->z[i], a->x[k], a->z[k], a->hw + 1.2f, a->y[i], a->y[k], DECK_BRIDGE}; i = k; }
}
static float along(const Way *a, int i, float x, float z, float *t) { // distance to one piece of road, and how far along it
    float dx = a->x[i + 1] - a->x[i], dz = a->z[i + 1] - a->z[i], l = dx * dx + dz * dz + 1e-6f; *t = clampf(((x - a->x[i]) * dx + (z - a->z[i]) * dz) / l, 0, 1); return hyp(x - a->x[i] - dx * *t, z - a->z[i] - dz * *t);
}
static void level_yard(Plan *p, const Yard *y, int quay) {
    if (y->half <= 0) return; State *s = p->s; NODES(y->x, y->z, y->half + y->deep + 80) {
        float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2, a = fabsf(yard_a(y, x, z)) - y->half, o = yard_o(y, x, z), out = yard_out(y, x, z), *h = &s->h[j][i];
        if (quay && o < 3.4f) { *h = fminf(*h, mixf(*h, -10, ramp(30, 2, a) * ramp(-66, -44, o))); continue; } // deep water in front
        *h = mixf(*h, y->y - .04f, ramp(quay ? 13 : 9, .5f, out)); }
}
static void level_roads(Plan *p) {
    State *s = p->s; float *sum = calloc(GRID * GRID, sizeof *sum), *weight = calloc(GRID * GRID, sizeof *weight), *full = calloc(GRID * GRID, sizeof *full);
    for (int k = 0; k < p->t->nway; k++) { const Way *a = &p->t->way[k]; for (int e = 0; e < a->n - 1; e++) { if (a->air[e]) continue; NODES((a->x[e] + a->x[e + 1]) / 2, (a->z[e] + a->z[e + 1]) / 2, a->hw + 14) {
        float t, d = along(a, e, i * CELL - WORLD / 2, j * CELL - WORLD / 2, &t), out = fmaxf(d - a->hw - (a->kind == STREET ? PAVED : 1), 0), w = 1 / powf(.6f + d, 3); int q = j * GRID + i; sum[q] += w * mixf(a->y[e], a->y[e + 1], t); weight[q] += w; full[q] = fmaxf(full[q], ramp(10, 0, out)); p->w->road[q] = fminf(p->w->road[q], fmaxf(d - a->hw, 0)); } } }
    for (int q = 0; q < GRID * GRID; q++) if (full[q] > 0) { float *h = &s->h[0][0] + q; if (*h > .4f || full[q] > .6f) *h = mixf(*h, sum[q] / weight[q], full[q]); }
    free(sum); free(weight); free(full);
}

#define HOME (p->kind == LAND_ZANZIBAR) // the poorest country there is: dirt tracks, one shed, no cranes, cars, lamps or tourists. You build the rest
// ---- the road map ----
static void paint_rows(const Plan *p, int J0, int J1) { // rows J0 to J1 of it
    const int R = RMAP; const size_t N = (size_t)(R * (J1 - J0)); const int O = (int)(WORLD - land_size(p->kind)) / 2; const Town *t = p->t; float *edge = malloc(sizeof(float) * N), *best = malloc(sizeof(float) * N), *dist = malloc(sizeof(float) * N); Pt *mark = malloc(sizeof(Pt) * N); uint8_t (*o)[4] = &p->s->roads[J0][0];
    for (size_t q = 0; q < N; q++) { edge[q] = -99; best[q] = dist[q] = 99; o[q][0] = 255; o[q][1] = 128; o[q][2] = 0; o[q][3] = 0; }
    #define DOTS(cx, cz, r) for (int j = (int)fmaxf((cz) - (r) + WORLD / 2, J0); j <= (int)fminf((cz) + (r) + WORLD / 2, J1 - 1); j++) for (int i = (int)fmaxf((cx) - (r) + WORLD / 2, 0); i <= (int)fminf((cx) + (r) + WORLD / 2, R - 1); i++)
    #define JOIN(q, e, k) edge[q] = edge[q] < -90 ? (e) : smax(edge[q], e, k)
    const Yard *yard[2] = {&t->port, &t->mine}; for (int k = 0; k < 2; k++) if (yard[k]->half > 0) DOTS(yard[k]->x, yard[k]->z, yard[k]->half + yard[k]->deep + 12) { float e = -yard_out(yard[k], i + .5f - WORLD / 2, j + .5f - WORLD / 2); if (e < -9) continue; int q = (j - J0) * R + i; if (k) e += 3.2f * fbm((i - O) / 15.f, (j - O) / 15.f, p->sd + 9, 3); JOIN(q, e, 1); if (e > -4) o[q][3] = k || t->nbare ? TRACK * 127 : ROAD * 127; }
    for (int k = 0; k < t->nway; k++) { const Way *a = &t->way[k]; const int kind = k < t->nbare ? TRACK : a->kind; float run = 0; float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        for (int e = 0; e < a->n - 1; e++) { float dx = a->x[e + 1] - a->x[e], dz = a->z[e + 1] - a->z[e], l = hyp(dx, dz) + 1e-6f; x0 = fminf(x0, fminf(a->x[e], a->x[e + 1])); x1 = fmaxf(x1, fmaxf(a->x[e], a->x[e + 1])); z0 = fminf(z0, fminf(a->z[e], a->z[e + 1])); z1 = fmaxf(z1, fmaxf(a->z[e], a->z[e + 1]));
            if (!a->air[e] || (e && !a->air[e - 1]) || !a->air[e + 1]) DOTS((a->x[e] + a->x[e + 1]) / 2, (a->z[e] + a->z[e + 1]) / 2, a->hw + 9 + l / 2) { float u, x = i + .5f - WORLD / 2, z = j + .5f - WORLD / 2, d = along(a, e, x, z, &u); int q = (j - J0) * R + i; if (d < dist[q]) { dist[q] = d; mark[q] = (Pt){copysignf(d, dx * (z - a->z[e]) - dz * (x - a->x[e])), run + u * l}; } } run += l; }
        for (int j = (int)fmaxf(z0 - 15 + WORLD / 2, J0); j <= (int)fminf(z1 + 15 + WORLD / 2, J1 - 1); j++) for (int i = (int)fmaxf(x0 - 15 + WORLD / 2, 0); i <= (int)fminf(x1 + 15 + WORLD / 2, R - 1); i++) { int q = (j - J0) * R + i; if (dist[q] > 90) continue; float e = a->hw - dist[q]; JOIN(q, e, 3.5f); if (dist[q] < best[q]) { best[q] = dist[q]; o[q][0] = (uint8_t)lrintf(127.5f + 127.4f * clampf(mark[q].x / 8, -1, 1)); o[q][1] = (uint8_t)lrintf(127.5f + 127 * cosf(mark[q].z * 6.2832f / 7)); } if (e > -4) o[q][3] = (uint8_t)(o[q][3] > kind * 127 ? o[q][3] : kind * 127); dist[q] = 99; }
    }
    for (int k = 0; k < t->ncross; k++) { const Cross *c = &t->cross[k]; DOTS(c->x, c->z, c->r + 5) { float d = hyp(i + .5f - WORLD / 2 - c->x, j + .5f - WORLD / 2 - c->z), on = ramp(c->r, c->r + 2, d); uint8_t *g = &o[(j - J0) * R + i][1]; *g = (uint8_t)lrintf(127.5f + (*g - 127.5f) * on); } }
    for (size_t q = 0; q < N; q++) o[q][2] = (uint8_t)lrintf(127.5f + 127.4f * clampf(edge[q] / 8, -1, 1));
    #undef DOTS
    #undef JOIN
    free(edge); free(best); free(dist); free(mark);
}
void roads_paint(State *s, int j0, int j1) { // again, after you built a road
    Plan *p = calloc(1, sizeof *p); *p = (Plan){.s = s, .t = &s->town, .kind = s->world.kind, .sd = s->world.seed * 977 + s->world.kind * 31 + 4000}; j0 = j0 < 0 ? 0 : j0; j1 = j1 > RMAP ? RMAP : j1; enum { PARTS = 8 };
    dispatch_apply(PARTS, DISPATCH_APPLY_AUTO, ^(size_t k) { const int a = j0 + (j1 - j0) * (int)k / PARTS, b = j0 + (j1 - j0) * ((int)k + 1) / PARTS; if (b > a) paint_rows(p, a, b); }); free(p);
}
static void paint(Plan *p) { enum { BAND = RMAP / 16 }; dispatch_apply(16, DISPATCH_APPLY_AUTO, ^(size_t k) { paint_rows(p, (int)k * BAND, ((int)k + 1) * BAND); }); }

// ---- buildings ----
static const uint32_t WALL[LANDS][8] = {
    [LAND_RED]     = {0xf6e2ad, 0xf2b632, 0xe8702a, 0xe0553d, 0x1f8a8c, 0xf4efe2, 0xf3a987, 0xf6e2ad},
    [LAND_CHAIN]   = {0xfaf4e6, 0xfaf4e6, 0x8fd3cf, 0xf7c9b0, 0xf6df8e, 0xf08a72, 0xfaf4e6, 0x5fb3c9},
    [LAND_VOLCANO] = {0xf8f5ec, 0xf8f5ec, 0xf4efe2, 0xf8f5ec, 0xf3dfb4, 0xf8f5ec, 0x3a7ab8, 0xe9e4da},
    [LAND_CANYON]  = {0xe3b07a, 0xf0d3a0, 0xd98a56, 0xf4e6c8, 0xc96f45, 0xeec08a, 0x3d8f8c, 0xe9a23b},
    [LAND_TOWERS]  = {0xf3e4c0, 0xf0c96a, 0xe58a5c, 0x6fae9c, 0xf6efe0, 0xd9604a, 0xf6efe0, 0xf3b7a0},
    [LAND_PINES]   = {0xa83a2e, 0xb5432f, 0xd9a441, 0xf2ece0, 0x3f6b7a, 0x6a8560, 0xc4573a, 0xe8dcc4},
    [LAND_ZANZIBAR] = {0xf4ecd8, 0xe9d9b6, 0xf7f2e6, 0xdcc7a0, 0xf0dfc0, 0xb9cfc6, 0xecc9a4, 0xf4ecd8},
}, EDGE[LANDS][4] = {
    [LAND_RED] = {0x1b7f86, 0xe0553d, 0x1b596e, 0xf2b632}, [LAND_CHAIN] = {0x1f9bb0, 0xf08a72, 0x2a6f9e, 0xf2c14e}, [LAND_VOLCANO] = {0x2766ae, 0x2766ae, 0xe0553d, 0x1b596e},
    [LAND_CANYON] = {0x1f7f80, 0xb4482c, 0x2f6a74, 0xe0a03a}, [LAND_TOWERS] = {0x2f8a76, 0xc4502f, 0x1f6670, 0xe0a03a}, [LAND_PINES] = {0x2d3f48, 0xf2ece0, 0x37505a, 0xc8553d}, [LAND_ZANZIBAR] = {0xa4513a, 0xb8b3a6, 0x8c4431, 0x5d8a7c},
};
static const struct { float hw, back, front, top; int homes, jobs; } SIZE[] = { // from M_HOUSE to M_HALL
    {5.4f, 4.1f, 5.6f, 5, 5, 0}, {5.7f, 4.2f, 5.2f, 7, 8, 0}, {5.4f, 4.2f, 5.6f, 5, 5, 0}, {5.8f, 4.7f, 4.7f, 7, 9, 0}, {4.4f, 3.2f, 3.4f, 3, 6, 0}, {6.3f, 4.8f, 5.8f, 5, 5, 0},
    {6.4f, 5.2f, 6.8f, 9, 6, 6}, {6.9f, 5.2f, 6.4f, 11, 14, 8}, {7.2f, 5.2f, 5.5f, 11, 16, 9}, {6.1f, 5.2f, 7.4f, 13, 20, 7},
    {9.8f, 6.8f, 7.9f, 18, 64, 12}, {11.8f, 7.7f, 9.6f, 18, 0, 90}, {10.3f, 7.2f, 8.9f, 21, 52, 10}, {8.4f, 7.5f, 7.6f, 27, 72, 12}, {10.4f, 7.2f, 8.2f, 18, 80, 0},
    {9.8f, 9.8f, 9.8f, 62, 0, 260}, {12.1f, 8.4f, 8.9f, 46, 0, 240}, {8.4f, 6.8f, 7.8f, 42, 150, 10}, {7.8f, 7.3f, 7.4f, 39, 90, 30}, {18.8f, 8, 13, 13, 0, 40},
};
static const struct { float hw, back, front, top; int homes, jobs; } HOMESIZE[] = {{5.3f, 5.8f, 6.2f, 11, 16, 2}, {6.3f, 5.8f, 6.2f, 11, 18, 3}, {4.8f, 6.3f, 6.3f, 15, 20, 2}, {6.3f, 6.8f, 7.2f, 11, 20, 4}, {5.3f, 5.3f, 5.8f, 8, 10, 2}, {7.3f, 6.3f, 6.8f, 11, 18, 5}, {6.8f, 6.3f, 6.8f, 15, 26, 4}, {4.3f, 6.8f, 7.2f, 12, 14, 2}, {8.3f, 5.8f, 6.5f, 8, 16, 6}, {5.8f, 5.8f, 5.8f, 9, 12, 2}, {17.4f, 13.4f, 13.4f, 25, 0, 120}, {24.8f, 20.8f, 20.8f, 11, 0, 40}, {7.4f, 6.5f, 6.5f, 7, 0, 6}, {5.4f, 3.9f, 5.4f, 5, 6, 0}, {5.8f, 3.7f, 5.0f, 4, 7, 0}, {4.2f, 3.4f, 4.3f, 5, 5, 0}, {6.4f, 4.1f, 5.7f, 4, 8, 1}}; // from M_STONE to the last M_SWAHILI
#define SIZE_OF(m, what) ((m) >= M_STONE ? HOMESIZE[(m) - M_STONE].what : SIZE[(m) - M_HOUSE].what)
static float turn_to(float fx, float fz) { return atan2f(-fx, fz); } // so that a model's front looks along (fx, fz)
static void block(State *s, float x, float z, float turn, float hw, float mid, float hd, float top) { // mid: how far the middle lies in front of the model's origin
    if (s->nblocks >= MAX_BLOCKS) return; float c = cosf(turn), n = sinf(turn); s->blocks[s->nblocks++] = (Block){x - n * mid, z + c * mid, hw, hd, c, n, top};
}
static int build_one(Plan *p, int m, float x, float z, float turn, uint32_t a, uint32_t b, int force) { // 1 if there was room
    const float hw = SIZE_OF(m, hw), back = SIZE_OF(m, back), front = SIZE_OF(m, front), off = m >= M_STONE ? 2.7f : 1.5f, c = cosf(turn), n = sinf(turn), *road = p->w->road, *sea = p->w->sea, *built = p->w->built; float lo = 1e9f, hi = -1e9f;
    #define PLACE(u, v) x + (u) * c - (v) * n, z + (u) * n + (v) * c
    for (float v = -back - .6f; !force && v <= front + .61f; v += (back + front + 1.2f) / 9) for (float u = -hw - .6f; u <= hw + .61f; u += (2 * hw + 1.2f) / 9) { float h = high(p, PLACE(u, v)); lo = fminf(lo, h); hi = fmaxf(hi, h); if (h < 1.6f || field(built, PLACE(u, v)) > .62f || field(road, PLACE(u, v)) < off || field(sea, PLACE(u, v)) < 13 + p->beach) return 0; }
    if (!force && hi - lo > 5.2f) return 0; float y = mixf(high(p, PLACE(0, front)), high(p, x, z), .35f);
    NODES(x, z, hw + back + front) { float X = i * CELL - WORLD / 2 - x, Z = j * CELL - WORLD / 2 - z, u = X * c + Z * n, v = -X * n + Z * c, eu = fabsf(u) - hw, ev = fmaxf(v - front, -back - v), out = eu > 0 && ev > 0 ? hyp(eu, ev) : fmaxf(eu, ev); int q = j * GRID + i; if (out > 6) continue; p->s->h[j][i] = mixf(p->s->h[j][i], y - .06f, ramp(5, 1.2f, out) * ramp(.4f, 2.6f, road[q])); if (out < 1.3f) p->w->built[q] = 1; }
    float jit = rnd((int)(x * 4), (int)(z * 4), p->sd + 40); put(p->w, m, x, y, z, turn, 1, .97f + .08f * jit, a, b); block(p->s, x, z, turn, hw, (front - back) / 2 - (front > back + 1 ? .9f : 0), (front + back) / 2 - (front > back + 1 ? .9f : 0), y + SIZE_OF(m, top)); p->t->homes += SIZE_OF(m, homes); p->t->jobs += SIZE_OF(m, jobs); return 1;
    #undef PLACE
}
static int pick(Plan *p, float centre, uint32_t *seed, int last) { // what kind of building stands this far from the middle of town
    const int wood = p->kind == LAND_PINES, small = p->kind == LAND_CHAIN; 
    for (int n = 0; n < 8; n++) { float r = rnd((int)*seed, 1, p->sd + 50), v = rnd((int)*seed, 2, p->sd + 50); ++*seed; centre += small ? 9 : 0; int m;
        if (centre < 95) m = r < (small ? .30f : .58f) ? M_BLOCK + (int)(v * 4.99f) : M_SHOP + (int)(v * 3.99f); else if (centre < 165) m = r < .24f ? M_BLOCK + (int)(v * 4.99f) : r < .66f ? M_SHOP + (int)(v * 3.99f) : M_HOUSE + 1 + 2 * (v > .5f); else m = r < .15f ? M_SHOP + (int)(v * 3.99f) : r < (centre > 235 ? .55f : .9f) ? M_HOUSE + (int)(v * 5.99f) : M_HOUSE + 4;
        if (wood && m >= M_HOUSE && m < M_SHOP) m = v < .6f ? M_HOUSE + 2 : M_HOUSE + 5; if (m != last) return m; }
    return M_HOUSE;
}
static void colours(Plan *p, uint32_t n, uint32_t *a, uint32_t *b) { uint32_t k = hash2((int)n, 3, p->sd + 60); if ((k & 7) == p->paint) k += 3; p->paint = k & 7; *a = WALL[p->kind][k & 7]; *b = EDGE[p->kind][k >> 4 & 3]; if (*a == *b) *b = EDGE[p->kind][(k >> 4) + 1 & 3]; }

static int way_at(const Way *a, float d, Pt *at, Pt *dir) { // the place d metres along a road. Returns the piece, or -1 on a bridge
    int e = 0; for (float l; e < a->n - 2 && (l = hyp(a->x[e + 1] - a->x[e], a->z[e + 1] - a->z[e])) < d; e++) d -= l;
    float x = a->x[e + 1] - a->x[e], z = a->z[e + 1] - a->z[e], l = hyp(x, z) + 1e-6f; *dir = (Pt){x / l, z / l}; *at = (Pt){a->x[e] + x / l * d, a->z[e] + z / l * d}; return a->air[e] ? -1 : e;
}
static void fill_street(Plan *p, const Way *a, int side, float from, float to, uint32_t *n, float gap, int houses) { // buildings in a row along one side
    float total = 0; for (int i = 0; i < a->n - 1; i++) total += hyp(a->x[i + 1] - a->x[i], a->z[i + 1] - a->z[i]); const Pt mid = spot(p, MID, 56); int last = -1;
    for (float at = from * total + 8, stop = to * total - 7; at < stop;) {
        Pt q, d; if (way_at(a, at, &q, &d) < 0) { at += 5; continue; }
        uint32_t ca, cb; int ok = 0, m = houses ? M_HOUSE + (int)(rnd((int)*n, 5, p->sd) * 5.99f) : pick(p, hyp(q.x - mid.x, q.z - mid.z), n, last); if (houses) ++*n; colours(p, *n, &ca, &cb);
        for (int tries = 0; tries < 3 && !ok; tries++) { // smaller ones where the first doesn't fit
            if (tries) m = tries == 1 ? M_SHOP + (int)(*n & 3) : M_HOUSE + (int)(*n & 3); const int k = m - M_HOUSE; const float hw = SIZE[k].hw; if (at + 2 * hw > stop || way_at(a, at + hw, &q, &d) < 0) continue;
            float off = a->hw + PAVED + .35f + SIZE[k].front + (houses ? 3 + 5 * rnd((int)*n, 6, p->sd) : 0), sx = -d.z * side, sz = d.x * side; ok = build_one(p, m, q.x + sx * off, q.z + sz * off, turn_to(-sx, -sz), ca, cb, 0); if (ok) at += hw * 2 + gap * (.5f + 1.2f * rnd((int)*n, 7, p->sd)) + (houses ? 9 : 0); }
        if (ok) last = m; else at += 3;
    }
}
static float port_out(const Plan *p, float x, float z) { return p->t->port.half > 0 ? yard_out(&p->t->port, x, z) : 1e9f; }
static float old_town(const Plan *p, float x, float z) { // metres to the edge of the old stone quarter, below 0 inside: a small knot of alleys behind the palace. All the rest of the town is poor
    const Pt c = spot(p, MID, 78); const float a = atan2f(z - c.z, x - c.x); return fmaxf(hyp(x - c.x, z - c.z) - 84 - 12 * noise(2 + 1.6f * cosf(a), 2 + 1.6f * sinf(a), p->sd + 93), fmaxf(home_town(x, z) + 14, PORT_ROOM - port_out(p, x, z)));
}
static void home_buildings(Plan *p) { // the old quarter, the poor houses round it, then the houses that are really there, all over the island
    uint32_t a, b, n = 0; const uint32_t sd = p->sd; Pt q;
    #define FACE(i) turn_to(-p->in[i].x, -p->in[i].z)
    q = p->t->hall = spot(p, MID, ROW[0] + 4.5f + PAVED + 16); build_one(p, M_WONDERS, q.x, q.z, FACE(MID), 0xf6f0e2, 0xa4513a, 1);
    const int village = p->s->world.food.village; if (!village) { q = spot(p, MID + 14, ROW[0] + 4.5f + PAVED + 23); build_one(p, M_FORT, q.x, q.z, FACE(MID + 14), 0xd8c39c, 0xa4513a, 1); }
    for (int k = 0, left = village ? 1 : 2; k < 400 && left; k++) { float x = HOME_X + (rnd(k, 1, sd + 80) - .4f) * 1.5f * HOME_HX, z = HOME_Z + (rnd(k, 2, sd + 80) - .5f) * 1.8f * HOME_HZ; int far = port_out(p, x, z) > PORT_ROOM; for (uint32_t i = 0; i < p->w->n; i++) far &= p->w->what[i] != M_MOSQUE || hyp(p->w->inst[i].p[0] - x, p->w->inst[i].p[2] - z) > 110; if (far) left -= build_one(p, M_MOSQUE, x, z, .35f, 0xf6f0e2, 0x3f8f86, 0); }
    if (!village) {
    static const uint8_t GRAND[6] = {6, 5, 8, 3, 1, 1}, SMALL[4] = {0, 9, 2, 0}; for (float gz = -HOME_HZ; gz < HOME_HZ; gz += 21) for (float gx = -HOME_HX; gx < HOME_HX; gx += 21) { // the big houses first, or the small ones would take every place
        const uint32_t h = hash2((int)gx, (int)gz, sd + 83); int ok = (h & 15) > 9; for (int k = 0; k < 24 && !ok; k++) { const float x = HOME_X + gx + 18 * rnd(k, (int)h, sd + 82), z = HOME_Z + gz + 18 * rnd(k, (int)h, sd + 81); if (old_town(p, x, z) > 0 || field(p->w->road, x, z) < 7) continue;
            colours(p, n, &a, &b); ok = build_one(p, M_STONE + GRAND[(h >> 12) % 6], x, z, 1.1f * fbm(x / 190, z / 190, sd + 85, 1) + 1.5708f * (h >> 8 & 3), a, b, 0); n += (uint32_t)ok; } }
    const int I = (int)(2 * HOME_HX / 1.4f), J = (int)(2 * HOME_HZ / 1.4f); for (int j = 0; j < J; j++) for (int i = 0; i < I; i++) { // as close as they fit: what is left between them is the alleys
        float x = HOME_X - HOME_HX + i * 1.4f, z = HOME_Z - HOME_HZ + j * 1.4f; if (old_town(p, x, z) > 0 || field(p->w->built, x, z) > .62f || field(p->w->road, x, z) < 7) continue;
        const uint32_t h = hash2(i, j, sd + 84); const float turn = 1.1f * fbm(x / 190, z / 190, sd + 85, 1) + 1.5708f * (h & 3); colours(p, n, &a, &b); n += (uint32_t)build_one(p, M_STONE + (int)(h >> 8) % 10, x, z, turn, a, b, 0) || build_one(p, M_STONE + SMALL[h >> 16 & 3], x, z, turn, a, b, 0) || ((h >> 20 & 7) > 5 && build_one(p, M_STONE + 4, x, z, turn, a, b, 0)); }
    }
    p->t->homes = village ? VILLAGE_PEOPLE : HOME_PEOPLE; p->t->jobs = HOME_JOBS;
    #undef FACE
}
// ---- how the home town grows ----
static void home_streets(Plan *p) { // the whole length of every street, and where they cross. What is open of them follows the houses
    Town *t = p->t; t->nrow = p->rows; for (t->nstreet = 0; t->nstreet < STREETS && t->nstreet < t->nway && t->way[t->nstreet].kind == STREET; t->nstreet++) t->street[t->nstreet] = (Street){.all = t->way[t->nstreet], .root = -1, .from = -1, .to = -1};
    for (int c = t->nrow; c < t->nstreet; c++) for (int r = 0; r < ROWS_HOME; r++) { Street *a = &t->street[c]; a->at[r] = a->by[r] = -1; if (r >= t->nrow) continue; const Way *u = &a->all, *v = &t->street[r].all; float d = 5; for (int i = 0; i < u->n; i++) for (int j = 0; j < v->n; j++) { const float l = hyp(u->x[i] - v->x[j], u->z[i] - v->z[j]); if (l < d) d = l, a->at[r] = i, a->by[r] = j; } }
    Street *m = &t->street[t->avenue], *f = &t->street[0]; for (int r = 0; r < t->nrow; r++) t->street[r].root = m->by[r]; m->root = m->from = m->to = m->at[0];
    f->from = f->to = f->root; const Pt see[2] = {spot(p, MID, ROW[0]), t->nway > t->nstreet ? (Pt){t->way[t->nstreet].x[0], t->way[t->nstreet].z[0]} : spot(p, MID, ROW[0])}; // in front of the palace, and to the port
    for (int k = 0; k < 2; k++) { int at = 0; float d = 1e9f; for (int i = 0; i < f->all.n; i++) { const float l = hyp(f->all.x[i] - see[k].x, f->all.z[i] - see[k].z); if (l < d) d = l, at = i; } if (at - 2 < f->from) f->from = at > 2 ? at - 2 : 0; if (at + 2 > f->to) f->to = at + 2 < f->all.n ? at + 2 : f->all.n - 1; }
}
#define LOT_HW 7.2f
#define LOT_FRONT 7.4f
#define LOT_BACK 5.2f
static int lot_fits(const Plan *p, float x, float z, float c, float n) {
    float lo = 1e9f, hi = -1e9f; if (port_out(p, x, z) < PORT_ROOM || (!p->s->world.food.village && old_town(p, x, z) < 10)) return 0;
    for (float v = -LOT_BACK; v <= LOT_FRONT + .01f; v += (LOT_BACK + LOT_FRONT) / 6) for (float u = -LOT_HW; u <= LOT_HW + .01f; u += LOT_HW / 3) { const float X = x + u * c - v * n, Z = z + u * n + v * c, h = high(p, X, Z); lo = fminf(lo, h); hi = fmaxf(hi, h); if (h < 1.6f || field(p->w->built, X, Z) > .62f || field(p->w->road, X, Z) < 1.5f || field(p->w->sea, X, Z) < 13 + p->beach) return 0; }
    return hi - lo < 5.2f;
}
static int sooner(const void *a, const void *b) { const float x = ((const Home *)a)->far, y = ((const Home *)b)->far; return (x > y) - (x < y); }
static void home_lots(Plan *p) { // room for houses on both sides of every street, the nearest to the middle of town first
    enum { MOST = 1200 }; Town *t = p->t; Home *all = calloc(MOST, sizeof *all); int n = 0; const Street *m = &t->street[t->avenue]; const int mid = m->at[1] >= 0 ? (m->at[0] + m->at[1]) / 2 : m->at[0]; t->heart = (Pt){m->all.x[mid], m->all.z[mid]};
    for (int k = 0; k < t->nstreet; k++) for (int side = -1; side <= 1; side += 2) { const Street *st = &t->street[k]; const Way *a = &st->all; if (k < t->nrow && st->root < 0) continue; float total = 0; for (int i = 0; i < a->n - 1; i++) total += hyp(a->x[i + 1] - a->x[i], a->z[i + 1] - a->z[i]);
        for (float at = 5; at < total - 4 && n < MOST;) { Pt q, d; const int e = way_at(a, at, &q, &d); if (e < 0) { at += 5; continue; } const float off = a->hw + PAVED + .35f + LOT_FRONT + 2.5f * rnd((int)at, k * 2 + (side > 0), p->sd + 95), sx = -d.z * side, sz = d.x * side, x = q.x + sx * off, z = q.z + sz * off, turn = turn_to(-sx, -sz) + .16f * (rnd((int)at, k, p->sd + 96) - .5f), c = cosf(turn), s = sinf(turn);
            int ok = lot_fits(p, x, z, c, s); for (int i = 0; i < n && ok; i++) ok = hyp(all[i].x - x, all[i].z - z) > (all[i].street == k ? 14.2f : 17); if (!ok) { at += 3; continue; }
            const float y = mixf(high(p, x - LOT_FRONT * s, z + LOT_FRONT * c), high(p, x, z), .35f); Home *h = &all[n]; *h = (Home){.x = x, .y = y, .z = z, .turn = turn, .street = (int16_t)k, .point = (int16_t)e}; h->far = hyp(x - t->heart.x, z - t->heart.z) * (.85f + .3f * noise(x / 60, z / 60, p->sd + 97)) + 26 * rnd(n, 9, p->sd + 98); colours(p, (uint32_t)n, &h->a, &h->b); n++;
            NODES(x, z, 20) { const float X = i * CELL - WORLD / 2 - x, Z = j * CELL - WORLD / 2 - z, u = X * c + Z * s, v = -X * s + Z * c, eu = fabsf(u) - LOT_HW, ev = fmaxf(v - LOT_FRONT, -LOT_BACK - v), out = eu > 0 && ev > 0 ? hyp(eu, ev) : fmaxf(eu, ev); if (out < 5) p->s->h[j][i] = mixf(p->s->h[j][i], y - .06f, ramp(5, 1.2f, out) * ramp(.4f, 2.6f, p->w->road[j * GRID + i])); }
            at += 2 * LOT_HW + .8f + 2.4f * rnd((int)at, k, p->sd + 99); } }
    qsort(all, (size_t)n, sizeof *all, sooner); t->nhome = n < HOMES ? n : HOMES; memcpy(t->home, all, (size_t)t->nhome * sizeof *all); free(all); for (int i = 0; i < HOMES_FIRST && i < t->nhome; i++) t->home[i].is = 1;
}
static void widen(Street *a, int i) { if (i < 0) return; if (i < a->lo) a->lo = i; if (i > a->hi) a->hi = i; }
void town_path(const Town *t, const Home *h, Reach out[3]) { // the pieces of street a house needs: its own, the row it hangs on, and the avenue
    const Street *a = &t->street[h->street], *m = &t->street[t->avenue]; const int last = a->all.n - 1, i = h->point, end = i < a->root ? (i > 1 ? i - 1 : 0) : i + 2 < last ? i + 2 : last; for (int k = 0; k < 3; k++) out[k] = (Reach){-1, 0, 0};
    int row = h->street < t->nrow ? h->street : -1; if (row >= 0) out[0] = (Reach){h->street, a->root, end}; else if (h->street == t->avenue) { out[0] = (Reach){h->street, m->at[0], end}; return; }
    else { for (int r = 0; r < t->nrow; r++) if (a->at[r] >= 0 && t->street[r].root >= 0 && (row < 0 || a->at[r] <= i)) row = r; if (row < 0) return; const int up = i >= a->at[row]; out[0] = (Reach){h->street, a->at[row], up ? (i + 2 < last ? i + 2 : last) : i > 1 ? i - 1 : 0}; out[1] = (Reach){row, t->street[row].root, a->by[row]}; }
    out[2] = (Reach){t->avenue, m->at[0], m->at[row]};
}
int town_open(State *s) { // streets reach as far as the houses that stand. 1 when any of them grew
    Town *t = &s->town; int grew = 0; int was[STREETS]; for (int k = 0; k < t->nstreet; k++) { Street *a = &t->street[k]; was[k] = t->way[k].n; a->lo = a->from < 0 ? 1 << 20 : a->from; a->hi = a->from < 0 ? -1 : a->to; }
    for (int i = 0; i < t->nhome; i++) if (t->home[i].is) { Reach r[3]; town_path(t, &t->home[i], r); for (int k = 0; k < 3; k++) if (r[k].street >= 0) widen(&t->street[r[k].street], r[k].a), widen(&t->street[r[k].street], r[k].b); }
    for (int k = 0; k < t->nstreet; k++) { const Street *a = &t->street[k]; Way *o = &t->way[k]; const int n = a->hi > a->lo ? a->hi - a->lo + 1 : 0; o->n = n; if (n == was[k]) { if (!n) continue; } else grew = 1;
        if (n) { const size_t z = (size_t)n * sizeof(float); memcpy(o->x, a->all.x + a->lo, z); memcpy(o->y, a->all.y + a->lo, z); memcpy(o->z, a->all.z + a->lo, z); memcpy(o->air, a->all.air + a->lo, (size_t)n); } }
    return grew;
}
static void road_far(Plan *p) { // how far every corner of the land is from a road, once more: only from what is open
    float *road = p->w->road; for (int q = 0; q < GRID * GRID; q++) road[q] = 99; const Yard *y = &p->t->port; float t;
    for (int k = 0; k < p->t->nway; k++) { const Way *a = &p->t->way[k]; for (int e = 0; e < a->n - 1; e++) { if (a->air[e]) continue; NODES((a->x[e] + a->x[e + 1]) / 2, (a->z[e] + a->z[e + 1]) / 2, a->hw + 14) { const int q = j * GRID + i; road[q] = fminf(road[q], fmaxf(along(a, e, i * CELL - WORLD / 2, j * CELL - WORLD / 2, &t) - a->hw, 0)); } } }
    if (y->half > 0) NODES(y->x, y->z, y->half + y->deep + 8) { const float o = yard_out(y, i * CELL - WORLD / 2, j * CELL - WORLD / 2); if (o < 8) road[j * GRID + i] = fminf(road[j * GRID + i], fmaxf(o, 0)); }
}
static void buildings(Plan *p) {
    if (p->kind == LAND_ZANZIBAR) { home_buildings(p); return; }
    const Town *t = p->t; uint32_t n = 0; Pt q; int s = p->side;
    #define FACE(i) turn_to(-p->in[i].x, -p->in[i].z)
    if (p->rows > 1) { q = p->t->hall = spot(p, MID, ROW[1] + 3.7f + PAVED + 17); build_one(p, M_HALL, q.x, q.z, FACE(MID), p->kind == LAND_PINES ? 0xe8b23a : p->kind == LAND_RED ? 0xf4efe2 : 0xf6e6c0, p->kind == LAND_PINES ? 0x37505a : p->kind == LAND_VOLCANO ? 0x2766ae : 0xc4502f, 1); }
    // Towers first, in the best places.
    const struct { int m, i; float row; int land; } TOP[5] = {{M_TOWER, 9, 0, 0}, {M_TOWER + 1, 23, 0, 0}, {M_TOWER + 2, -21, 0, 0}, {M_TOWER + 3, 24, 1, 1}, {M_TOWER + 2, -9, 2, 1}}; const uint32_t TA[5] = {0xf2b632, 0xf4efe2, 0xf6e2ad, 0xe8702a, 0xf4efe2}, TB[5] = {0x17858f, 0x1b596e, 0x1f8a8c, 0x1b7f86, 0xe0553d};
    int towers = p->kind == LAND_RED ? 5 : p->kind == LAND_CHAIN || p->kind == LAND_PINES ? 1 : 3; for (int k = 0; k < towers; k++) { int row = (int)TOP[k].row; if (row >= p->rows) continue; for (int e = 0; e < 14; e++) { int i = MID + s * TOP[k].i + (e & 1 ? -1 : 1) * (e + 1) / 2, f = TOP[k].m - M_HOUSE; if (i <= p->lo[row] || i >= p->hi[row]) continue; q = spot(p, i, ROW[row] + (row ? 3.7f : 4.5f) + PAVED + .4f + SIZE[f].front); uint32_t ca = TA[k], cb = TB[k]; if (p->kind != LAND_RED) { ca = WALL[p->kind][k == 0 ? 4 : k * 3 & 7]; cb = EDGE[p->kind][k & 1 ? 2 : 0]; } if (build_one(p, TOP[k].m, q.x, q.z, FACE(i), ca, cb, 0)) break; } }
    for (int k = 0; k < p->rows; k++) { fill_street(p, &t->way[k], -1, 0, 1, &n, 2.6f, 0); if (k) fill_street(p, &t->way[k], 1, 0, 1, &n, 2.6f, 0); } // inland side, then the side towards the sea
    for (int k = p->rows; k < t->nway; k++) if (t->way[k].kind == STREET) { fill_street(p, &t->way[k], 1, 0, 1, &n, 2.8f, 0); fill_street(p, &t->way[k], -1, 0, 1, &n, 2.8f, 0); }
    if (t->nway && t->way[t->nway - 1].kind == ROAD && t->mine.half > 0) for (int e = -1; e <= 1; e += 2) fill_street(p, &t->way[t->nway - 1], e, .02f, .62f, &n, 6, 1);
    #undef FACE
}

// ---- things ----
static float roll(uint32_t *seed, uint32_t sd) { return rnd((int)(*seed)++, 8, sd + 70); }
static void thing(Plan *p, int m, float x, float z, float turn, float big, uint32_t a, uint32_t b) { put(p->w, m, x, high(p, x, z), z, turn, big, big, a, b); }
static float off_street(Plan *p, const Yard *y, float a, float o, float hw, float hd) { // how far from the water something can stand: closer when a street cuts the corner of the yard
    for (; o > 16; o -= 2) { int hit = 0; for (int k = 0; k < p->t->nway && !hit; k++) { const Way *w = &p->t->way[k]; for (int e = 0; e < w->n && !hit; e++) { const float dx = w->x[e] - y->x, dz = w->z[e] - y->z; hit = fabsf(dx * y->ax + dz * y->az - a) < hw + w->hw + 1 && fabsf(-(dx * y->ox + dz * y->oz) - o) < hd + w->hw + 1; } } if (!hit) break; }
    return o;
}
static int taken(const State *s, Pt q, float hw, float hd, float ax, float az) { // does a building stand there? hw runs along a
    for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; const float dx = b->x - q.x, dz = b->z - q.z, c = fabsf(b->c * ax + b->s * az), n = fabsf(b->s * ax - b->c * az); if (fabsf(dx * ax + dz * az) < hw + b->hw * c + b->hd * n && fabsf(dx * az - dz * ax) < hd + b->hw * n + b->hd * c) return 1; }
    return 0;
}
static void port_things(Plan *p) {
    const Yard *y = &p->t->port; if (y->half <= 0) return; State *s = p->s; const float out = turn_to(y->ox, y->oz), L = y->half; uint32_t seed = p->sd * 7 + 1; Pt q;
    #define RND roll(&seed, p->sd)
    Pt e0 = yard_at(y, -L, 3.1f), e1 = yard_at(y, L, 3.1f); if (s->ndecks < MAX_DECKS) s->decks[s->ndecks++] = (Deck){e0.x, e0.z, e1.x, e1.z, 3.2f, y->y, y->y, DECK_QUAY};
    const uint32_t steel = p->kind == LAND_VOLCANO ? 0x2f6fb4 : p->kind == LAND_CHAIN ? 0x1f9bb0 : 0xe24a30; for (int k = 0; k < (HOME ? 0 : 2); k++) { q = yard_at(y, L * (k ? .30f : -.22f), 11); put(p->w, M_CRANE, q.x, y->y + .1f, q.z, out, 1, 1, steel, 0xf4efe2); for (int e = 0; e < 4; e++) { Pt g = yard_at(y, L * (k ? .30f : -.22f) + (e & 1 ? 7.5f : -7.5f), 11 + (e & 2 ? 8 : -8)); block(s, g.x, g.z, out, 1.4f, 0, 1.6f, y->y + 20); } }
    if (p->kind != LAND_ZANZIBAR) { // at home the ship comes and goes, and what stands on the quay is really there: live.c
        q = yard_at(y, L * .04f, -9.4f); put(p->w, M_SHIP, q.x, 0, q.z, turn_to(y->ox, y->oz) + (p->side > 0 ? 0 : 3.1416f), 1, 1, 0xf4f1e8, 0); block(s, q.x, q.z, out, 45, 0, 7, 15); }
    static const uint32_t SHED[4] = {0xf4efe2, 0xe8702a, 0x1f8a8c, 0xf2b632}; const float back = y->deep - 12; // warehouses at the back, containers in rows, lorries between them
    for (int k = 0; k < (HOME ? 1 : 3); k++) { if (L < 60 && k) continue; float a = L * (-.70f + .56f * k); int m = M_SHED + (k == 1); q = yard_at(y, a, off_street(p, y, a, back + (k == 1 ? 1 : 2), k == 1 ? 12 : 16, 8)); put(p->w, m, q.x, y->y, q.z, out, 1, 1, SHED[(p->sd + (uint32_t)k) & 3], k == 1 ? 0x2f8a92 : 0xb9c0c6); block(s, q.x, q.z, out, k == 1 ? 12 : 16, 0, k == 1 ? 9 : 8, y->y + 8); }
    for (int k = 0; k < 2 && p->kind != LAND_ZANZIBAR; k++) { q = yard_at(y, L * .83f, off_street(p, y, L * .83f, back + 4.5f, 5.5f, 5.5f) - k * 12.7f); put(p->w, M_TANK, q.x, y->y, q.z, k * 2.f, .92f, 1, k ? 0xe0553d : 0x1f8a8c, 0); block(s, q.x, q.z, out, 5.5f, 0, 5.5f, y->y + 9); }
    for (int r = 0; r < 3; r++) for (int k = 0; k < 10; k++) { float a = -L * .82f + k * 13.2f; if (p->kind == LAND_ZANZIBAR || a > L * .86f || RND < (p->kind == LAND_ZANZIBAR ? .55f : .16f)) continue; int up = 1 + (int)(RND * RND * 3.6f); q = yard_at(y, a, 23.6f + r * 3.1f); if (taken(s, q, 6.1f, 1, y->ax, y->az)) continue; for (int e = 0; e < up; e++) put(p->w, M_BOX, q.x, y->y + e * 2.6f, q.z, out + (RND < .5f ? 0 : 3.1416f), 1, 1, (uint32_t)(RND * 1e6f), 0); block(s, q.x, q.z, out, 6.1f, 0, 1.3f, y->y + up * 2.6f); }
    for (int k = 0; k < 5 && !HOME; k++) { q = yard_at(y, L * (-.7f + .34f * k), 35); if (taken(s, q, 2, 5, y->ax, y->az)) continue; put(p->w, M_TRUCK, q.x, y->y, q.z, out + (k & 1 ? 0 : 3.1416f), 1, 1, k & 1 ? 0xf2b632 : 0xf4efe2, 0x5a6068); }
    for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 26; k++) { float o = 2 + k * 1.9f + RND * 2, a = y->half + 6 + 5 * RND; q = yard_at(y, e * a, o); float h = high(p, q.x, q.z); if (h > 2.2f) continue; float big = .55f + .5f * RND; put(p->w, M_ROCK + (int)(RND * 4.99f), q.x, fmaxf(h, -1.3f) - .1f, q.z, RND * 6.28f, big, big, colour_of(p->kind, P_ROCK1), 0); } // loose rock against the waves
    for (int k = 0; k < 7 && !HOME; k++) { q = yard_at(y, L * (-.9f + .3f * k), 20.2f); put(p->w, M_LAMP, q.x, y->y, q.z, out, 1, 1.5f, 0, 0); }
}
static void mine_things(Plan *p) {
    const Yard *y = &p->t->mine; if (y->half <= 0) return; State *s = p->s; const float in = turn_to(-y->ox, -y->oz), out = turn_to(y->ox, y->oz); Pt q = yard_at(y, -6, 16); put(p->w, M_HEAD, q.x, y->y, q.z, in + 1.5708f, 1, 1, p->kind == LAND_PINES ? 0xc8553d : 0xe24a30, 0xf4efe2); block(s, q.x, q.z, in + 1.5708f, 5, -9, 14, y->y + 8);
    q = yard_at(y, 13, 12); put(p->w, M_ORE, q.x, y->y, q.z, out + .5f, 1, 1, p->kind == LAND_PINES || p->kind == LAND_TOWERS ? 0x8f8a94 : 0xc95a34, 0xf2b632); block(s, q.x, q.z, out + .5f, 5, 0, 5, y->y + 5); q = yard_at(y, 15, 31); put(p->w, M_SHED + 1, q.x, y->y, q.z, out, .8f, .9f, 0xf4efe2, 0x2f8a92); block(s, q.x, q.z, out, 9.6f, 0, 7.2f, y->y + 7);
    float b = y->deep - 3, up = 0; for (float o = b; o < b + 40; o += 2) { q = yard_at(y, -8, o); Pt r = yard_at(y, -8, o + 7); up = high(p, r.x, r.z) - high(p, q.x, q.z); if (up > 5) { put(p->w, M_PORTAL, q.x, high(p, q.x, q.z) - .1f, q.z, out, 1, 1, 0, 0); break; } }
    for (int k = 0; k < 3; k++) { q = yard_at(y, -19 + k * 5.2f, 5 + k); put(p->w, M_TRUCK, q.x, y->y, q.z, out + 1.2f + .3f * k, 1, 1, k ? 0xf2b632 : 0xe8702a, 0x5a6068); }
}
static void beach_things(Plan *p) {
    State *s = p->s; const int d = -p->side; uint32_t seed = p->sd * 11 + 5; Pt q, r; static const uint32_t CLOTH[5] = {0xe24a30, 0x1f9aa6, 0xf2b632, 0xf08a5a, 0x2a6fb0};
    static const struct { int at; float len, hw, y; } PIER[3] = {{0, 62, 2.6f, 2.0f}, {21, 40, 1.4f, 1.5f}, {35, 34, 1.3f, 1.5f}}; // the big one ends the avenue
    for (int k = 0; k < 3; k++) { int i = MID + d * PIER[k].at; if (i <= p->lo[0] || i >= p->hi[0]) continue; float o = ROW[0] - 5; while (o > -30 && (q = spot(p, i, o), high(p, q.x, q.z) > PIER[k].y - .35f)) o -= 1; if (o < ROW[0] - 48) continue; q = spot(p, i, o + 3); r = spot(p, i, o - PIER[k].len); if (high(p, r.x, r.z) > -1 || s->ndecks >= MAX_DECKS) continue; s->decks[s->ndecks++] = (Deck){q.x, q.z, r.x, r.z, PIER[k].hw, PIER[k].y, PIER[k].y, DECK_PIER};
        float ux = r.x - q.x, uz = r.z - q.z, l = hyp(ux, uz); ux /= l; uz /= l; for (int e = 0; e < (k ? 4 : 6); e++) { float f = l * (.52f + .17f * (e / 2)) , side = (e & 1 ? 1 : -1) * (PIER[k].hw + 2.2f), x = q.x + ux * f - uz * side, z = q.z + uz * f + ux * side; if (high(p, x, z) > -.9f || RND < .25f) continue; put(p->w, p->kind == LAND_ZANZIBAR && e & 1 ? M_DHOW : k == 1 && e & 1 ? M_SAIL : M_BOAT, x, 0, z, atan2f(uz, ux) + (RND < .5f ? 0 : 3.1416f), k ? .85f : 1, k ? .85f : 1, CLOTH[(int)(RND * 4.99f)], 0); }
        if (!k && !HOME) { Pt e = {r.x - ux * 4, r.z - uz * 4}; put(p->w, M_LAMP, e.x - uz * 2.2f, PIER[k].y, e.z + ux * 2.2f, 0, 1, .8f, 0, 0); } }
    for (int i = MID - 58; i <= MID + 58 && !HOME; i++) for (int k = 0; k < 2; k++) { float u = i + RND, v = 8 + k * 6.5f + RND * 3; if (u <= p->lo[0] || u >= p->hi[0] || fabsf(u - MID) < 2.5f || RND < .52f) continue; q = spot(p, u, v); float h = high(p, q.x, q.z); if (h < .5f || h > 4.5f || steep(p, q.x, q.z, 3) > .3f || field(p->w->road, q.x, q.z) < 6 || (p->t->port.half > 0 && yard_out(&p->t->port, q.x, q.z) < 6)) continue; float back = turn_to(-p->in[(int)u].x, -p->in[(int)u].z); thing(p, M_PARASOL, q.x, q.z, back + (RND - .5f) * .7f, 1, CLOTH[(int)(RND * 4.99f)], CLOTH[(int)(RND * 4.99f)]); }
    q = spot(p, MID + d * 13, 15); if (!HOME && high(p, q.x, q.z) > .8f) { thing(p, M_BAR, q.x, q.z, 1, 1, 0x2f8f94, 0); block(s, q.x, q.z, 0, 2.7f, 0, 2.7f, 6); p->w->built[(int)lrintf((q.z + WORLD / 2) / CELL) * GRID + (int)lrintf((q.x + WORLD / 2) / CELL)] = 1; }
    if (p->kind == LAND_ZANZIBAR) { // dhows: many off the town, others all along the coast
        for (int k = 0, n = 0; k < 4000 && n < 70; k++) { const int near = n < 26; float x = near ? HOME_X - HOME_HX - 25 - 260 * RND : (RND - .5f) * 2300, z = near ? HOME_Z + (RND - .5f) * 640 : (RND - .5f) * 3800, off = field(p->w->shore, x, z); if (high(p, x, z) > -.95f || off > -14 || off < (near ? -330 : -120) || (p->t->port.half > 0 && yard_out(&p->t->port, x, z) < 40)) continue; int by = 0; for (uint32_t e = 0; e < p->w->n; e++) by |= (p->w->what[e] == M_DHOW || p->w->what[e] == M_BOAT) && hyp(p->w->inst[e].p[0] - x, p->w->inst[e].p[2] - z) < 21; for (int e = 0; e < s->ndecks; e++) by |= hyp(x - (s->decks[e].x0 + s->decks[e].x1) / 2, z - (s->decks[e].z0 + s->decks[e].z1) / 2) < 52; if (by) continue;
            const int row = !near && RND < .4f; put(p->w, row ? M_BOAT : M_DHOW, x, 0, z, .6f + (RND - .5f) * 1.1f, 1, 1, CLOTH[(int)(RND * 4.99f)], 0); n++; }
        return; }
    // Boats on the bay.
    const Site *t = &s->site; for (int k = 0, n = 0; k < 160 && n < 15; k++) { float a = RND * 6.2832f, l = 30 + 330 * RND, x = t->bay[0] - t->inland[0] * 90 + cosf(a) * l, z = t->bay[1] - t->inland[1] * 90 + sinf(a) * l; if (high(p, x, z) > -2.2f || field(p->w->shore, x, z) > -16 || (p->t->port.half > 0 && yard_out(&p->t->port, x, z) < 45)) continue; int near = 0; for (uint32_t e = 0; e < p->w->n; e++) near |= p->w->what[e] >= M_SAIL && p->w->what[e] <= M_BOAT && hyp(p->w->inst[e].p[0] - x, p->w->inst[e].p[2] - z) < 22; if (near) continue; float turn = 1.1f + (RND - .5f) * .9f; put(p->w, n % 4 == 3 ? M_BOAT : M_SAIL, x, 0, z, turn, n % 4 == 3 ? 1.1f : 1.25f, n % 4 == 3 ? 1.1f : 1.25f, CLOTH[(int)(RND * 4.99f)], 0); n++; }
    for (int k = 0; k < 60; k++) { float a = RND * 6.2832f, l = 120 + 260 * RND, x = t->bay[0] - t->inland[0] * 130 + cosf(a) * l, z = t->bay[1] - t->inland[1] * 130 + sinf(a) * l; if (high(p, x, z) > -5 || field(p->w->shore, x, z) > -70 || (p->t->port.half > 0 && yard_out(&p->t->port, x, z) < 90)) continue; put(p->w, M_COASTER, x, 0, z, RND * 6.28f, 1, 1, 0xf4f1e8, 0); break; }
}
static void street_things(Plan *p) {
    const Town *t = p->t; uint32_t seed = p->sd * 13 + 9; static const uint32_t PALM[LANDS] = {0x9fc22e, 0xa6cc34, 0x82b22a, 0x94aa3a, 0x8fbf30, 0x2f6a3c, 0x86ac34}, CAR[6] = {0xf4efe2, 0xe24a30, 0x1f8a9a, 0xf2b632, 0x3a4a5a, 0xe9e4da}; const int tree = p->kind == LAND_PINES ? M_PINE + 1 : M_PALM;
    for (int k = 0; k < t->nway; k++) { const Way *a = &t->way[k]; if (a->kind != STREET) continue; float at = 0, lamp = 9, palm = 5, car = 14; const int wide = a->hw > 5, front = !k;
        for (int e = 0; e < a->n - 1; e++) { float dx = a->x[e + 1] - a->x[e], dz = a->z[e + 1] - a->z[e], l = hyp(dx, dz) + 1e-6f; dx /= l; dz /= l; if (a->air[e]) { at += l; continue; }
            #define BESIDE(d, side, o) float f = (d) - at, x = a->x[e] + dx * f - dz * (side) * (o), z = a->z[e] + dz * f + dx * (side) * (o); int near = 0; for (int c = 0; c < t->ncross; c++) near |= hyp(x - t->cross[c].x, z - t->cross[c].z) < t->cross[c].r + 4.5f
            while (!HOME && lamp < at + l) { int side = (int)(lamp / 23) & 1 ? 1 : -1; BESIDE(lamp, side, a->hw + .7f); if (!near) thing(p, M_LAMP, x, z, turn_to(dz * side, -dx * side), 1, 0, 0); lamp += 23; }
            while (palm < at + l) { for (int side = -1; side <= 1; side += 2) if (wide || (front && side > 0)) { BESIDE(palm, side, a->hw + (wide ? 1.5f : 3.6f)); if (!near && field(p->w->built, x, z) < .9f && !(t->port.half > 0 && yard_out(&t->port, x, z) < 3)) put(p->w, tree + (tree == M_PALM ? (int)(RND * 2.99f) : 0), x, high(p, x, z) - .15f, z, RND * 6.28f, .92f, .95f + .25f * RND, PALM[p->kind], 0); } palm += wide ? 9.5f : 12; }
            while (!HOME && car < at + l) { int side = RND < .5f ? 1 : -1, bus = RND < .10f; BESIDE(car, side, a->hw * .47f); if (!near) { const uint32_t paint = bus ? 0x1f9aa6 : CAR[(int)(RND * 5.99f)]; put(p->w, bus ? M_BUS : M_CAR, x, mixf(a->y[e], a->y[e + 1], f / l) + .03f, z, atan2f(dz, dx) + (side > 0 ? 3.1416f : 0), 1, 1, paint, bus || RND < .5f ? 0xf4efe2 : paint); } car += 13 + 46 * RND; }
            at += l; } }
    if (p->rows > 1) for (int k = 0; k < 10; k++) { Pt q = spot(p, MID - p->side * (3.6f + (k % 5) * 1.25f), ROW[0] + 15 + 7 * (k / 5)); if (field(p->w->built, q.x, q.z) > .6f) continue; static const uint32_t C[4] = {0xe24a30, 0x1f9aa6, 0xf2b632, 0x4f9a4a}; thing(p, M_STALL, q.x, q.z, turn_to(-p->in[MID].x, -p->in[MID].z) + (k >= 5 ? 3.1416f : 0), 1, C[k & 3], C[k & 3]); } // the market
}
static void landmarks(Plan *p) { // a mast on a hill, a lighthouse where the bay ends
    const Site *t = &p->s->site; const Pt c = spot(p, MID, 60); float best = -1e9f, bx = 0, bz = 0, top = -1e9f, tx = 0, tz = 0;
    const int O = land_from(p->kind); for (int j = O + 20; j < GRID - O - 20; j += 4) for (int i = O + 20; i < GRID - O - 20; i += 4) { float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2, h = p->s->h[j][i], d = hyp(x - c.x, z - c.z), sh = p->w->shore[j * GRID + i]; if (h < 1.5f || p->w->built[j * GRID + i] > .3f || p->w->road[j * GRID + i] < 14) continue;
        float back = ((x - c.x) * t->inland[0] + (z - c.z) * t->inland[1]); if (d > 200 && d < 640 && back > 60 && h > (p->kind == LAND_CHAIN ? 9 : 24) && steep(p, x, z, 6) < .28f) { float v = h - d * .05f; if (v > top) { top = v; tx = x; tz = z; } }
        if (d > 190 && d < 560 && sh > 9 && sh < 22 && field(p->w->sea, x, z) < 34 + p->beach && steep(p, x, z, 5) < .4f) { float v = -back + .25f * ((x - c.x) * -t->inland[1] + (z - c.z) * t->inland[0]) * -(float)p->side - 1.6f * fabsf(d - 330) * .3f; if (v > best) { best = v; bx = x; bz = z; } } }
    p->t->top = (Pt){tx, tz}; if (top > -1e8f && !HOME) { thing(p, M_MAST, tx, tz, 0, p->kind == LAND_TOWERS || p->kind == LAND_CHAIN ? .7f : 1, 0, 0); NODES(tx, tz, 9) p->w->built[j * GRID + i] = fmaxf(p->w->built[j * GRID + i], .5f); block(p->s, tx, tz, 0, 3, 0, 3, high(p, tx, tz) + 46); } if (best > -1e8f) { p->t->light = (Pt){bx, bz}; thing(p, M_LIGHT, bx, bz, 0, 1, 0xf4f1e8, 0xc4502f); NODES(bx, bz, 12) p->w->built[j * GRID + i] = 1; block(p->s, bx, bz, 0, 3, 0, 3, high(p, bx, bz) + 21); }
}

void town_make(State *s, Make *w) {
    Plan *p = calloc(1, sizeof *p); *p = (Plan){.s = s, .w = w, .t = &s->town, .kind = s->world.kind, .sd = w->seed + 4000, .side = s->site.port > 0 ? 1 : -1, .paint = 9}; for (int i = 0; i < GRID * GRID; i++) w->road[i] = 99;
    measure_beach(p); streets(p); plan_port(p); plan_mine(p); mine_road(p); if (HOME) p->t->nbare = p->t->nway; for (int k = 0; k < p->t->nway; k++) profile(p, &p->t->way[k]);
    level_roads(p); level_yard(p, &p->t->port, 1); level_yard(p, &p->t->mine, 0);
    shore_distance(s, w->shore, 0); shore_distance(s, w->sea, s->world.kind == LAND_CHAIN ? -1.3f : -2.7f); // the port moved the coast
    for (int k = 0; k < 2; k++) { const Yard *y = k ? &p->t->mine : &p->t->port; if (y->half > 0) NODES(y->x, y->z, y->half + y->deep + 8) { float o = yard_out(y, i * CELL - WORLD / 2, j * CELL - WORLD / 2); if (o < 8) { int q = j * GRID + i; w->road[q] = fminf(w->road[q], fmaxf(o, 0)); if (o < 3) w->built[q] = 1; } } }
    for (int k = 0; k < p->t->nway; k++) { const Way *a = &p->t->way[k]; if (a->kind == STREET && !HOME) for (int e = 0; e < a->n; e += 3) NODES(a->x[e], a->z[e], 30) { float d = hyp(i * CELL - WORLD / 2 - a->x[e], j * CELL - WORLD / 2 - a->z[e]); int q = j * GRID + i; if (w->sea[q] > 24 + p->beach) w->built[q] = fmaxf(w->built[q], .5f * ramp(30, 22, d)); } } // gardens
    buildings(p); if (HOME) { home_streets(p); home_lots(p); town_open(s); road_far(p); } paint(p); port_things(p); mine_things(p); street_things(p); beach_things(p); landmarks(p);
    if (p->kind == LAND_ZANZIBAR && !s->world.food.village) NODES(HOME_X, HOME_Z, 260) { const float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2; w->built[j * GRID + i] = fmaxf(w->built[j * GRID + i], old_town(p, x, z) < 4 ? .95f : 0); } // nothing grows in the alleys
    free(p);
}

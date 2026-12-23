// Digging: which ground is gone, what it was made of, and the mesh of the holes.
#include "game.h"
#include "noise.h"
#include "models.h"
#include <string.h>

const uint32_t MAT_COL[NMAT] = {0xcb5a33, 0xe39a63, 0x7d8b9c, 0x2fa58a, 0x2a2d35};
#define NY (BY * BRICK)
#define HALF ((int)(WORLD / 2))

static float rnd3(int x, int y, int z, uint32_t salt) {
    uint32_t h = (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u ^ (uint32_t)z * 0xc2b2ae3du ^ salt * 0x27d4eb2fu;
    h ^= h >> 15; h *= 0xc2b2ae3du; h ^= h >> 13; h *= 0x165667b1u; h ^= h >> 16; return (h >> 8) * 0x1p-24f;
}
static float noise3(float x, float y, float z, uint32_t s) { // -1..1
    float fx = floorf(x), fy = floorf(y), fz = floorf(z), u = x - fx, v = y - fy, w = z - fz; int i = (int)fx, j = (int)fy, k = (int)fz;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); w = w * w * (3 - 2 * w); float c[4];
    for (int q = 0; q < 4; q++) c[q] = mixf(rnd3(i, j + (q & 1), k + (q >> 1), s), rnd3(i + 1, j + (q & 1), k + (q >> 1), s), u);
    return 2 * mixf(mixf(c[0], c[1], v), mixf(c[2], c[3], v), w) - 1;
}

// Lattice points sit at whole metres. x and z count from the island's corner, y from DIG_Y0.
static int in_grid(int x, int y, int z) { return x >= 0 && z >= 0 && y >= 0 && x < BX * BRICK && z < BX * BRICK && y < NY; }
static int8_t dig_get(const State *s, int x, int y, int z) {
    if (!in_grid(x, y, z)) return DIG_NONE;
    uint32_t b = s->brick[y / BRICK][z / BRICK][x / BRICK];
    return b ? s->world.dig[b - 1][(y % BRICK) * 64 + (z % BRICK) * 8 + x % BRICK] : DIG_NONE;
}

float solid_at(const State *s, float x, float y, float z) {
    float base = ground_at(s, x, z) - y, u = x + HALF, v = y - DIG_Y0, q = z + HALF, d = 0;
    int i = (int)floorf(u), j = (int)floorf(v), k = (int)floorf(q); u -= i; v -= j; q -= k;
    if (base <= 0) return base;
    int any = 0; for (int c = 0; c < 8; c++) {
        int8_t g = dig_get(s, i + (c & 1), j + (c >> 1 & 1), k + (c >> 2)); float l = ground_at(s, i + (c & 1) - HALF, k + (c >> 2) - HALF) - (j + (c >> 1 & 1) + DIG_Y0);
        any |= g != DIG_NONE; d += fminf(l, g == DIG_NONE ? 4 : g / DIG_UNIT) * (c & 1 ? u : 1 - u) * (c >> 1 & 1 ? v : 1 - v) * (c >> 2 ? q : 1 - q);
    }
    return any ? fminf(base, d) : base; // untouched ground is exactly the island's shape
}

int material_at(const State *s, int x, int y, int z) {
    float wx = x - HALF, wy = y + DIG_Y0, wz = z - HALF, depth = ground_at(s, wx, wz) - wy;
    if (depth < 1.1f) return EARTH;
    if (noise3(wx * .13f, wy * .20f, wz * .13f, 301) > .34f) return IRON;
    if (wy < 16 && noise3(wx * .12f, wy * .22f, wz * .12f, 302) > .44f) return COPPER;
    float seam = wy - 9 - 3 * noise3(wx * .02f, 0, wz * .02f, 303); // one thin sloping layer
    if (fabsf(seam) < .9f && noise3(wx * .06f, 0, wz * .06f, 304) > -.1f) return COAL;
    return STONE;
}

static float trunk_r(uint32_t model) { return model < M_BUSH ? .7f : model < M_ACACIA ? 0 : model < M_FERN ? .6f : model >= M_ROCK && model < M_CLOUD ? 1.1f : 0; }
static int blocked(const State *s, float x, float z, float r) {
    int a = (int)((x + WORLD / 2) / (PATCH * CELL)), b = (int)((z + WORLD / 2) / (PATCH * CELL));
    for (int q = 0; q < 9; q++) { int u = a + q % 3 - 1, v = b + q / 3 - 1; if (u < 0 || v < 0 || u >= NPATCH || v >= NPATCH) continue;
        for (uint32_t n = s->cell[v * NPATCH + u]; n < s->cell[v * NPATCH + u + 1]; n++) { const Inst *k = &s->inst[n]; float t = trunk_r(s->what[n]); if (t > 0 && hypotf(x - k->p[0], z - k->p[2]) < t * hypotf(k->c, k->s) + r) return 1; } }
    for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; float dx = x - b->x, dz = z - b->z;
        if (fabsf(dx * b->c + dz * b->s) < b->hw + r + .4f && fabsf(-dx * b->s + dz * b->c) < b->hd + r + .4f) return 1; }
    return 0;
}

static void chip(State *s, const float at[3], const float dir[3], int mat) {
    for (int i = 0; i < 7; i++) {
        Chip *c = &s->chips[s->nextchip++ % 48]; int t = (int)s->nextchip;
        for (int a = 0; a < 3; a++) { c->p[a] = at[a] - dir[a] * .15f; c->v[a] = -dir[a] * 2.2f + (rnd3(t, a, 5, 71) - .5f) * 3.6f; }
        c->v[1] += 1.8f; c->col = MAT_COL[mat]; c->life = 70 + (uint32_t)(30 * rnd3(t, 9, 5, 71));
    }
}
static int note(State *s, uint32_t n) { s->note = n; s->note_at = (uint32_t)s->player.tick; return 0; }

int dig_strike(State *s, const float eye[3], const float dir[3], float r) {
    float p[3], t = 0; const float reach = r > 1.5f ? 9 : 4.2f;
    for (;; t += .08f) {
        if (t > reach) return 0;
        for (int a = 0; a < 3; a++) p[a] = eye[a] + dir[a] * t;
        for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; float dx = p[0] - b->x, dz = p[2] - b->z; // a house is in the way
            if (fabsf(dx * b->c + dz * b->s) < b->hw && fabsf(-dx * b->s + dz * b->c) < b->hd && p[1] < ground_at(s, b->x, b->z) + b->top) return note(s, NOTE_BLOCKED); }
        if (solid_at(s, p[0], p[1], p[2]) > 0) break;
    }
    float c[3]; for (int a = 0; a < 3; a++) c[a] = p[a] + dir[a] * r * .3f;
    float low = 99; for (int i = 0; i < 9; i++) low = fminf(low, ground_at(s, c[0] + (i % 3 - 1) * (r + 1), c[2] + (i / 3 - 1) * (r + 1)));
    if (low < 2) return note(s, NOTE_WET);
    if (blocked(s, c[0], c[2], r)) return note(s, NOTE_BLOCKED);
    if (c[1] - r < DIG_Y0 + 2) return note(s, NOTE_DEEP);
    int lo[3], hi[3], off[3] = {HALF, -DIG_Y0, HALF}; const float ring = r * 1.15f + 1.1f; World *w = &s->world;
    for (int a = 0; a < 3; a++) { lo[a] = (int)floorf(c[a] + off[a] - ring); hi[a] = (int)ceilf(c[a] + off[a] + ring); }
    if (w->nbricks + 64 > BRICKS) return note(s, NOTE_FULL);
    int n = 0;
    for (int y = lo[1]; y <= hi[1]; y++) for (int z = lo[2]; z <= hi[2]; z++) for (int x = lo[0]; x <= hi[0]; x++) {
        if (!in_grid(x, y, z)) continue;
        float wx = x - HALF, wy = y + DIG_Y0, wz = z - HALF, base = ground_at(s, wx, wz) - wy;
        float d = sqrtf((wx - c[0]) * (wx - c[0]) + (wy - c[1]) * (wy - c[1]) + (wz - c[2]) * (wz - c[2])) - r * (.88f + .26f * rnd3(x, y, z, 77));
        if (d > 1.1f || base < -1.1f) continue;
        int8_t old = dig_get(s, x, y, z), q = (int8_t)fmaxf(d * DIG_UNIT, -126); if (q >= old) continue;
        if (base > 0 && old > 0 && q <= 0) { int m = material_at(s, x, y, z); w->bag[m]++; w->dug[m]++; n++; }
        uint16_t *b = &s->brick[y / BRICK][z / BRICK][x / BRICK];
        if (!*b) { w->where[w->nbricks] = (uint32_t)((y / BRICK * BX + z / BRICK) * BX + x / BRICK); *b = (uint16_t)++w->nbricks; memset(w->dig[*b - 1], DIG_NONE, sizeof w->dig[0]); }
        w->dig[*b - 1][(y % BRICK) * 64 + (z % BRICK) * 8 + x % BRICK] = q;
        for (int e = 0; e < 4; e++) { int u = x - (e & 1), v = z - (e >> 1); if (u >= 0 && v >= 0) s->dirty[v / BRICK][u / BRICK] = 1; }
    }
    chip(s, p, dir, material_at(s, (int)roundf(c[0]) + HALF, (int)roundf(c[1]) - DIG_Y0, (int)roundf(c[2]) + HALF));
    s->note = NOTE_NONE; return n;
}

// ---- mesh ----
// Cube faces, corners counter-clockwise from outside. Corner bits: x 1, y 2, z 4.
static const uint8_t FACE[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
static int edge_id(int a, int b) { int lo = a < b ? a : b, ax = (a ^ b) >> 1; return lo * 3 + ax; } // axis 0,1,2

typedef struct { float d[NY + 1][9][9]; int8_t g[NY + 1][9][9]; float h[9][9]; } Grid;

static int column(State *s, Mesh *m, int cx, int cz, uint32_t cap) { // 0: out of room
    static Grid G; int x0 = cx * BRICK, z0 = cz * BRICK, ylo = NY, yhi = 0; float top = -99;
    for (int k = 0; k < 9; k++) for (int i = 0; i < 9; i++) top = fmaxf(top, G.h[k][i] = ground_at(s, x0 + i - HALF, z0 + k - HALF));
    for (int b = 0; b < BY; b++) for (int e = 0; e < 4; e++) { int u = cx + (e & 1), v = cz + (e >> 1); if (u < BX && v < BX && s->brick[b][v][u]) { if (b * BRICK < ylo) ylo = b * BRICK; } }
    if (ylo == NY) return 1;
    ylo = ylo ? ylo - 1 : 0; yhi = (int)ceilf(top) + 1 - DIG_Y0; if (yhi > NY - 1) yhi = NY - 1;
    uint8_t touched[4][4] = {{0}};
    for (int y = ylo; y <= yhi; y++) for (int k = 0; k < 9; k++) for (int i = 0; i < 9; i++) {
        int8_t g = G.g[y][k][i] = dig_get(s, x0 + i, y, z0 + k); float base = G.h[k][i] - (y + DIG_Y0);
        G.d[y][k][i] = g == DIG_NONE ? base : fminf(base, g / DIG_UNIT); if (G.d[y][k][i] == 0) G.d[y][k][i] = 1e-5f;
        if (g != DIG_NONE) for (int e = 0; e < 4; e++) { int u = (i - (e & 1)) >> 1, v = (k - (e >> 1)) >> 1; if (i - (e & 1) >= 0 && k - (e >> 1) >= 0 && u < 4 && v < 4) touched[v][u] = 1; }
    }
    Span *c = &m->col[cz * BX + cx]; uint32_t first = dyn_first((int)m->half) + m->used, nv = first;
    for (int v = 0; v < 4; v++) for (int u = 0; u < 4; u++) if (touched[v][u]) {
        s->hole[cz * 4 + v][cx * 4 + u] = 1; s->opened[cz / 8][cx / 8] = 1; // the flat land is not drawn here
        for (int y = ylo; y < yhi; y++) for (int sub = 0; sub < 4; sub++) {
            int i = u * 2 + (sub & 1), k = v * 2 + (sub >> 1), in = 0; float d[8];
            for (int q = 0; q < 8; q++) { d[q] = G.d[y + (q >> 1 & 1)][k + (q >> 2)][i + (q & 1)]; in |= (d[q] > 0) << q; }
            if (in == 0 || in == 255) continue;
            int8_t next[24]; memset(next, -1, sizeof next); Vtx ev[24];
            for (int f = 0; f < 6; f++) for (int a = 0; a < 4; a++) {
                int p = FACE[f][a], q = FACE[f][(a + 1) & 3]; if (!(in >> p & 1) || (in >> q & 1)) continue;
                int b = a; while (in >> FACE[f][b] & 1) b = (b + 3) & 3; // back to where this solid run began
                next[edge_id(p, q)] = (int8_t)edge_id(FACE[f][b], FACE[f][(b + 1) & 3]);
                float t = d[p] / (d[p] - d[q]), P[3], pp[3] = {i + (p & 1), y + (p >> 1 & 1), k + (p >> 2)}, qq[3] = {i + (q & 1), y + (q >> 1 & 1), k + (q >> 2)};
                for (int z = 0; z < 3; z++) P[z] = pp[z] + (qq[z] - pp[z]) * t;
                float X = P[0] + x0 - HALF, Y = P[1] + DIG_Y0, Z = P[2] + z0 - HALF, depth = ground_at(s, X, Z) - Y, e = .35f;
                float n[3] = {solid_at(s, X - e, Y - .02f, Z) - solid_at(s, X + e, Y - .02f, Z), solid_at(s, X, Y - e, Z) - solid_at(s, X, Y + e, Z), solid_at(s, X, Y - .02f, Z - e) - solid_at(s, X, Y - .02f, Z + e)};
                float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l < 1e-6f) { n[1] = l = 1; }
                int mat = depth > .06f ? material_at(s, x0 + (int)pp[0], (int)pp[1], z0 + (int)pp[2]) : EARTH;
                ev[edge_id(p, q)] = (Vtx){{X, Y, Z}, {(int8_t)(n[0] / l * 127), (int8_t)(n[1] / l * 127), (int8_t)(n[2] / l * 127), MAT_LAND},
                    {(uint8_t)mat, depth > .06f ? (uint8_t)(90 + 165 * fminf(depth / 12, 1)) : 0, 0, 0}};
            }
            for (int e = 0; e < 24; e++) while (next[e] >= 0) { // walk each loop once, as a fan
                int a = e, b = next[a]; next[a] = -1;
                while (next[b] >= 0 && next[b] != a) { int o = next[b]; next[b] = -1; if (nv + 3 > first - m->used + cap) return 0; m->v[nv++] = ev[a]; m->v[nv++] = ev[b]; m->v[nv++] = ev[o]; b = o; }
                next[b] = -1;
            }
        }
    }
    if (nv == first && !c->count) return 1; // next to a hole, but whole
    if (!c->first) m->dug[m->ndug++] = (uint16_t)(cz * BX + cx);
    *c = (Span){first, nv - first};
    m->used += nv - first; return 1;
}

int dig_update(State *s, Mesh *m) {
    int changed = 0;
    for (int again = 0; again < 2; again++) {
        int ok = 1;
        for (int z = 0; z < BX && ok; z++) for (int x = 0; x < BX && ok; x++) if (s->dirty[z][x]) { changed = 1; ok = column(s, m, x, z, DYN_HALF); if (ok) s->dirty[z][x] = 0; }
        if (ok) return changed;
        // This half is full of old versions: draw everything fresh into the other one.
        if (again) break;
        m->half ^= 1; m->used = 0; for (uint32_t i = 0; i < m->ndug; i++) s->dirty[m->dug[i] / BX][m->dug[i] % BX] = 1;
    }
    memset(s->dirty, 0, sizeof s->dirty); note(s, NOTE_FULL); return changed;
}

void dig_wake(State *s) { // after a load or a reload: find every brick again and redraw around it
    const World *w = &s->world;
    for (uint32_t n = 0; n < w->nbricks; n++) { uint32_t q = w->where[n]; int x = (int)(q % BX), z = (int)(q / BX % BX), y = (int)(q / BX / BX); s->brick[y][z][x] = (uint16_t)(n + 1);
        for (int e = 0; e < 4; e++) { int u = x - (e & 1), v = z - (e >> 1); if (u >= 0 && v >= 0) s->dirty[v][u] = 1; } }
}

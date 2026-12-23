// The shapes of everything that is placed in the world, each at up to three levels of detail.
#include "game.h"
#include "noise.h"
#include "models.h"
#include "world.h"
#include <string.h>

typedef struct { float x, y, z; } V3;
static inline V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static inline V3 add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 mul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline V3 mad(V3 a, V3 b, float k) { return v3(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k); }
static inline V3 lerp(V3 a, V3 b, float t) { return mad(mul(a, 1 - t), b, t); }
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 norm(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-9f ? mul(a, 1 / l) : v3(0, 1, 0); }

// ---- the builder: triangles go in, shared corners are found, and out comes a model ----
typedef struct { Mesh *m; Model *o; int lod; uint32_t v0; int full; } B;
#define TABLE 65536
static uint32_t table[TABLE]; // scratch while building

static void pt(B *b, V3 p, V3 n, uint32_t col, int mat, int extra) {
    Mesh *m = b->m; if (m->nv + 1 >= dyn_first(0) || m->nix + 1 >= ICAP) { b->full = 1; return; }
    Vtx v = {{p.x, p.y, p.z}, {(int8_t)lrintf(n.x * 127), (int8_t)lrintf(n.y * 127), (int8_t)lrintf(n.z * 127), (int8_t)mat}, {(uint8_t)(col >> 16), (uint8_t)(col >> 8), (uint8_t)col, (uint8_t)extra}};
    uint32_t w[5]; memcpy(w, &v, sizeof v); uint32_t h = (w[0] * 0x9e3779b1u ^ w[1] * 0x85ebca77u ^ w[2] * 0xc2b2ae3du ^ w[3] * 0x27d4eb2fu ^ w[4] * 0x165667b1u); h ^= h >> 15;
    for (h &= TABLE - 1; table[h]; h = (h + 1) & (TABLE - 1)) if (!memcmp(&m->v[table[h] - 1], &v, sizeof v)) { m->ix[m->nix++] = table[h] - 1; return; }
    if (m->nv - b->v0 < TABLE * 3 / 4) table[h] = m->nv + 1;
    m->v[m->nv] = v; m->ix[m->nix++] = m->nv++;
}
static void begin(B *b, Mesh *m, int id, float far0, float far1, float far2, float far3) { *b = (B){.m = m, .o = &m->model[id], .lod = -1, .v0 = m->nv}; b->o->far[0] = far0; b->o->far[1] = far1; b->o->far[2] = far2; b->o->far[3] = far3; if ((uint32_t)id >= m->nmodel) m->nmodel = (uint32_t)id + 1; }
static void level(B *b) { if (b->lod >= 0) b->o->lod[b->lod].count = b->m->nix - b->o->lod[b->lod].first; b->lod++; b->v0 = b->m->nv; memset(table, 0, sizeof table); if (b->lod < MLOD) b->o->lod[b->lod] = (Span){b->m->nix, 0}; } // closes the last level, opens the next
static int end(B *b) { b->o->lod[b->lod].count = b->m->nix - b->o->lod[b->lod].first; return b->full; }

static void tri(B *b, V3 p, V3 q, V3 r, uint32_t col, int mat) { V3 n = norm(cross(sub(q, p), sub(r, p))); pt(b, p, n, col, mat, 0); pt(b, q, n, col, mat, 0); pt(b, r, n, col, mat, 0); }
static uint32_t gray(float v) { int k = (int)clampf(v * 128, 0, 255); return (uint32_t)(k << 16 | k << 8 | k); }
static uint32_t warm(float v, float w) { int r = (int)clampf(v * 128 * (1 + w), 0, 255), g = (int)clampf(v * 128, 0, 255), l = (int)clampf(v * 128 * (1 - w * 1.6f), 0, 255); return (uint32_t)(r << 16 | g << 8 | l); } // w above 0 is yellower
static float r1(uint32_t *s) { *s = *s * 1664525u + 1013904223u; uint32_t h = *s; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 13; return (h >> 8) * 0x1p-24f; }
static float rr(uint32_t *s, float a, float b) { return a + (b - a) * r1(s); }

// ---- plants ----
static void trunk(B *b, V3 from, V3 to, float bend, float r0, float r1_, int sides, int parts, uint32_t c0, uint32_t c1, float flare) { // stacked rings, each a little wider at its foot
    V3 last[8], side = norm(cross(sub(to, from), v3(.3f, 0, 1)));
    for (int i = 0; i <= parts; i++) for (int step = 0; step < 2; step++) {
        if (i == parts && step) break;
        float t = (float)i / parts, r = mixf(r0, r1_, t) * (step ? flare : 1); V3 c = mad(lerp(from, to, t), side, bend * sinf(t * 3.1416f)), ring[8];
        for (int k = 0; k < sides; k++) { float a = 6.2832f * k / sides; ring[k] = add(c, v3(cosf(a) * r, 0, sinf(a) * r)); }
        if (!step && i) for (int k = 0; k < sides; k++) { int n = (k + 1) % sides; V3 u = norm(v3(ring[k].x - c.x, 0, ring[k].z - c.z)), w = norm(v3(ring[n].x - c.x, 0, ring[n].z - c.z)); uint32_t col = i & 1 ? c0 : c1;
            pt(b, last[k], u, col, MAT_SOLID, 0); pt(b, ring[k], u, col, MAT_SOLID, 0); pt(b, ring[n], w, col, MAT_SOLID, 0); pt(b, last[k], u, col, MAT_SOLID, 0); pt(b, ring[n], w, col, MAT_SOLID, 0); pt(b, last[n], w, col, MAT_SOLID, 0); }
        if (step || flare == 1) memcpy(last, ring, sizeof ring); else if (!i) memcpy(last, ring, sizeof ring);
    }
}

// One palm leaf: a rib that rises and falls, with leaflets that give it a saw-tooth edge.
static void frond(B *b, V3 at, float turn, float rise, float len, float wide, int parts, int jag, float bright, uint32_t *s) {
    V3 out = v3(cosf(turn), 0, sinf(turn)), side = v3(-out.z, 0, out.x), P[12]; float W[12]; float droop = rr(s, .78f, 1.02f);
    for (int i = 0; i <= parts; i++) { float t = (float)i / parts; P[i] = add(at, add(mul(out, len * (t - .16f * t * t)), v3(0, len * (rise * t - droop * t * t), 0))); W[i] = wide * powf(sinf(3.1416f * (.10f + .86f * t)), .75f); }
    for (int i = 0; i < parts; i++) for (int k = -1; k <= 1; k += 2) {
        V3 along = sub(P[i + 1], P[i]), o0 = mad(mad(P[i], along, jag ? .55f : 0), side, k * W[i]), o1 = mad(mad(P[i + 1], along, jag ? .85f : 0), side, k * W[i + 1] * (jag ? .82f : 1)); o0.y -= W[i] * .42f; o1.y -= W[i + 1] * .42f;
        float v = bright * (.72f + .42f * (i + .5f) / parts) * rr(s, .93f, 1.07f); V3 n = norm(add(norm(cross(sub(o0, P[i]), along)), v3(0, 0, 0))); if (n.y < 0) n = mul(n, -1); n = norm(add(n, v3(out.x * .25f, .55f, out.z * .25f)));
        uint32_t in = warm(v * .82f, .02f), ex = warm(v * 1.12f, .07f); int s0 = 40 + 150 * i / parts, s1 = 40 + 150 * (i + 1) / parts;
        pt(b, P[i], n, in, MAT_LEAF, s0); pt(b, P[i + 1], n, in, MAT_LEAF, s1); pt(b, o1, n, ex, MAT_LEAF, s1); if (i || !jag) { pt(b, P[i], n, in, MAT_LEAF, s0); pt(b, o1, n, ex, MAT_LEAF, s1); pt(b, o0, n, ex, MAT_LEAF, s0); }
    }
}
static void umbrella(B *b, V3 tip, float r, float drop, float light, float dark) { // five triangles that stand for a whole crown, far away
    for (int k = 0; k < 5; k++) { float a = 1.2566f * k, c = 1.2566f * (k + 1); V3 A = add(tip, v3(cosf(a) * r, -drop, sinf(a) * r)), C = add(tip, v3(cosf(c) * r, -drop, sinf(c) * r));
        pt(b, tip, v3(0, 1, 0), warm(light, .04f), MAT_LEAF, 60); pt(b, C, norm(v3(cosf(c), .7f, sinf(c))), warm(dark, 0), MAT_LEAF, 60); pt(b, A, norm(v3(cosf(a), .7f, sinf(a))), warm(dark, 0), MAT_LEAF, 60); }
}
static void star(B *b, V3 top, int n, float len, float wide, uint32_t *s) { // a palm's crown at a distance: every leaf is two triangles that hang
    for (int k = 0; k < n; k++) { float a = 6.2832f * k / n + rr(s, -.2f, .2f), l = len * rr(s, .85f, 1.1f), up = rr(s, .02f, .30f); V3 o = v3(cosf(a), 0, sinf(a)), q = v3(-o.z, 0, o.x), T = add(top, v3(o.x * l, -l * (.62f - up), o.z * l)), M = add(top, v3(o.x * l * .52f, l * up * .9f, o.z * l * .52f)), P = mad(M, q, wide), Q = mad(M, q, -wide), n0 = norm(v3(o.x * .4f, .9f, o.z * .4f)); P.y -= wide * .5f; Q.y -= wide * .5f; float v = rr(s, .86f, 1.08f);
        pt(b, top, n0, warm(v * .8f, .02f), MAT_LEAF, 40); pt(b, T, n0, warm(v * 1.05f, .06f), MAT_LEAF, 180); pt(b, P, n0, warm(v * 1.0f, .04f), MAT_LEAF, 110); pt(b, top, n0, warm(v * .66f, .02f), MAT_LEAF, 40); pt(b, Q, n0, warm(v * .80f, .03f), MAT_LEAF, 110); pt(b, T, n0, warm(v * .86f, .05f), MAT_LEAF, 180); }
}
static void palm(Mesh *m, int id, float tall, float lean, uint32_t seed) {
    B b; begin(&b, m, id, 95, 300, 800, 4000); const uint32_t C0 = 0xb87a48, C1 = 0x9c6238;
    for (int l = 0; l < 4; l++) {
        uint32_t s = seed; level(&b); V3 top = v3(lean, tall, lean * .3f); const int n = l == 0 ? 13 : l == 1 ? 9 : 6, parts = l == 0 ? 8 : l == 1 ? 3 : 1;
        if (l == 3) { umbrella(&b, add(top, v3(0, .9f, 0)), 3.3f, 1.7f, .90f, .52f); break; }
        trunk(&b, v3(0, -.5f, 0), top, .12f * tall * (lean > 1 ? 1 : .4f), l ? .30f : .34f, .19f, l == 0 ? 7 : 3, l == 0 ? 9 : l == 1 ? 2 : 1, C0, l ? C0 : C1, l ? 1 : 1.22f);
        if (l == 2) { star(&b, add(top, v3(0, .4f, 0)), 8, 4.3f, .95f, &s); continue; }
        for (int i = 0; i < n; i++) { int low = i % 2; float a = 6.2832f * (i + rr(&s, -.22f, .22f)) / n; frond(&b, add(top, v3(0, .05f, 0)), a, low ? rr(&s, .18f, .42f) : rr(&s, .72f, 1.0f), rr(&s, 3.7f, 4.7f) * (low ? 1.04f : .92f), l == 2 ? 1.0f : .74f, parts, l == 0, low ? .80f : 1.04f, &s); }
        if (l == 0) for (int i = 0; i < 4; i++) { V3 c = add(top, v3(cosf(i * 1.7f) * .32f, -.28f, sinf(i * 1.7f) * .32f)); static const float O[6][3] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}}; for (int f = 0; f < 4; f++) for (int u = 4; u < 6; u++) { const float *p = O[f], *q = O[(f + 1) % 4], *r = O[u]; V3 A = mad(c, v3(p[0], p[1], p[2]), .19f), C = mad(c, v3(q[0], q[1], q[2]), .19f), D = mad(c, v3(r[0], r[1], r[2]), .22f); if (u == 4) tri(&b, A, D, C, 0x7c5a2c, MAT_SOLID); else tri(&b, A, C, D, 0x6a4a24, MAT_SOLID); } }
    }
    b.o->r = 4.5f; b.o->top = tall + 3; end(&b);
}

static const float ICO[12][3] = {{-.5257f, .8507f, 0}, {.5257f, .8507f, 0}, {-.5257f, -.8507f, 0}, {.5257f, -.8507f, 0}, {0, -.5257f, .8507f}, {0, .5257f, .8507f}, {0, -.5257f, -.8507f}, {0, .5257f, -.8507f}, {.8507f, 0, -.5257f}, {.8507f, 0, .5257f}, {-.8507f, 0, -.5257f}, {-.8507f, 0, .5257f}};
static const uint8_t ICF[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
typedef struct { V3 c, r; } Lobe;
// A round mass of leaves. The normals point out from the whole crown, so it is lit as one soft shape.
static V3 crown_normal(V3 p, const Lobe *l, V3 mid) { V3 a = sub(p, l->c), n = norm(v3(a.x / l->r.x, a.y / l->r.y, a.z / l->r.z)); return norm(add(mul(n, .62f), mul(norm(sub(p, mid)), .55f))); }
static float crown_light(V3 p, float lo, float hi) { return .50f + .62f * ramp(lo, hi, p.y); } // dark underneath, bright on top
static void ball(B *b, const Lobe *l, V3 mid, float lo, float hi, float scale, float light, int split, uint32_t seed, int mat, int sway) {
    for (int f = 0; f < 20; f++) {
        V3 q[3]; for (int k = 0; k < 3; k++) { const float *p = ICO[ICF[f][k]]; q[k] = v3(p[0], p[1], p[2]); }
        if (!split && q[0].y + q[1].y + q[2].y < -1.55f) continue; // nobody sees the underside
        V3 h[6] = {q[0], q[1], q[2], norm(add(q[0], q[1])), norm(add(q[1], q[2])), norm(add(q[2], q[0]))}; static const uint8_t S[4][3] = {{0, 3, 5}, {3, 1, 4}, {5, 4, 2}, {3, 4, 5}};
        for (int t = 0; t < (split ? 4 : 1); t++) { if (split && h[S[t][0]].y + h[S[t][1]].y + h[S[t][2]].y < -1.7f) continue;
            for (int k = 0; k < 3; k++) { V3 d = h[split ? S[t][k] : k]; float w = scale * (.84f + .32f * rnd((int)lrintf(d.x * 90 + d.y * 41), (int)lrintf(d.z * 90 - d.y * 57), seed)); V3 p = add(l->c, v3(d.x * l->r.x * w, d.y * l->r.y * w, d.z * l->r.z * w)); float v = light * crown_light(p, lo, hi); pt(b, p, crown_normal(p, l, mid), warm(v, .05f * ramp(lo, hi, p.y)), mat, sway); } }
    }
}
static void leaves(B *b, const Lobe *l, V3 mid, float lo, float hi, int n, float size, float light, uint32_t *s) {
    for (int i = 0; i < n; i++) {
        float y = 1 - 1.55f * (i + .5f) / n, a = i * 2.39996f + r1(s) * .7f, q = sqrtf(fmaxf(1 - y * y, 0)), w = rr(s, .90f, 1.10f); V3 d = v3(cosf(a) * q, y, sinf(a) * q), p = add(l->c, v3(d.x * l->r.x * w, d.y * l->r.y * w, d.z * l->r.z * w));
        V3 n0 = crown_normal(p, l, mid), t = norm(cross(d, norm(v3(rr(s, -1, 1), rr(s, -1, 1), rr(s, -1, 1))))), u = cross(d, t); t = norm(mad(t, d, rr(s, -.15f, .75f))); u = norm(mad(u, d, rr(s, -.35f, .35f))); float z = size * rr(s, .75f, 1.25f), v = light * crown_light(p, lo, hi) * rr(s, .84f, 1.18f), y0 = rr(s, -.02f, .12f);
        V3 A = mad(p, t, -z * .55f), C = mad(p, t, z * .75f), D = mad(mad(p, u, z * .42f), t, .05f * z), E = mad(mad(p, u, -z * .42f), t, .05f * z); uint32_t c0 = warm(v * .92f, y0 * .5f), c1 = warm(v * 1.14f, y0), d0 = warm(v * .70f, y0 * .4f), d1 = warm(v * .92f, y0 * .8f); D = mad(D, d, z * .10f); E = mad(E, d, z * .10f);
        pt(b, A, n0, c0, MAT_LEAF, 120); pt(b, D, n0, c0, MAT_LEAF, 150); pt(b, C, n0, c1, MAT_LEAF, 180); pt(b, A, n0, d0, MAT_LEAF, 120); pt(b, C, n0, d1, MAT_LEAF, 180); pt(b, E, n0, d0, MAT_LEAF, 150);
    }
}
static void broadleaf(Mesh *m, int id, float tall, float wide, float flat, int nl, uint32_t seed, float size, uint32_t bark, float stem) {
    B b; begin(&b, m, id, tall > 3 ? 85 : 55, tall > 3 ? 380 : 190, tall > 3 ? 850 : 650, tall > 3 ? 4000 : 0); uint32_t s = seed; Lobe L[8]; const float base = tall * stem; V3 mid = v3(0, base + (tall - base) * .28f, 0);
    for (int i = 0; i < nl; i++) { float a = 6.2832f * i / fmaxf(nl - 1, 1) + rr(&s, -.3f, .3f), q = i ? wide * rr(&s, .46f, .60f) : 0, r = wide * (i ? rr(&s, .44f, .58f) : .62f), h = i ? rr(&s, .30f, .62f) : .68f; L[i] = (Lobe){v3(cosf(a) * q, base + (tall - base) * h, sinf(a) * q), v3(r, r * flat, r)}; }
    float lo = base - .1f * tall, hi = tall * 1.02f;
    for (int l = 0; l < (tall > 3 ? 4 : 3); l++) {
        level(&b); if (l == 3) { umbrella(&b, v3(0, tall * .97f, 0), wide * 1.12f, (tall - base) * .46f, 1.0f, .46f); break; }
        if (l < 2 && base > .6f) { trunk(&b, v3(0, -.6f, 0), v3(wide * .05f, base + (tall - base) * .4f, 0), tall * .02f, .055f * tall, .03f * tall, l ? 3 : 6, l ? 1 : 3, bark, bark, 1);
            if (!l) for (int i = 1; i < nl; i++) trunk(&b, v3(0, base * .72f, 0), L[i].c, 0, .026f * tall, .012f * tall, 3, 1, bark, bark, 1); }
        if (l == 0) for (int i = 0; i < nl; i++) { ball(&b, &L[i], mid, lo, hi, .90f, .66f, 0, seed + (uint32_t)i, MAT_CROWN, 110); leaves(&b, &L[i], mid, lo, hi, (int)(i ? 62 : 84), size * .80f, 1.02f, &s); }
        if (l == 1) for (int i = 0; i < nl; i += nl > 5 ? 2 : 1) ball(&b, &L[i], mid, lo, hi, 1.06f, 1.0f, 0, seed + (uint32_t)i, MAT_CROWN, 110);
        if (l == 2) { Lobe one = {v3(0, base + (tall - base) * .46f, 0), v3(wide * .98f, (tall - base) * .56f, wide * .98f)}; ball(&b, &one, mid, lo, hi, 1.02f, 1.0f, 0, seed, MAT_CROWN, 110); }
    }
    b.o->r = wide; b.o->top = tall; end(&b);
}
static void pine(Mesh *m, int id, float tall, float wide, uint32_t seed) {
    B b; begin(&b, m, id, 95, 420, 4000, 0);
    for (int l = 0; l < 3; l++) {
        uint32_t s = seed; level(&b); const int tiers = l == 0 ? 6 : l == 1 ? 3 : 1, sides = l == 0 ? 11 : l == 1 ? 6 : 5; if (l < 2) trunk(&b, v3(0, -.6f, 0), v3(0, tall * .3f, 0), 0, .036f * tall, .03f * tall, l ? 3 : 5, 1, 0x7a5538, 0x7a5538, 1);
        for (int i = 0; i < tiers; i++) { float t0 = (float)i / tiers, y0 = tall * (.13f + .80f * t0), y1 = tall * (.13f + .80f * fminf(t0 + 1.55f / tiers, 1.085f)), r = wide * (1 - t0 * .86f) * (l == 1 ? 1.02f : 1), roll = rr(&s, 0, 6); V3 tip = v3(rr(&s, -.05f, .05f), y1, rr(&s, -.05f, .05f));
            for (int k = 0; k < sides; k++) { float a0 = roll + 6.2832f * k / sides, a1 = roll + 6.2832f * (k + 1) / sides, am = (a0 + a1) / 2, rm = l ? r : r * .74f, wob = l ? 1 : rr(&s, .88f, 1.12f); V3 A = v3(cosf(a0) * r * wob, y0 - (l ? 0 : .05f * tall), sinf(a0) * r * wob), C = v3(cosf(a1) * r, y0 - (l ? 0 : .05f * tall), sinf(a1) * r), M = v3(cosf(am) * rm, y0 + .012f * tall, sinf(am) * rm);
                V3 na = norm(v3(cosf(a0), .62f, sinf(a0))), nc = norm(v3(cosf(a1), .62f, sinf(a1))), nm = norm(v3(cosf(am), .7f, sinf(am))); float v = .72f + .40f * t0; uint32_t dark = warm(v * .70f, 0), lit = warm(v * 1.10f, .03f), ct = warm(v * .92f, .02f);
                if (l) { pt(&b, A, na, lit, MAT_LEAF, 60); pt(&b, tip, nm, ct, MAT_LEAF, 120); pt(&b, C, nc, lit, MAT_LEAF, 60); }
                else { pt(&b, A, na, lit, MAT_LEAF, 90); pt(&b, tip, nm, dark, MAT_LEAF, 120); pt(&b, M, nm, dark, MAT_LEAF, 60); pt(&b, M, nm, dark, MAT_LEAF, 60); pt(&b, tip, nm, dark, MAT_LEAF, 120); pt(&b, C, nc, lit, MAT_LEAF, 90); } } }
    }
    b.o->r = wide; b.o->top = tall; end(&b);
}
static void fern(Mesh *m, int id, int n, float len, float rise, float wide, uint32_t seed) { // big leaves from one spot
    B b; begin(&b, m, id, 70, 190, 0, 0);
    for (int l = 0; l < 2; l++) { uint32_t s = seed; level(&b); for (int i = 0; i < (l ? n * 2 / 3 : n); i++) frond(&b, v3(0, .05f, 0), 6.2832f * i / (l ? n * 2 / 3 : n) + rr(&s, -.3f, .3f), rise * rr(&s, .8f, 1.25f), len * rr(&s, .75f, 1.15f), wide, l ? 2 : 5, 0, rr(&s, .8f, 1.08f), &s); }
    b.o->r = len * .7f; b.o->top = len * .6f; end(&b);
}

// ---- rocks: a block of stone cut by flat planes ----
static void cut_stone(B *b, const float (*pl)[4], int n, uint32_t seed, int mat, float bright) {
    for (int i = 0; i < n; i++) {
        V3 N = v3(pl[i][0], pl[i][1], pl[i][2]), u = norm(cross(N, fabsf(N.y) < .9f ? v3(0, 1, 0) : v3(1, 0, 0))), w = cross(N, u), poly[24]; int c = 4;
        for (int k = 0; k < 4; k++) poly[k] = add(mul(N, pl[i][3]), add(mul(u, (k == 0 || k == 3) ? 9 : -9), mul(w, k < 2 ? 9 : -9)));
        for (int j = 0; j < n && c; j++) { if (j == i) continue; V3 M = v3(pl[j][0], pl[j][1], pl[j][2]), out[24]; int k2 = 0;
            for (int k = 0; k < c; k++) { V3 p = poly[k], q = poly[(k + 1) % c]; float dp = dot(M, p) - pl[j][3], dq = dot(M, q) - pl[j][3]; if (dp <= 0 && k2 < 23) out[k2++] = p; if ((dp < 0) != (dq < 0) && fabsf(dp - dq) > 1e-7f && k2 < 23) out[k2++] = lerp(p, q, dp / (dp - dq)); }
            c = k2; memcpy(poly, out, sizeof(V3) * (size_t)c); }
        if (c < 3) continue;
        uint32_t col = gray(bright * mixf(.90f, 1.08f, rnd(i, 3, seed)));
        for (int k = 1; k + 1 < c; k++) { pt(b, poly[0], N, col, mat, 0); pt(b, poly[k + 1], N, col, mat, 0); pt(b, poly[k], N, col, mat, 0); }
    }
}
static void rock(Mesh *m, int id, float sx, float sy, float sz, int blocky, uint32_t seed) {
    B b; begin(&b, m, id, 130, 380, 1600, 0); float pl[22][4]; uint32_t s = seed; int n = 0;
    // The big faces come first, so the simple versions keep the same outline.
    static const float box[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}}, S[3] = {1, 1, 1};
    for (int i = 0; i < 20; i++) {
        V3 d; float r;
        if (i < 6) { d = norm(v3(box[i][0] + rr(&s, -.22f, .22f), box[i][1] + (i < 4 ? rr(&s, -.05f, .28f) : 0), box[i][2] + rr(&s, -.22f, .22f))); r = i == 5 ? .5f : rr(&s, .86f, 1.0f); }
        else { float a = i * 2.39996f + rr(&s, -.4f, .4f), y = i < 13 ? rr(&s, .25f, .85f) : rr(&s, -.2f, .95f); d = norm(v3(cosf(a), y, sinf(a))); r = blocky ? rr(&s, 1.02f, 1.24f) : rr(&s, .84f, 1.04f); }
        (void)S; V3 g = norm(v3(d.x / sx, d.y / sy, d.z / sz)); float k = 1 / sqrtf(d.x / sx * d.x / sx + d.y / sy * d.y / sy + d.z / sz * d.z / sz); pl[n][0] = g.x; pl[n][1] = g.y; pl[n][2] = g.z; pl[n++][3] = r * k;
    }
    static const int use[3] = {18, 11, 7}; for (int l = 0; l < 3; l++) { level(&b); cut_stone(&b, pl, use[l], seed, MAT_ROCK, 1); }
    b.o->r = fmaxf(sx, sz); b.o->top = sy; end(&b);
}

static void cloud(Mesh *m, int id, uint32_t seed) { // flat underneath, piled up on top. Seen from kilometres away.
    B b; begin(&b, m, id, 1e9f, 0, 0, 0); level(&b); uint32_t s = seed; const int n = 13;
    for (int i = 0; i < n; i++) { float t = (i + .5f) / n * 2 - 1, big = 1 - t * t * .80f, r = big * rr(&s, .22f, .40f); V3 c = v3(t * 1.02f, r * .42f + big * rr(&s, 0, .22f), rr(&s, -.24f, .24f));
        for (int f = 0; f < 20; f++) { V3 q[3]; for (int k = 0; k < 3; k++) { const float *p = ICO[ICF[f][k]]; q[k] = v3(p[0], p[1], p[2]); }
            V3 h[6] = {q[0], q[1], q[2], norm(add(q[0], q[1])), norm(add(q[1], q[2])), norm(add(q[2], q[0]))}; static const uint8_t S[4][3] = {{0, 3, 5}, {3, 1, 4}, {5, 4, 2}, {3, 4, 5}};
            for (int e = 0; e < 4; e++) for (int k = 0; k < 3; k++) { V3 d = h[S[e][k]], p = add(c, v3(d.x * r * 1.08f, d.y * r, d.z * r)); if (p.y < .02f) p.y = .02f + (p.y - .02f) * .10f; pt(&b, p, norm(v3(d.x, d.y + .15f, d.z)), gray(ramp(-.02f, .46f, p.y) * 1.9f), MAT_CLOUD, 0); } } }
    b.o->r = 1.3f; b.o->top = 1; end(&b);
}

static void isle(Mesh *m, int id, uint32_t seed, float flat) { // an island on the horizon: 1 wide, 1 tall
    B b; begin(&b, m, id, 1e9f, 0, 0, 0); level(&b); enum { N = 26 }; V3 g[N + 1][N + 1];
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) { float x = i * 2.f / N - 1, z = (j * 2.f / N - 1) * .6f, r = hypotf(x, z * 1.8f) + .35f * fbm(x * 1.7f, z * 1.7f, seed, 3), up = ramp(.98f, .30f, r), h = flat > 0 ? .30f * ramp(1, .72f, r) + .55f * ramp(.60f, .52f, r) * (.8f + .3f * noise(x * 3, z * 3, seed + 3)) + .15f * up : powf(up, 1.5f) * (.45f + .75f * ridges(x * 1.6f, z * 1.6f, seed + 5, 4)); g[j][i] = v3(x, r > 1 ? -.05f : h, z); }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) for (int k = 0; k < 2; k++) { V3 A = k ? g[j][i + 1] : g[j][i], C = k ? g[j + 1][i + 1] : g[j][i + 1], D = k ? g[j + 1][i] : g[j + 1][i]; if (A.y < -.04f && C.y < -.04f && D.y < -.04f) continue; V3 n = norm(cross(sub(D, A), sub(C, A))); float steep = sqrtf(n.x * n.x + n.z * n.z) / fmaxf(fabsf(n.y), 1e-3f); tri(&b, A, D, C, steep > 2.2f ? 0xff0000 : 0x00ff00, MAT_FAR); }
    b.o->r = 1; b.o->top = 1; end(&b);
}

static void pickaxe(Mesh *m) { // held in the hand, drawn by itself
    B b; begin(&b, m, M_HAND, 1e9f, 0, 0, 0); level(&b);
    #define BOX(x0, y0, z0, x1, y1, z1, col) do { V3 q[8]; for (int i = 0; i < 8; i++) q[i] = v3(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0); static const uint8_t F[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}}; for (int f = 0; f < 6; f++) { tri(&b, q[F[f][0]], q[F[f][1]], q[F[f][2]], col, MAT_HAND); tri(&b, q[F[f][0]], q[F[f][2]], q[F[f][3]], col, MAT_HAND); } } while (0)
    BOX(-.022f, -.42f, -.022f, .022f, .30f, .022f, 0x9a6a3c); BOX(-.035f, .26f, -.05f, .035f, .345f, .05f, 0x59626e);
    for (int k = -1; k <= 1; k += 2) { V3 a = v3(-.028f, .275f, k * .05f), c = v3(.028f, .275f, k * .05f), d = v3(.028f, .335f, k * .05f), e = v3(-.028f, .335f, k * .05f), t = v3(0, .20f, k * .34f), u = v3(0, .27f, k * .20f); (void)u; if (k > 0) { tri(&b, a, c, t, 0x4a525d, MAT_HAND); tri(&b, c, d, t, 0x8c97a3, MAT_HAND); tri(&b, d, e, t, 0xaab4be, MAT_HAND); tri(&b, e, a, t, 0x6d7782, MAT_HAND); } else { tri(&b, c, a, t, 0x4a525d, MAT_HAND); tri(&b, d, c, t, 0x8c97a3, MAT_HAND); tri(&b, e, d, t, 0xaab4be, MAT_HAND); tri(&b, a, e, t, 0x6d7782, MAT_HAND); } }
    #undef BOX
    end(&b);
}

void models_build(Mesh *m) {
    m->nv = m->nix = m->nmodel = 0; memset(m->model, 0, sizeof m->model);
    palm(m, M_PALM, 8.6f, 1.9f, 11); palm(m, M_PALM + 1, 7.0f, .5f, 23); palm(m, M_PALM + 2, 10.2f, 2.8f, 37);
    broadleaf(m, M_TREE, 8.4f, 4.3f, .74f, 6, 101, 1.15f, 0x7b5a42, .34f); broadleaf(m, M_TREE + 1, 10.6f, 4.0f, .86f, 6, 102, 1.15f, 0x8a6a4e, .40f); broadleaf(m, M_TREE + 2, 6.4f, 3.5f, .80f, 5, 103, 1.0f, 0x7b5a42, .30f);
    broadleaf(m, M_BUSH, 1.7f, 1.55f, .84f, 3, 111, .62f, 0x7b5a42, 0); broadleaf(m, M_BUSH + 1, 2.4f, 1.9f, .86f, 4, 112, .70f, 0x7b5a42, 0);
    broadleaf(m, M_ACACIA, 6.6f, 4.7f, .26f, 5, 121, .85f, 0x8b6a4c, .74f); broadleaf(m, M_ACACIA + 1, 5.0f, 3.6f, .30f, 4, 122, .80f, 0x8b6a4c, .70f);
    pine(m, M_PINE, 11.5f, 3.1f, 131); pine(m, M_PINE + 1, 8.6f, 2.6f, 132);
    fern(m, M_FERN, 9, 1.7f, .95f, .30f, 141); fern(m, M_FERN + 1, 8, 2.9f, 1.25f, .44f, 142);
    rock(m, M_ROCK, 1.5f, 1.05f, 1.2f, 0, 151); rock(m, M_ROCK + 1, 1.2f, 1.25f, 1.35f, 1, 152); rock(m, M_ROCK + 2, 1.9f, .8f, 1.3f, 1, 153); rock(m, M_ROCK + 3, 1.0f, 1.8f, 1.1f, 1, 154); rock(m, M_ROCK + 4, 1.3f, .9f, 1.5f, 0, 155);
    cloud(m, M_CLOUD, 161); cloud(m, M_CLOUD + 1, 172); cloud(m, M_CLOUD + 2, 183);
    isle(m, M_ISLE, 191, 1); isle(m, M_ISLE + 1, 192, 0); isle(m, M_ISLE + 2, 193, 0);
    pickaxe(m); m->hand = M_HAND; noise_build(m->noise); detail_build(m->detail);
}

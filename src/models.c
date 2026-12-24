// The shapes of everything that is placed in the world, each at up to three levels of detail.
#include "mesh.h"
#include "models.h"
#include "world.h"
#include <string.h>

#define TABLE 65536
static uint32_t table[TABLE]; // scratch while building: finds corners that were used before
void pt(B *b, V3 p, V3 n, uint32_t col, int mat, int extra) {
    Mesh *m = b->m; if (m->nv + 1 >= dyn_first(0) || m->nix + 1 >= ICAP) { b->full = 1; return; }
    Vtx v = {{p.x, p.y, p.z}, {(int8_t)lrintf(n.x * 127), (int8_t)lrintf(n.y * 127), (int8_t)lrintf(n.z * 127), (int8_t)mat}, {(uint8_t)(col >> 16), (uint8_t)(col >> 8), (uint8_t)col, (uint8_t)extra}};
    uint32_t w[5]; memcpy(w, &v, sizeof v); uint32_t h = (w[0] * 0x9e3779b1u ^ w[1] * 0x85ebca77u ^ w[2] * 0xc2b2ae3du ^ w[3] * 0x27d4eb2fu ^ w[4] * 0x165667b1u); h ^= h >> 15;
    for (h &= TABLE - 1; table[h]; h = (h + 1) & (TABLE - 1)) if (!memcmp(&m->v[table[h] - 1], &v, sizeof v)) { m->ix[m->nix++] = table[h] - 1; return; }
    if (m->nv - b->v0 < TABLE * 3 / 4) table[h] = m->nv + 1;
    m->v[m->nv] = v; m->ix[m->nix++] = m->nv++;
}
void begin(B *b, Mesh *m, int id, float far0, float far1, float far2, float far3) { *b = (B){.m = m, .o = &m->model[id], .lod = -1, .v0 = m->nv}; b->o->far[0] = far0; b->o->far[1] = far1; b->o->far[2] = far2; b->o->far[3] = far3; b->o->cast = 2; if ((uint32_t)id >= m->nmodel) m->nmodel = (uint32_t)id + 1; }
void level(B *b) { if (b->lod >= 0) b->o->lod[b->lod].count = b->m->nix - b->o->lod[b->lod].first; b->lod++; b->v0 = b->m->nv; memset(table, 0, sizeof table); if (b->lod < MLOD) b->o->lod[b->lod] = (Span){b->m->nix, 0}; } // closes the last level, opens the next
void fresh(B *b) { b->v0 = b->m->nv; memset(table, 0, sizeof table); }
void end(B *b) { b->o->lod[b->lod].count = b->m->nix - b->o->lod[b->lod].first; }

// ---- plants ----
// A round stem along a bent line, with roots that spread at its foot. style: 0 rough bark, 1 the rings of a palm.
static void stem(B *b, V3 from, V3 to, float bend, float r0, float r1_, float foot, int sides, int parts, uint32_t col, int style) {
    const V3 all = sub(to, from), side = norm(cross(all, v3(.3f, 0, 1))); const float len = sqrtf(dot(all, all)); V3 ring[2][12], out[2][12]; const V3 ref = fabsf(all.z) > .8f * len ? v3(1, 0, 0) : v3(0, 0, 1); uint32_t was = 0;
    for (int i = 0; i <= parts; i++) {
        const float t = powf((float)i / parts, foot > 0 ? 1.35f : 1), r = mixf(r0, r1_, t) + r0 * foot * expf(-t * len / (r0 * 2.4f)); const V3 c = mad(lerp(from, to, t), side, bend * sinf(t * 3.1416f)), dir = norm(mad(all, side, bend * 3.1416f * cosf(t * 3.1416f))), U = norm(cross(dir, ref)), W = cross(U, dir);
        for (int k = 0; k < sides; k++) { const float a = 6.2832f * k / sides, lump = 1 + (foot > 0 ? .22f * expf(-t * len / (r0 * 2)) * sinf(a * 3 + 1) : 0); const V3 n = add(mul(U, cosf(a)), mul(W, sinf(a))); ring[i & 1][k] = mad(c, n, r * lump); out[i & 1][k] = n; }
        const uint32_t now_ = dim(col, .72f + .28f * ramp(0, 1.2f, t * len)); if (i) for (int k = 0; k < sides; k++) { const int n = (k + 1) % sides, o = !(i & 1), e = i & 1;
            pt(b, ring[o][k], out[o][k], was, MAT_BARK, style); pt(b, ring[e][k], out[e][k], now_, MAT_BARK, style); pt(b, ring[e][n], out[e][n], now_, MAT_BARK, style); pt(b, ring[o][k], out[o][k], was, MAT_BARK, style); pt(b, ring[e][n], out[e][n], now_, MAT_BARK, style); pt(b, ring[o][n], out[o][n], was, MAT_BARK, style); }
        was = now_;
    }
}

// The rib of a big leaf: it leaves the crown at `up` radians and gravity bends it by `fall` on the way.
static void rib(V3 at, float turn, float up, float fall, float len, int parts, V3 *P) {
    P[0] = at; for (int i = 0; i < parts; i++) { const float e = up - fall * powf((i + .5f) / parts, 1.25f); P[i + 1] = add(P[i], mul(v3(cosf(turn) * cosf(e), sinf(e), sinf(turn) * cosf(e)), len / parts)); }
}
// Narrow leaflets on both sides of a rib, each with a bend in it. tint: above 0 is yellower, 2 is a dead brown leaf.
static void plume(B *b, const V3 *P, int parts, int per, float turn, float wide, float thick, float hang, float bright, float tint, uint32_t *s) {
    const V3 side = v3(-sinf(turn), 0, cosf(turn)); const int dead = tint > 1;
    for (int i = 0; i < parts; i++) {
        const V3 along = norm(sub(P[i + 1], P[i])); const uint32_t rc = dead ? 0x5a3a20 : warm(bright * 1.12f, .12f); const int s0 = 30 + 130 * i / parts, s1 = 30 + 130 * (i + 1) / parts; const float w0 = .035f * (1 - .7f * i / parts), w1 = .035f * (1 - .7f * (i + 1) / parts);
        pt(b, mad(P[i], side, w0), v3(0, 1, 0), rc, MAT_LEAF, s0); pt(b, mad(P[i + 1], side, w1), v3(0, 1, 0), rc, MAT_LEAF, s1); pt(b, mad(P[i + 1], side, -w1), v3(0, 1, 0), rc, MAT_LEAF, s1); pt(b, mad(P[i], side, w0), v3(0, 1, 0), rc, MAT_LEAF, s0); pt(b, mad(P[i + 1], side, -w1), v3(0, 1, 0), rc, MAT_LEAF, s1); pt(b, mad(P[i], side, -w0), v3(0, 1, 0), rc, MAT_LEAF, s0);
        for (int j = 0; j < per; j++) for (int k = -1; k <= 1; k += 2) {
            const float t = (i + (j + .5f + .15f * k) / per) / parts; if (t < .06f) continue; const V3 at = lerp(P[i], P[i + 1], (j + .5f + .15f * k) / per); const float L = wide * powf(sinf(3.1416f * (.10f + .80f * t)), .62f) * rr(s, .88f, 1.10f), sweep = .45f + .75f * t + rr(s, -.07f, .07f);
            const V3 d0 = norm(add(add(mul(side, k * cosf(sweep)), mul(along, sinf(sweep))), v3(0, .30f - .8f * hang, 0))), d1 = norm(add(d0, v3(0, -.45f - 1.1f * hang + rr(s, -.12f, .12f), 0))), M = mad(at, d0, L * .52f), T = mad(M, d1, L * .52f), u = mul(along, thick * (1 - .45f * t));
            V3 n = norm(cross(along, d0)); if (n.y < 0) n = mul(n, -1); n = norm(add(n, v3(0, .55f, 0))); const V3 n1 = norm(add(n, mul(d0, .55f))); const float v = bright * rr(s, .84f, 1.12f); const int sw = 40 + (int)(140 * t); const uint32_t c0 = dead ? dim(0x8a6034, v) : warm(v * .80f, tint * .5f), c1 = dead ? dim(0xa87a44, v) : warm(v, tint), c2 = dead ? dim(0xb88a50, v) : warm(v * 1.16f, tint + .05f);
            pt(b, sub(at, u), n, c0, MAT_LEAF, sw); pt(b, add(at, u), n, c0, MAT_LEAF, sw); pt(b, mad(M, u, .85f), n1, c1, MAT_LEAF, sw + 25); pt(b, sub(at, u), n, c0, MAT_LEAF, sw); pt(b, mad(M, u, .85f), n1, c1, MAT_LEAF, sw + 25); pt(b, mad(M, u, -.85f), n1, c1, MAT_LEAF, sw + 25); pt(b, mad(M, u, -.85f), n1, c1, MAT_LEAF, sw + 25); pt(b, mad(M, u, .85f), n1, c1, MAT_LEAF, sw + 25); pt(b, T, n1, c2, MAT_LEAF, sw + 45);
        }
    }
}
// The same leaf as one sheet, folded along its rib. jag: a saw-tooth edge that stands for the leaflets.
static void frond(B *b, const V3 *P, int parts, float turn, float wide, float fold, int jag, float bright, float tint, uint32_t *s) {
    const V3 side = v3(-sinf(turn), 0, cosf(turn)); float W[12]; for (int i = 0; i <= parts; i++) W[i] = wide * powf(sinf(3.1416f * (.08f + .89f * i / parts)), .7f);
    for (int i = 0; i < parts; i++) for (int k = -1; k <= 1; k += 2) {
        const V3 along = sub(P[i + 1], P[i]); V3 o0 = mad(mad(P[i], along, jag ? .50f : 0), side, k * W[i]), o1 = mad(mad(P[i + 1], along, jag ? .85f : 0), side, k * W[i + 1] * (jag ? .86f : 1)); o0.y -= W[i] * fold; o1.y -= W[i + 1] * fold;
        const float v = bright * (jag ? rr(s, .92f, 1.08f) : 1), t0 = (float)i / parts, t1 = (i + 1.f) / parts; V3 n = norm(cross(sub(o0, P[i]), along)); if (n.y < 0) n = mul(n, -1); n = norm(add(n, v3(0, .6f, 0)));
        const uint32_t in = warm(v * .86f, tint * .5f), ex = warm(v * 1.08f, tint); const int s0 = 40 + (int)(150 * t0), s1 = 40 + (int)(150 * t1);
        pt(b, P[i], n, in, MAT_LEAF, s0); pt(b, P[i + 1], n, in, MAT_LEAF, s1); pt(b, o1, n, ex, MAT_LEAF, s1); pt(b, P[i], n, in, MAT_LEAF, s0); pt(b, o1, n, ex, MAT_LEAF, s1); pt(b, o0, n, ex, MAT_LEAF, s0);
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
static void nut(B *b, V3 c, float r, uint32_t col);
static void palm(Mesh *m, int id, float tall, float lean, uint32_t seed) { // a coconut palm
    B b; begin(&b, m, id, 38, 105, 290, 700); b.o->far[4] = 4000; b.o->cast = 3; const uint32_t TRUNK = 0xa58c6c;
    for (int l = 0; l < 5; l++) {
        uint32_t s = seed; level(&b); const V3 top = v3(lean, tall, lean * .3f); const float bend = -.13f * tall * (lean > 1 ? 1 : .35f);
        if (l == 4) { umbrella(&b, add(top, v3(0, .9f, 0)), 3.3f, 1.7f, .90f, .52f); break; }
        stem(&b, v3(0, -.5f, 0), top, bend, .19f, .115f, l > 1 ? 0 : .9f, l == 0 ? 10 : l == 1 ? 5 : 3, l == 0 ? 14 : l == 1 ? 5 : l == 2 ? 2 : 1, TRUNK, 1);
        if (l == 3) { star(&b, add(top, v3(0, .4f, 0)), 8, 4.3f, .95f, &s); continue; }
        const int n = l == 0 ? 21 : l == 1 ? 15 : 9, parts = l == 0 ? 8 : l == 1 ? 5 : 2;
        for (int i = 0; i < n; i++) { // the youngest leaves stand up in the middle, the oldest hang
            const float age = (i + .5f) / n, a = i * 2.39996f + rr(&s, -.16f, .16f), len = rr(&s, 3.7f, 4.6f) * (.72f + .34f * ramp(0, .3f, age)); V3 P[12]; rib(add(top, v3(cosf(a) * .10f, .22f - .30f * age, sinf(a) * .10f)), a, 1.32f - 1.55f * powf(age, .85f), 1.05f + .45f * age, len, parts, P);
            const float light = .90f - .26f * age, tint = .05f - .05f * age; if (l == 0) plume(&b, P, parts, 3, a, .98f, .075f, .15f + .5f * age, i > n - 3 ? .9f : light, i > n - 3 && seed != 23 ? 2 : tint, &s); else if (l == 1) plume(&b, P, parts, 2, a, .98f, .15f, .15f + .5f * age, light * .94f, tint, &s); else frond(&b, P, parts, a, .52f, .45f + .5f * age, 0, light * .90f, tint * .6f, &s); }
        if (l == 0) for (int i = 0; i < 7; i++) nut(&b, add(top, v3(cosf(i * 2.4f) * .24f, -.20f - .11f * (i % 3), sinf(i * 2.4f) * .24f)), .135f, i % 3 ? 0x7d8a34 : 0x8a6234);
    }
    b.o->r = 4.5f; b.o->top = tall + 3; end(&b);
}

static const float ICO[12][3] = {{-.5257f, .8507f, 0}, {.5257f, .8507f, 0}, {-.5257f, -.8507f, 0}, {.5257f, -.8507f, 0}, {0, -.5257f, .8507f}, {0, .5257f, .8507f}, {0, -.5257f, -.8507f}, {0, .5257f, -.8507f}, {.8507f, 0, -.5257f}, {.8507f, 0, .5257f}, {-.8507f, 0, -.5257f}, {-.8507f, 0, .5257f}};
static const uint8_t ICF[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
static void nut(B *b, V3 c, float r, uint32_t col) { for (int f = 0; f < 20; f++) for (int k = 0; k < 3; k++) { const float *p = ICO[ICF[f][k]]; const V3 n = v3(p[0], p[1], p[2]); pt(b, mad(c, n, r), n, dim(col, .8f + .25f * n.y), MAT_SOLID, 0); } }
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
// Single leaves on the outside of a crown. Those inside another lobe are left out: nobody would see them.
static void leaves(B *b, const Lobe *L, int nl, int me, V3 mid, float lo, float hi, int n, float size, float light, uint32_t *s) {
    const Lobe *l = &L[me];
    for (int i = 0; i < n; i++) {
        const float y = 1 - 1.62f * (i + .5f) / n, a = i * 2.39996f + r1(s) * .7f, q = sqrtf(fmaxf(1 - y * y, 0)), w = rr(s, .86f, 1.10f); const V3 d = v3(cosf(a) * q, y, sinf(a) * q), p = add(l->c, v3(d.x * l->r.x * w, d.y * l->r.y * w, d.z * l->r.z * w));
        const V3 n0 = crown_normal(p, l, mid), t0 = norm(cross(d, norm(v3(rr(s, -1, 1), rr(s, -1, 1), rr(s, -1, 1))))), u0 = cross(d, t0), t = norm(add(mad(t0, d, rr(s, -.1f, .9f)), v3(0, -.25f, 0))), u = norm(mad(u0, d, rr(s, -.5f, .5f))); const float z = size * rr(s, .72f, 1.25f), v = light * crown_light(p, lo, hi) * rr(s, .86f, 1.14f), y0 = rr(s, -.02f, .09f);
        int hidden = 0; for (int k = 0; k < nl; k++) if (k != me) { const V3 e = sub(p, L[k].c); const float ex = e.x / L[k].r.x, ey = e.y / L[k].r.y, ez = e.z / L[k].r.z; hidden |= ex * ex + ey * ey + ez * ez < .72f; } if (hidden) continue;
        const V3 A = mad(p, t, -z * .55f), C = mad(p, t, z * .70f), D = mad(mad(p, u, z * .27f), t, -z * .08f), E = mad(mad(p, u, -z * .27f), t, -z * .08f); const uint32_t c0 = warm(v * .80f, y0 * .4f), c1 = warm(v * 1.16f, y0), c2 = warm(v * .98f, y0 * .8f);
        pt(b, A, n0, c0, MAT_LEAF, 120); pt(b, D, n0, c2, MAT_LEAF, 150); pt(b, C, n0, c1, MAT_LEAF, 180); pt(b, A, n0, c0, MAT_LEAF, 120); pt(b, C, n0, c1, MAT_LEAF, 180); pt(b, E, n0, c2, MAT_LEAF, 150);
    }
}
static void broadleaf(Mesh *m, int id, float tall, float wide, float flat, int nl, uint32_t seed, float size, uint32_t bark, float stem_) {
    const float near = id >= M_CLOVE ? .70f : 1; const int big = tall > 3; B b; begin(&b, m, id, (big ? 30 : 20) * near, (big ? 76 : 48) * near, (big ? 330 : 170) * near, big ? 750 : 600); if (big) b.o->far[4] = 4000; b.o->cast = 3;
    uint32_t s = seed; Lobe L[10]; const float base = tall * stem_; const V3 mid = v3(0, base + (tall - base) * .28f, 0);
    for (int i = 0; i < nl; i++) { float a = 6.2832f * i / fmaxf(nl - 1, 1) + rr(&s, -.3f, .3f), q = i ? wide * rr(&s, .46f, .62f) : 0, r = wide * (i ? rr(&s, .38f, .56f) : .60f), h = i ? rr(&s, .28f, .66f) : .68f; L[i] = (Lobe){v3(cosf(a) * q, base + (tall - base) * h, sinf(a) * q), v3(r, r * flat, r)}; }
    const float lo = base - .1f * tall, hi = tall * 1.02f; const uint32_t kept = s;
    for (int l = 0; l < (big ? 5 : 4); l++) {
        s = kept; level(&b); if (l == 4) { umbrella(&b, v3(0, tall * .97f, 0), wide * 1.12f, (tall - base) * .46f, 1.0f, .46f); break; }
        if (l < 3 && base > .6f) { const V3 fork = v3(wide * .04f, base * .80f, wide * .02f); stem(&b, v3(0, -.6f, 0), fork, tall * .012f, .040f * tall, .030f * tall, l < 2 ? .75f : 0, l == 0 ? 9 : l == 1 ? 6 : 3, l == 0 ? 7 : l == 1 ? 3 : 1, bark, 0);
            if (l < 2) for (int i = 0; i < nl; i++) stem(&b, add(fork, v3(0, -.05f * tall, 0)), mad(L[i].c, v3(0, 1, 0), -.25f * L[i].r.y), (i & 1 ? .03f : -.03f) * tall, .021f * tall, .009f * tall, 0, l ? 3 : 5, l ? 1 : 3, bark, 0); }
        if (l < 2) for (int i = 0; i < nl; i++) { ball(&b, &L[i], mid, lo, hi, l ? .88f : .86f, l ? .82f : .70f, !l, seed + (uint32_t)i, MAT_CROWN, 110); leaves(&b, L, nl, i, mid, lo, hi, (int)((l ? 120 : 560) * (i ? 1 : 1.35f) * (big ? 1 : .60f)), size * (l ? .50f : .27f), 1.0f, &s); }
        if (l == 2) for (int i = 0; i < nl; i += nl > 5 ? 2 : 1) ball(&b, &L[i], mid, lo, hi, 1.06f, 1.0f, 0, seed + (uint32_t)i, MAT_CROWN, 110);
        if (l == 3) { Lobe one = {v3(0, base + (tall - base) * .46f, 0), v3(wide * .98f, (tall - base) * .56f, wide * .98f)}; ball(&b, &one, mid, lo, hi, 1.02f, 1.0f, 0, seed, MAT_CROWN, 110); }
    }
    b.o->r = wide; b.o->top = tall; end(&b);
}
static void pine(Mesh *m, int id, float tall, float wide, uint32_t seed) {
    B b; begin(&b, m, id, 42, 120, 420, 4000); b.o->cast = 2;
    { uint32_t s = seed; level(&b); stem(&b, v3(0, -.6f, 0), v3(0, tall * .96f, 0), 0, .026f * tall, .004f * tall, .6f, 8, 6, 0x7a5538, 0); // up close: whorls of drooping branches
      for (int i = 0; i < 18; i++) { const float t = i / 18.f, r = wide * powf(1 - t * .90f, .85f); const int k = 11 - i * 6 / 18; for (int j = 0; j < k; j++) { V3 P[12]; const float a = 6.2832f * j / k + i * .77f + rr(&s, -.15f, .15f), y = tall * (.13f + .83f * t) + rr(&s, -.1f, .1f); rib(v3(0, y, 0), a, .05f + 1.0f * t, .75f - .3f * t, r * rr(&s, .88f, 1.12f), 4, P); frond(&b, P, 4, a, .34f * r + .10f, .55f, 1, (.66f + .42f * t) * rr(&s, .9f, 1.1f), .03f, &s); } } }
    for (int l = 0; l < 3; l++) {
        uint32_t s = seed; level(&b); const int tiers = l == 0 ? 6 : l == 1 ? 3 : 1, sides = l == 0 ? 11 : l == 1 ? 6 : 5; if (l < 2) stem(&b, v3(0, -.6f, 0), v3(0, tall * .3f, 0), 0, .030f * tall, .024f * tall, l ? 0 : .6f, l ? 3 : 8, l ? 1 : 4, 0x7a5538, 0);
        for (int i = 0; i < tiers; i++) { float t0 = (float)i / tiers, y0 = tall * (.13f + .80f * t0), y1 = tall * (.13f + .80f * fminf(t0 + 1.55f / tiers, 1.085f)), r = wide * (1 - t0 * .86f) * (l == 1 ? 1.02f : 1), roll = rr(&s, 0, 6); V3 tip = v3(rr(&s, -.05f, .05f), y1, rr(&s, -.05f, .05f));
            for (int k = 0; k < sides; k++) { float a0 = roll + 6.2832f * k / sides, a1 = roll + 6.2832f * (k + 1) / sides, am = (a0 + a1) / 2, rm = l ? r : r * .74f, wob = l ? 1 : rr(&s, .88f, 1.12f); V3 A = v3(cosf(a0) * r * wob, y0 - (l ? 0 : .05f * tall), sinf(a0) * r * wob), C = v3(cosf(a1) * r, y0 - (l ? 0 : .05f * tall), sinf(a1) * r), M = v3(cosf(am) * rm, y0 + .012f * tall, sinf(am) * rm);
                V3 na = norm(v3(cosf(a0), .62f, sinf(a0))), nc = norm(v3(cosf(a1), .62f, sinf(a1))), nm = norm(v3(cosf(am), .7f, sinf(am))); float v = .72f + .40f * t0; uint32_t dark = warm(v * .70f, 0), lit = warm(v * 1.10f, .03f), ct = warm(v * .92f, .02f);
                if (l) { pt(&b, A, na, lit, MAT_LEAF, 60); pt(&b, tip, nm, ct, MAT_LEAF, 120); pt(&b, C, nc, lit, MAT_LEAF, 60); }
                else { pt(&b, A, na, lit, MAT_LEAF, 90); pt(&b, tip, nm, dark, MAT_LEAF, 120); pt(&b, M, nm, dark, MAT_LEAF, 60); pt(&b, M, nm, dark, MAT_LEAF, 60); pt(&b, tip, nm, dark, MAT_LEAF, 120); pt(&b, C, nc, lit, MAT_LEAF, 90); } } }
    }
    b.o->r = wide; b.o->top = tall; end(&b);
}
static void fern(Mesh *m, int id, int n, float len, float rise, float wide, uint32_t seed, int banana) { // big leaves from one spot. banana: whole broad ones, otherwise feathered
    B b; begin(&b, m, id, 24, 70, 190, 0); b.o->cast = 2;
    for (int l = 0; l < 3; l++) { uint32_t s = seed; level(&b); const int k = l == 2 ? n * 2 / 3 : n, parts = l == 0 ? 7 : l == 1 ? 4 : 2; if (banana && l < 2) stem(&b, v3(0, -.2f, 0), v3(.05f, len * .30f, 0), 0, .10f, .07f, 0, l ? 4 : 7, 2, 0x7f8f45, 1);
        for (int i = 0; i < k; i++) { V3 P[12]; const float a = 2.39996f * i + rr(&s, -.2f, .2f), age = (i + .5f) / k; rib(v3(0, banana ? len * .28f : .05f, 0), a, (1.45f - .75f * age) * rise, 1.0f + .7f * age, len * rr(&s, .78f, 1.12f), parts, P); if (l == 0 && !banana) plume(&b, P, parts, 2, a, wide, .055f, .10f, rr(&s, .85f, 1.08f), .04f, &s); else frond(&b, P, parts, a, wide * (banana ? 1 : .85f), .35f, 0, rr(&s, .84f, 1.08f), .06f, &s); } }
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
        else { float a = i * 2.39996f + rr(&s, -.4f, .4f), y = i < 13 ? rr(&s, .25f, .85f) : rr(&s, -.2f, .95f); d = norm(v3(cosf(a), y, sinf(a))); r = blocky ? rr(&s, .96f, 1.16f) : rr(&s, .84f, 1.04f); }
        (void)S; V3 g = norm(v3(d.x / sx, d.y / sy, d.z / sz)); float k = 1 / sqrtf(d.x / sx * d.x / sx + d.y / sy * d.y / sy + d.z / sz * d.z / sz); pl[n][0] = g.x; pl[n][1] = g.y; pl[n][2] = g.z; pl[n++][3] = r * k;
    }
    static const int use[3] = {18, 11, 7}; for (int l = 0; l < 3; l++) { level(&b); cut_stone(&b, pl, use[l], seed, MAT_ROCK, 1); }
    b.o->r = fmaxf(sx, sz); b.o->top = sy; end(&b);
}

static void peak(Mesh *m, int id, uint32_t seed) { // a mountain on the globe: ridges and gullies, and a cap in the second colour
    B b; begin(&b, m, id, 1e9f, 0, 0, 0); level(&b); uint32_t s = seed; enum { K = 14 }; V3 ring[4][K]; static const float H[4] = {-.10f, .34f, .66f, 1.0f}, R[4] = {.95f, .60f, .30f, 0};
    for (int i = 0; i < 4; i++) for (int k = 0; k < K; k++) { const float a = 6.2832f * k / K + (i & 1) * .12f, ridge = k & 1 ? 1.12f : .80f, r = R[i] * mixf(1, ridge, i == 0 ? .6f : 1) * rr(&s, .90f, 1.10f); ring[i][k] = v3(cosf(a) * r, H[i] + (i == 1 || i == 2 ? (k & 1 ? .07f : -.05f) + rr(&s, -.03f, .03f) : 0), sinf(a) * r); if (i == 3) ring[i][k] = v3(.03f, 1, .02f); }
    for (int i = 0; i < 3; i++) for (int k = 0; k < K; k++) { const int n = (k + 1) % K; const V3 q[4] = {ring[i][k], ring[i + 1][k], ring[i + 1][n], ring[i][n]}; for (int t = 0; t < (i == 2 ? 1 : 2); t++) { const V3 A = q[0], C = q[t + 1], D = i == 2 ? q[3] : q[t + 2]; V3 N = norm(cross(sub(C, A), sub(D, A))); if (N.y < 0) N = mul(N, -1); const int cap = i == 2; const uint32_t g = gray((cap ? 1.04f : .92f) * rr(&s, .90f, 1.10f)); pt(&b, A, N, g, cap ? MAT_TRIM : MAT_ROCK, 0); pt(&b, C, N, g, cap ? MAT_TRIM : MAT_ROCK, 0); pt(&b, D, N, g, cap ? MAT_TRIM : MAT_ROCK, 0); } }
    b.o->r = 1.1f; b.o->top = 1; end(&b);
}
static void crystal(Mesh *m, int id, uint32_t seed) { // a heap of six-sided crystals that lean outwards
    B b; begin(&b, m, id, 1e9f, 0, 0, 0); level(&b); uint32_t s = seed;
    for (int i = 0; i < 7; i++) { const float a = i * 2.39996f + rr(&s, -.3f, .3f), out = i ? rr(&s, .22f, .42f) : 0, tall = i ? rr(&s, .36f, .70f) : 1, r = i ? rr(&s, .10f, .15f) : .19f, lean = i ? .55f : .06f; const V3 foot = v3(cosf(a) * out, -.12f, sinf(a) * out), up = norm(v3(cosf(a) * lean, 1, sinf(a) * lean)), U = norm(cross(up, v3(.3f, 0, 1))), W = cross(U, up), tip = mad(foot, up, tall + .12f);
        for (int k = 0; k < 6; k++) { const float a0 = 1.0472f * k, a1 = 1.0472f * (k + 1), am = (a0 + a1) / 2; const V3 d0 = add(mul(U, cosf(a0)), mul(W, sinf(a0))), d1 = add(mul(U, cosf(a1)), mul(W, sinf(a1))), n = add(mul(U, cosf(am)), mul(W, sinf(am))), A = mad(foot, d0, r * .8f), C = mad(foot, d1, r * .8f), top = mad(foot, up, (tall + .12f) * .74f), D = mad(top, d0, r), F = mad(top, d1, r), nt = norm(add(n, mul(up, .7f))); const uint32_t lo = gray(.40f + .10f * (k & 1)), hi = gray(.78f + .14f * (k & 1)), end_ = gray(1.05f + .16f * (k & 1));
            pt(&b, A, n, lo, MAT_GLOW, 0); pt(&b, D, n, hi, MAT_GLOW, 0); pt(&b, F, n, hi, MAT_GLOW, 0); pt(&b, A, n, lo, MAT_GLOW, 0); pt(&b, F, n, hi, MAT_GLOW, 0); pt(&b, C, n, lo, MAT_GLOW, 0); pt(&b, D, nt, end_, MAT_GLOW, 0); pt(&b, tip, nt, end_, MAT_GLOW, 0); pt(&b, F, nt, end_, MAT_GLOW, 0); } }
    b.o->r = 1; b.o->top = 1; end(&b);
}
static void cloud(Mesh *m, int id, uint32_t seed) { // flat underneath, piled up on top. Seen from kilometres away.
    B b; begin(&b, m, id, 1e9f, 0, 0, 0); level(&b); uint32_t s = seed; const int n = 26;
    for (int i = 0; i < n; i++) { const int small = i >= 11; float t = small ? rr(&s, -.92f, .92f) : (i + .5f) / 11 * 2 - 1, big = 1 - t * t * .80f, r = big * (small ? rr(&s, .10f, .19f) : rr(&s, .24f, .38f)); V3 c = v3(t * 1.02f, small ? big * rr(&s, .12f, .52f) : r * .42f + big * rr(&s, 0, .16f), rr(&s, -.26f, .26f));
        for (int f = 0; f < 20; f++) { V3 q[3]; for (int k = 0; k < 3; k++) { const float *p = ICO[ICF[f][k]]; q[k] = v3(p[0], p[1], p[2]); }
            V3 h[6] = {q[0], q[1], q[2], norm(add(q[0], q[1])), norm(add(q[1], q[2])), norm(add(q[2], q[0]))}; static const uint8_t S[4][3] = {{0, 3, 5}, {3, 1, 4}, {5, 4, 2}, {3, 4, 5}};
            for (int e = 0; e < (small ? 1 : 4); e++) for (int k = 0; k < 3; k++) { V3 d = small ? q[k] : h[S[e][k]], p = add(c, v3(d.x * r * 1.08f, d.y * r, d.z * r)); const int low = p.y < .03f; if (low) p.y = .03f; pt(&b, p, low ? v3(0, -.6f, 0) : norm(add(mul(d, .38f), mul(norm(v3(p.x * .8f, p.y * 1.6f - .10f, p.z * 2.2f)), .85f))), low ? 0 : gray(ramp(-.02f, .46f, p.y) * 1.9f), MAT_CLOUD, 0); } } }
    b.o->r = 1.3f; b.o->top = 1; end(&b);
}

static void isle(Mesh *m, int id, uint32_t seed, float flat) { // an island on the horizon: 1 wide, 1 tall
    B b; begin(&b, m, id, 1e9f, 0, 0, 0); level(&b); enum { N = 26 }; V3 g[N + 1][N + 1];
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) { float x = i * 2.f / N - 1, z = (j * 2.f / N - 1) * .6f, r = hyp(x, z * 1.8f) + .35f * fbm(x * 1.7f, z * 1.7f, seed, 3), up = ramp(.98f, .30f, r), h = flat > 0 ? .30f * ramp(1, .72f, r) + .55f * ramp(.60f, .52f, r) * (.8f + .3f * noise(x * 3, z * 3, seed + 3)) + .15f * up : powf(up, 1.5f) * (.45f + .75f * ridges(x * 1.6f, z * 1.6f, seed + 5, 4)); g[j][i] = v3(x, r > 1 ? -.05f : h, z); }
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
    broadleaf(m, M_TREE, 8.4f, 4.3f, .74f, 8, 101, 1.15f, 0x7b5a42, .34f); broadleaf(m, M_TREE + 1, 10.6f, 4.0f, .86f, 8, 102, 1.15f, 0x8a6a4e, .40f); broadleaf(m, M_TREE + 2, 6.4f, 3.5f, .80f, 7, 103, 1.0f, 0x7b5a42, .30f);
    broadleaf(m, M_BUSH, 1.7f, 1.55f, .84f, 3, 111, .62f, 0x7b5a42, 0); broadleaf(m, M_BUSH + 1, 2.4f, 1.9f, .86f, 4, 112, .70f, 0x7b5a42, 0);
    broadleaf(m, M_ACACIA, 6.6f, 4.7f, .26f, 5, 121, .85f, 0x8b6a4c, .74f); broadleaf(m, M_ACACIA + 1, 5.0f, 3.6f, .30f, 4, 122, .80f, 0x8b6a4c, .70f);
    broadleaf(m, M_CLOVE, 7.6f, 2.5f, 1.25f, 5, 201, .95f, 0x8f7a62, .16f); broadleaf(m, M_CLOVE + 1, 6.2f, 2.2f, 1.2f, 4, 202, .90f, 0x8f7a62, .16f); broadleaf(m, M_MANGROVE, 4.6f, 3.3f, .62f, 5, 211, .85f, 0x6b5340, .30f); broadleaf(m, M_MANGROVE + 1, 3.4f, 2.6f, .66f, 4, 212, .80f, 0x6b5340, .26f);
    pine(m, M_PINE, 11.5f, 3.1f, 131); pine(m, M_PINE + 1, 8.6f, 2.6f, 132);
    fern(m, M_FERN, 11, 1.6f, .85f, .34f, 141, 0); fern(m, M_FERN + 1, 9, 2.7f, 1.0f, .36f, 142, 1);
    rock(m, M_ROCK, 1.5f, 1.05f, 1.2f, 0, 151); rock(m, M_ROCK + 1, 1.2f, 1.25f, 1.35f, 1, 152); rock(m, M_ROCK + 2, 1.9f, .8f, 1.3f, 1, 153); rock(m, M_ROCK + 3, 1.0f, 1.8f, 1.1f, 1, 154); rock(m, M_ROCK + 4, 1.3f, .9f, 1.5f, 0, 155);
    cloud(m, M_CLOUD, 161); cloud(m, M_CLOUD + 1, 172); cloud(m, M_CLOUD + 2, 183);
    peak(m, M_PEAK, 301); peak(m, M_PEAK + 1, 302); crystal(m, M_CRYSTAL, 311); crystal(m, M_CRYSTAL + 1, 312);
    isle(m, M_ISLE, 191, 1); isle(m, M_ISLE + 1, 192, 0); isle(m, M_ISLE + 2, 193, 0);
    pickaxe(m); m->hand = M_HAND; built_build(m); noise_build(m->noise); detail_build(m->detail);
}

// Smooth shapes: bodies, limbs, barrels, tyres, sacks and clouds. All of them are rings of points joined by a skin that is lit as if it were round.
#pragma once
#include "parts.h"

typedef struct { float x, y, w, up, down, e; } Ring;    // one slice of a body: its middle, half as wide, how far up and down, and how square (2 is round)
typedef uint32_t (*Paint)(int ring, float up, int *mat); // the colour of a piece: up runs from -1 under the belly to 1 on the back

static const uint32_t *soft_;                     // when set: a colour for each point instead of each piece
static uint32_t frame_ = 0x2b2f33;                 // what holds the panes of a glass dome
static V3 org_; static float cos_ = 1, sin_ = 0;    // where the next pieces stand and which way they look
static inline void stand(float x, float y, float z, float turn) { org_ = v3(x, y, z); cos_ = cosf(turn); sin_ = sinf(turn); }
static inline V3 turned_(V3 p) { return v3(p.x * cos_ - p.z * sin_, p.y, p.x * sin_ + p.z * cos_); }
static inline V3 there(V3 p) { return add(org_, turned_(p)); }
static inline void strut(B *b, V3 p, V3 q, float w, float h, uint32_t col, int mat) { beam(b, there(p), there(q), w, h, col, mat); }

// A smooth skin over nu slices of nv points. c: the middle of each slice, from there it knows which way is out.
static inline void skin(B *b, const V3 *g, const V3 *c, int nu, int nv, int round, const uint32_t *col, const uint8_t *mat) {
    static V3 n[2048]; for (int i = 0; i < nu; i++) for (int j = 0; j < nv; j++) {
        #define G(i, j) g[(i) * nv + (j)]
        const int a = i ? i - 1 : 0, e = i < nu - 1 ? i + 1 : i, l = j ? j - 1 : round ? nv - 2 : 0, r = j < nv - 1 ? j + 1 : round ? 1 : j; V3 q = cross(sub(G(e, j), G(a, j)), sub(G(i, r), G(i, l)));
        if (dot(q, q) < 1e-10f) q = sub(G(i, j), c[i ? i - 1 : 1]); q = norm(q); n[i * nv + j] = dot(q, sub(G(i, j), c[i])) < 0 ? mul(q, -1) : q; }
    for (int i = 0; i + 1 < nu; i++) for (int j = 0; j + 1 < nv; j++) {
        int k[4] = {i * nv + j, (i + 1) * nv + j, (i + 1) * nv + j + 1, i * nv + j + 1}; const V3 mid = mul(add(add(g[k[0]], g[k[1]]), add(g[k[2]], g[k[3]])), .25f), out = add(add(n[k[0]], n[k[1]]), add(n[k[2]], n[k[3]])), f = cross(sub(g[k[2]], g[k[0]]), sub(g[k[3]], g[k[1]]));
        if (dot(f, out) < 0) { const int t = k[1]; k[1] = k[3]; k[3] = t; } const int cell = i * (nv - 1) + j, glass = mat[cell] == MAT_GLASS && b->lod < 2; static const uint8_t F[6] = {0, 1, 2, 0, 2, 3};
        for (int e = 0; e < 6; e++) pt(b, there(g[k[F[e]]]), turned_(n[k[F[e]]]), glass ? frame_ : soft_ ? soft_[k[F[e]]] : col[cell], glass ? MAT_SOLID : mat[cell], b->extra);
        if (glass) for (int e = 0; e < 6; e++) { const int q = k[F[e]]; pt(b, there(mad(lerp(g[q], mid, .16f), norm(out), .025f)), turned_(n[q]), col[cell], MAT_GLASS, b->extra); } }
    #undef G
}
static inline float bow(float t, float e) { return copysignf(powf(fabsf(t), 2 / e), t); }
static inline void pod(B *b, const Ring *r, int n, int round, float z, Paint paint) { // a body, an engine, a glass dome
    static V3 g[2048], c[64]; static uint32_t col[2048]; static uint8_t mat[2048]; const int nv = round + 1;
    for (int i = 0; i < n; i++) { c[i] = v3(r[i].x, r[i].y, z); for (int j = 0; j < nv; j++) { const float a = 6.2832f * ((float)(j % round) + .5f) / (float)round, s = sinf(a), k = cosf(a); g[i * nv + j] = v3(r[i].x, r[i].y + bow(s, r[i].e) * (s > 0 ? r[i].up : r[i].down), z + bow(k, r[i].e) * r[i].w); } }
    for (int i = 0; i + 1 < n; i++) for (int j = 0; j < round; j++) { int m = MAT_SOLID; col[i * round + j] = paint(i, sinf(6.2832f * (float)(j + 1) / (float)round), &m); mat[i * round + j] = (uint8_t)m; }
    skin(b, g, c, n, nv, 1, col, mat);
}
// Round out what a few rings say, so that no body has corners along its length.
static inline int finer(const Ring *r, int n, int by, Ring *o) {
    int k = 0; for (int i = 0; i + 1 < n; i++) for (int q = 0; q < by; q++) { const float t = (float)q / (float)by, *p[4] = {&r[i ? i - 1 : 0].x, &r[i].x, &r[i + 1].x, &r[i + 2 < n ? i + 2 : n - 1].x}; float *d = &o[k++].x;
        for (int e = 0; e < 6; e++) { const float a = p[0][e], b = p[1][e], c = p[2][e], f = p[3][e]; const float v = b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - f + t * (3 * (b - c) + f - a))); d[e] = e == 0 ? mixf(b, c, t) : e > 1 ? clampf(v, fminf(b, c) * .97f, fmaxf(b, c) * 1.03f) : v; } }
    o[k++] = r[n - 1]; return k;
}

static inline uint32_t blend(uint32_t a, uint32_t c, float t) { uint32_t k = 0; for (int e = 0; e < 24; e += 8) k |= (uint32_t)mixf((float)(a >> e & 255), (float)(c >> e & 255), clampf(t, 0, 1)) << e; return k; }
// A round thing along a line: an arm, a barrel, a pipe. wide: how much wider it is sideways than along
static inline void tube(B *b, const V3 *p, const float *r, int n, float wide, int round, uint32_t c0, uint32_t c1, int m) { // from colour c0 to c1
    static V3 g[2048]; static uint32_t col[2048], ink[2048]; static uint8_t mat[2048]; const int nv = round + 1; V3 s0 = v3(0, 0, 0);
    for (int i = 0; i < n; i++) { const V3 d = norm(sub(p[i < n - 1 ? i + 1 : i], p[i ? i - 1 : 0])); V3 s = cross(d, fabsf(d.y) > .8f ? v3(1, 0, 0) : v3(0, 1, 0)); if (i && dot(s, s0) < 0) s = mul(s, -1); s = s0 = norm(s); const V3 u = cross(s, d);
        for (int j = 0; j < nv; j++) { const float a = 6.2832f * ((float)(j % round) + .5f) / (float)round; g[i * nv + j] = add(p[i], add(mul(s, cosf(a) * r[i] * wide), mul(u, sinf(a) * r[i]))); }
        for (int j = 0; j < round && i < n - 1; j++) col[i * round + j] = c0, mat[i * round + j] = (uint8_t)m; for (int j = 0; j < nv; j++) ink[i * nv + j] = blend(c0, c1, (float)i / (float)(n - 1)); }
    soft_ = c0 == c1 ? 0 : ink; skin(b, g, p, n, nv, 1, col, mat); soft_ = 0;
}
static inline void rod(B *b, V3 p, V3 q, float r0, float r1, int round, uint32_t col, int m) { // the same, straight and with round ends
    const V3 d = norm(sub(q, p)), l[4] = {mad(p, d, -r0 * .5f), p, q, mad(q, d, r1 * .5f)}; const float r[4] = {r0 * .4f, r0, r1, r1 * .4f}; if (b->lod) tube(b, l + 1, r + 1, 2, 1, round, col, col, m); else tube(b, l, r, 4, 1, round, col, col, m);
}
static inline void lathe(B *b, float x, float z, const float (*p)[2], int n, int round, const uint32_t *c, int m) { // turned about an upright line: p is {how far out, how high}, one colour for each ring
    static V3 g[1024], o[32]; static uint32_t col[1024]; static uint8_t mat[1024]; const int nv = round + 1;
    for (int i = 0; i < n; i++) { o[i] = v3(x, p[i][1], z); for (int j = 0; j < nv; j++) { const float a = 6.2832f * (float)(j % round) / (float)round; g[i * nv + j] = v3(x + cosf(a) * p[i][0], p[i][1], z + sinf(a) * p[i][0]); } for (int j = 0; j < round; j++) col[i * round + j] = c[i < n - 1 ? i : 0], mat[i * round + j] = (uint8_t)m; } skin(b, g, o, n, nv, 1, col, mat);
}
static inline void hoop(B *b, V3 c, float R, float r, float thick, int n, int round, uint32_t col, int m) { // a tyre: its axle lies along z
    static V3 g[1024], o[64]; static uint32_t k[1024]; static uint8_t mat[1024]; const int nv = round + 1;
    for (int i = 0; i <= n; i++) { const float a = 6.2832f * (float)(i % n) / (float)n; o[i] = add(c, v3(cosf(a) * R, sinf(a) * R, 0)); for (int j = 0; j < nv; j++) { const float e = 6.2832f * ((float)(j % round) + .5f) / (float)round; g[i * nv + j] = add(c, v3(cosf(a) * (R + bow(cosf(e), 2.8f) * r), sinf(a) * (R + bow(cosf(e), 2.8f) * r), bow(sinf(e), 2.8f) * thick)); } for (int j = 0; j < round; j++) k[i * round + j] = col, mat[i * round + j] = (uint8_t)m; } skin(b, g, o, n + 1, nv, 1, k, mat);
}
// Balls heaped together: smoke, fire. q is {x, y, z, r}. The colour runs from c0 at the foot to c1 on top.
static inline void heap(B *b, const float (*q)[4], int n, int up, int round, uint32_t c0, uint32_t c1, int m) {
    static V3 g[512], o[24]; static uint32_t col[512]; static uint8_t mat[512]; const int nv = round + 1; float lo = 1e9f, hi = -1e9f; for (int k = 0; k < n; k++) lo = fminf(lo, q[k][1] - q[k][3]), hi = fmaxf(hi, q[k][1] + q[k][3]);
    for (int k = 0; k < n; k++) { for (int i = 0; i <= up; i++) { o[i] = v3(q[k][0], q[k][1], q[k][2]); const float e = 3.1416f * clampf((float)i / (float)up, .003f, .997f); for (int j = 0; j < nv; j++) { const float a = 6.2832f * ((float)(j % round) + .37f * (float)k) / (float)round; const V3 p = mad(o[i], v3(sinf(e) * cosf(a), -cosf(e), sinf(e) * sinf(a)), q[k][3]); g[i * nv + j] = p; col[i * nv + j] = blend(c0, c1, (p.y - lo) / (hi - lo)); mat[i * nv + j] = (uint8_t)m; } } soft_ = col; skin(b, g, o, up + 1, nv, 1, col, mat); soft_ = 0; }
}
static inline void chunk(B *b, V3 c, V3 r, float turn, float tip, uint32_t col, int mat, int id) { // a broken piece: a block with every corner knocked about
    V3 p[8]; const float C = cosf(turn), S = sinf(turn), c2 = cosf(tip), s2 = sinf(tip); for (int i = 0; i < 8; i++) { V3 q = v3((i & 1 ? r.x : -r.x) * (.68f + .45f * rnd(id, i, 93)), (i & 2 ? r.y : -r.y) * (.68f + .45f * rnd(id, i, 94)), (i & 4 ? r.z : -r.z) * (.68f + .45f * rnd(id, i, 95))); q = v3(q.x * c2 - q.y * s2, q.x * s2 + q.y * c2, q.z); p[i] = add(c, v3(q.x * C - q.z * S, q.y, q.x * S + q.z * C)); }
    static const uint8_t F[6][4] = {{4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7}, {0, 4, 6, 2}, {6, 7, 3, 2}, {0, 1, 5, 4}}; for (int f = 0; f < 6; f++) quad(b, p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]], f == 4 ? dim(col, 1.08f) : f & 1 ? dim(col, .93f) : col, mat);
}
static inline void orb_(B *b, V3 c, float r, uint32_t col) { const float q[1][4] = {{c.x, c.y, c.z, r}}; heap(b, q, 1, b->lod ? 4 : 7, b->lod ? 6 : 12, col, col, MAT_SOLID); }
static inline void boulder(B *b, V3 c, V3 r, float turn, uint32_t col, int mat, int id) { // a stone or a lump: a ball with flat sides, every one a little different
    enum { N = 6 }; V3 g[4][N]; for (int i = 0; i < 4; i++) for (int j = 0; j < N; j++) { const float e = i == 0 ? -1.5f : i == 3 ? 1.5f : (i == 1 ? -.5f : .5f) + .24f * (rnd(id, i * 7 + j, 84) - .5f), a = turn + 6.2832f * ((float)j + .5f * (float)(i & 1) + .5f * (rnd(id, i * 7 + j, 85) - .5f)) / N, k = i == 0 || i == 3 ? 1 : .8f + .36f * rnd(id, i * 7 + j, 86); g[i][j] = add(c, v3(cosf(a) * cosf(e) * r.x * k, sinf(e) * r.y * k, sinf(a) * cosf(e) * r.z * k)); }
    for (int i = 0; i < 3; i++) for (int j = 0; j < N; j++) { const int q = (j + 1) % N; const V3 A = g[i][j], C = g[i][q], D = g[i + 1][q], E_ = g[i + 1][j]; const uint32_t o = dim(col, .93f + .14f * rnd(id, i * 7 + j, 87)); if (i == 0) tri(b, A, E_, D, o, mat); else if (i == 2) tri(b, A, D, C, o, mat); else if (i & 1) { tri(b, A, E_, C, o, mat); tri(b, C, E_, D, o, mat); } }
}

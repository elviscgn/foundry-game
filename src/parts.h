// Simple shapes that buildings, boats and vehicles are put together from. Every model stands at 0 with its front towards +z.
#pragma once
#include "mesh.h"
#include <string.h>

#define WHITE 0xf6f1e6
#define CREAM 0xf3e3bd
#define CONCRETE 0xc9c1b2
#define ROOF 0xb4aa9b
#define STEEL 0x8b949e
#define DARK 0x2b2f38
#define WOOD 0xa56f3c
#define GLASS 0x1f4f63
#define NAVY 0x1f3a66
#define RED 0xe0452e

static inline int imax(int a, int b) { return a > b ? a : b; }
static inline void quad(B *b, V3 p, V3 q, V3 r, V3 s, uint32_t col, int mat) { tri(b, p, q, r, col, mat); tri(b, p, r, s, col, mat); }
static inline void box(B *b, float x0, float y0, float z0, float x1, float y1, float z1, uint32_t col, int mat) {
    V3 p[8]; for (int i = 0; i < 8; i++) p[i] = v3(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0);
    static const uint8_t F[6][4] = {{4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7}, {0, 4, 6, 2}, {6, 7, 3, 2}, {0, 1, 5, 4}};
    for (int f = 0; f < (y0 > .3f ? 6 : 5); f++) quad(b, p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]], col, mat); // nobody sees under what stands on the ground
}
static inline void beam(B *b, V3 p, V3 q, float w, float h, uint32_t col, int mat) { // a bar from p to q
    V3 d = norm(sub(q, p)), s = norm(cross(d, fabsf(d.y) > .95f ? v3(0, 0, 1) : v3(0, 1, 0))), u = cross(s, d), c[8];
    for (int i = 0; i < 8; i++) c[i] = add(i & 4 ? q : p, add(mul(s, (i & 1 ? .5f : -.5f) * w), mul(u, (i & 2 ? .5f : -.5f) * h)));
    static const uint8_t F[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {1, 3, 7, 5}, {0, 4, 6, 2}, {2, 6, 7, 3}, {0, 1, 5, 4}};
    for (int f = 0; f < 6; f++) { V3 m = mul(add(c[F[f][0]], c[F[f][2]]), .5f), n = cross(sub(c[F[f][1]], c[F[f][0]]), sub(c[F[f][2]], c[F[f][0]])); int in = dot(n, sub(m, mul(add(p, q), .5f))) < 0; quad(b, c[F[f][0]], c[F[f][in ? 3 : 1]], c[F[f][2]], c[F[f][in ? 1 : 3]], col, mat); }
}
static inline void cyl(B *b, float x, float z, float r0, float r1, float y0, float y1, int n, uint32_t col, int mat, int cap) {
    for (int k = 0; k < n; k++) { float a = 6.2832f * k / n, c = 6.2832f * (k + 1) / n; V3 A = v3(x + cosf(a) * r0, y0, z + sinf(a) * r0), C = v3(x + cosf(c) * r0, y0, z + sinf(c) * r0), D = v3(x + cosf(c) * r1, y1, z + sinf(c) * r1), E_ = v3(x + cosf(a) * r1, y1, z + sinf(a) * r1), na = norm(v3(cosf(a), (r0 - r1) / (y1 - y0), sinf(a))), nc = norm(v3(cosf(c), (r0 - r1) / (y1 - y0), sinf(c)));
        pt(b, C, nc, col, mat, b->extra); pt(b, A, na, col, mat, b->extra); pt(b, E_, na, col, mat, b->extra); if (r1 > 0) { pt(b, C, nc, col, mat, b->extra); pt(b, E_, na, col, mat, b->extra); pt(b, D, nc, col, mat, b->extra); }
        if (cap && r1 > 0) tri(b, v3(x, y1, z), D, E_, col, mat); }
}
// A flat piece with a drawn pattern: p q r s anticlockwise from outside, nu patterns along p-q, nv along p-s.
static inline void panel(B *b, V3 p, V3 q, V3 r, V3 s, float nu, float nv, int style, float light) {
    const V3 n = norm(cross(sub(q, p), sub(r, p))), c[4] = {p, q, r, s}; static const uint8_t K[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; i++) { int k = K[i]; float u = k == 1 || k == 2 ? nu : 0, v = k > 1 ? nv : 0; pt(b, c[k], n, (uint32_t)clampf(light * 128, 0, 255) << 16 | (uint32_t)clampf(u * 16, 0, 255) << 8 | (uint32_t)clampf(v * 16, 0, 255), MAT_WALL, style); }
}
static inline void wall(B *b, float x0, float z0, float x1, float z1, float y0, float y1, float nu, float nv, int style, float light) { panel(b, v3(x0, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z0), nu, nv, style, light); } // left to right seen from outside
static inline void walls(B *b, float x0, float z0, float x1, float z1, float y0, float y1, float nx, float nz, float nv, int face, int side, float light) {
    wall(b, x0, z1, x1, z1, y0, y1, nx, nv, face, light); wall(b, x1, z1, x1, z0, y0, y1, nz, nv, side, light); wall(b, x1, z0, x0, z0, y0, y1, nx, nv, face, light); wall(b, x0, z0, x0, z1, y0, y1, nz, nv, side, light);
}
static inline void crate(B *b, float x0, float y0, float z0, float x1, float y1, float z1, int up, int wide, int id) { // containers, `up` high and `wide` next to each other
    #define KEY(n) ((id * 8 + (n)) / 128.f)
    wall(b, x0, z1, x1, z1, y0, y1, 1, up, W_BOX, KEY(wide - 1)); wall(b, x1, z0, x0, z0, y0, y1, 1, up, W_BOX, KEY(0)); // the long sides, then the ends: both count rows from the same side
    panel(b, v3(x1, y0, z0), v3(x1, y1, z0), v3(x1, y1, z1), v3(x1, y0, z1), up, wide, W_BOXEND, KEY(0)); panel(b, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), wide, up, W_BOXEND | W_B, KEY(0));
    panel(b, v3(x0, y1, z0), v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0), wide, 1, W_BOXTOP, KEY(up - 1));
    #undef KEY
}
// A flat roof with a raised edge.
static inline void flat_roof(B *b, float x0, float z0, float x1, float z1, float y, float up, uint32_t roof, int mat) {
    if (b->lod > 1 || up <= 0) { quad(b, v3(x0, y + up, z1), v3(x1, y + up, z1), v3(x1, y + up, z0), v3(x0, y + up, z0), roof, roof == ROOF ? MAT_ROOF : MAT_SOLID); return; }
    const float t = .38f; const V3 o[4] = {v3(x0, y + up, z1), v3(x1, y + up, z1), v3(x1, y + up, z0), v3(x0, y + up, z0)}, i[4] = {v3(x0 + t, y + up, z1 - t), v3(x1 - t, y + up, z1 - t), v3(x1 - t, y + up, z0 + t), v3(x0 + t, y + up, z0 + t)}; const V3 dn = v3(0, -up + .04f, 0);
    for (int k = 0; k < 4; k++) { int n = (k + 1) & 3; quad(b, o[k], o[n], i[n], i[k], mat == MAT_SOLID ? WHITE : gray(1.08f), mat); quad(b, add(i[n], dn), add(i[k], dn), i[k], i[n], mat == MAT_SOLID ? CREAM : gray(.86f), mat); }
    quad(b, add(i[0], dn), add(i[1], dn), add(i[2], dn), add(i[3], dn), roof, roof == ROOF ? MAT_ROOF : MAT_SOLID);
}
// One block of a building.
typedef struct { float x0, z0, x1, z1, y0; int n; float high, bay; int face, side; float ledge, rim; int trim; uint32_t roof; } Vol; // n floors. ledge: how far a slab sticks out at every floor. trim: material of the slabs and the roof's edge
static inline float volume(B *b, Vol v) {
    const int nx = imax(1, (int)lrintf((v.x1 - v.x0) / v.bay)), nz = imax(1, (int)lrintf((v.z1 - v.z0) / v.bay)), d = b->lod; const float y1 = v.y0 + v.n * v.high; const uint32_t tc = v.trim == MAT_SOLID ? WHITE : gray(1.04f);
    if (v.y0 <= .01f) walls(b, v.x0, v.z0, v.x1, v.z1, -3, 0, 1, 1, 1, W_PLAIN | (v.face & W_B), W_PLAIN | (v.side & W_B), .70f);
    for (int f = 0; f < v.n; f += 12) { int k = v.n - f < 12 ? v.n - f : 12; walls(b, v.x0, v.z0, v.x1, v.z1, v.y0 + f * v.high, v.y0 + (f + k) * v.high, nx, nz, k, v.face, v.side, 1); }
    if (v.rim > 0) walls(b, v.x0, v.z0, v.x1, v.z1, y1, y1 + v.rim, 1, 1, 1, W_PLAIN | (v.face & W_B), W_PLAIN | (v.side & W_B), 1.0f);
    flat_roof(b, v.x0, v.z0, v.x1, v.z1, y1, v.rim, v.roof ? v.roof : ROOF, v.trim);
    if (v.ledge > 0 && d < 2) for (int f = 1; f <= v.n; f++) if (!d || f == v.n || v.ledge > .7f) box(b, v.x0 - v.ledge, v.y0 + f * v.high - .17f, v.z0 - v.ledge, v.x1 + v.ledge, v.y0 + f * v.high + .13f, v.z1 + v.ledge, tc, v.trim);
    return y1 + (v.rim > 0 ? .04f : 0);
}
static inline void door(B *b, float x, float z, float w, float h, uint32_t col) { if (b->lod > 1) return; box(b, x - w / 2 - .12f, 0, z - .05f, x + w / 2 + .12f, h + .14f, z + .06f, WHITE, MAT_SOLID); quad(b, v3(x - w / 2, 0, z + .08f), v3(x + w / 2, 0, z + .08f), v3(x + w / 2, h, z + .08f), v3(x - w / 2, h, z + .08f), col, MAT_SOLID); }
static inline void pane(B *b, float x, float y, float z, float w, float h) { if (b->lod > 1) return; box(b, x - w / 2 - .12f, y - .12f, z - .05f, x + w / 2 + .12f, y + h + .12f, z + .07f, WHITE, MAT_SOLID); quad(b, v3(x - w / 2, y, z + .09f), v3(x + w / 2, y, z + .09f), v3(x + w / 2, y + h, z + .09f), v3(x - w / 2, y + h, z + .09f), GLASS, MAT_GLASS); if (!b->lod) box(b, x - .04f, y, z + .07f, x + .04f, y + h, z + .12f, WHITE, MAT_SOLID); }
static inline void awning(B *b, float x0, float x1, float z, float y, float out, int style) { // striped cloth over a shop window
    if (b->lod > 1) return; panel(b, v3(x0, y - out * .42f, z + out), v3(x1, y - out * .42f, z + out), v3(x1, y, z), v3(x0, y, z), (x1 - x0) / 1.1f, 1, style, 1.06f);
    if (!b->lod) wall(b, x0, z + out, x1, z + out, y - out * .42f - .32f, y - out * .42f, (x1 - x0) / 1.1f, 1, style, .92f);
}
static inline void balcony(B *b, float x0, float x1, float z, float y, float out, uint32_t col, int mat) {
    if (b->lod > 1) return; box(b, x0, y - .22f, z, x1, y, z + out, WHITE, MAT_SOLID); box(b, x0, y, z + out - .1f, x1, y + .95f, z + out, col, mat); if (!b->lod) { box(b, x0, y, z, x0 + .1f, y + .95f, z + out - .1f, col, mat); box(b, x1 - .1f, y, z, x1, y + .95f, z + out - .1f, col, mat); }
}
// What collects on a flat roof: a stair head, a water tank, air conditioning, solar panels.
static inline void roof_bits(B *b, float x0, float z0, float x1, float z1, float y, uint32_t seed, int stairs) {
    uint32_t s = seed; const int d = b->lod; if (d > 1) { if (stairs) box(b, x0 + 1, y, z0 + 1, x0 + 4, y + 2.6f, z0 + 4, gray(1), MAT_PAINT); return; }
    if (stairs) { box(b, x0 + 1, y, z0 + .8f, x0 + 4.0f, y + 2.6f, z0 + 3.6f, gray(1), stairs == 2 ? MAT_TRIM : MAT_PAINT); box(b, x0 + .7f, y + 2.6f, z0 + .5f, x0 + 4.3f, y + 2.85f, z0 + 3.9f, WHITE, MAT_SOLID); if (!d) quad(b, v3(x0 + 2, y, z0 + 3.62f), v3(x0 + 3, y, z0 + 3.62f), v3(x0 + 3, y + 2, z0 + 3.62f), v3(x0 + 2, y + 2, z0 + 3.62f), 0x6b4a30, MAT_SOLID); }
    float tx = x1 - 1.9f, tz = z0 + 1.9f; for (int i = 0; i < 4 && !d; i++) box(b, tx + (i & 1 ? .6f : -.75f), y, tz + (i & 2 ? .6f : -.75f), tx + (i & 1 ? .75f : -.6f), y + .8f, tz + (i & 2 ? .75f : -.6f), STEEL, MAT_SOLID);
    static const uint32_t TANK[3] = {0x3f7fb5, 0xe9e4d8, 0x3a3f48}; cyl(b, tx, tz, 1.05f, 1.05f, y + .8f, y + 2.3f, d ? 5 : 10, TANK[seed % 3], MAT_SOLID, 1); if (!d) cyl(b, tx, tz, 1.1f, .2f, y + 2.3f, y + 2.6f, 10, TANK[seed % 3], MAT_SOLID, 1);
    const int n = (int)((x1 - x0) * (z1 - z0) / 60); for (int i = 0; i < n && i < 5; i++) { float x = rr(&s, x0 + 4.6f, fmaxf(x1 - 4.2f, x0 + 4.7f)), z = rr(&s, z0 + 1.2f, z1 - 1.6f); if (r1(&s) < .4f) { if (!d) { quad(b, v3(x - .9f, y + .25f, z + .7f), v3(x + .9f, y + .25f, z + .7f), v3(x + .9f, y + 1.0f, z - .5f), v3(x - .9f, y + 1.0f, z - .5f), 0x1c3563, MAT_GLASS); beam(b, v3(x, y, z - .4f), v3(x, y + .95f, z - .45f), .08f, .08f, STEEL, MAT_SOLID); } } else { box(b, x - .7f, y, z - .5f, x + .7f, y + .95f, z + .5f, 0xdcd7cb, MAT_SOLID); if (!d) cyl(b, x, z, .34f, .34f, y + .95f, y + 1.02f, 8, 0x5c636c, MAT_SOLID, 1); } }
}
static inline void hedge(B *b, float x0, float z0, float x1, float z1, float y, float h) { // clipped bushes: a rounded back with leaves of three greens, dark at the foot
    if (b->lod) { box(b, x0, y, z0, x1, y + h, z1, 0x457c2a, MAT_SOLID); return; } const int along = x1 - x0 > z1 - z0; const float L = along ? x1 - x0 : z1 - z0, w = (along ? z1 - z0 : x1 - x0) / 2, mid = along ? (z0 + z1) / 2 : (x0 + x1) / 2, from = along ? x0 : z0; int n = (int)(L / .42f); n = n < 3 ? 3 : n > 16 ? 16 : n; enum { P = 6 };
    static const float U[P] = {-.88f, -1.04f, -.72f, .72f, 1.04f, .88f}, V[P] = {0, .55f, 1.0f, 1.0f, .55f, 0}; static const uint32_t C[3] = {0x4f8f30, 0x5fa23a, 0x437d2a}; const int id = (int)(x0 * 13 + z0 * 7 + y); V3 last[P];
    for (int i = 0; i <= n; i++) { V3 at[P]; const float in = i == 0 || i == n ? .8f : 1; for (int k = 0; k < P; k++) { const float t = from + L * (float)i / (float)n + (i && i < n ? .18f * (rnd(i, k, (uint32_t)id) - .5f) : 0), s = mid + w * U[k] * in * (.93f + .16f * rnd(i, k + 9, (uint32_t)id)), u = y + h * V[k] * (k > 1 && k < 4 ? in : 1) * (.93f + .16f * rnd(i, k + 19, (uint32_t)id)); at[k] = along ? v3(t, u, s) : v3(s, u, t); }
        for (int k = 0; i && k < P - 1; k++) { const V3 a = last[k], c = at[k], e = at[k + 1], f = last[k + 1]; const uint32_t o = dim(C[(int)(rnd(i, k, 88) * 2.99f)], k == 0 || k == 4 ? .82f : 1.04f); if (along) { tri(b, c, a, f, o, MAT_SOLID); tri(b, c, f, e, dim(o, 1.06f), MAT_SOLID); } else { tri(b, a, c, e, o, MAT_SOLID); tri(b, a, e, f, dim(o, 1.06f), MAT_SOLID); } }
        if (i == 0 || i == n) for (int k = 1; k < P - 1; k++) { if ((i == 0) == along) tri(b, at[0], at[k], at[k + 1], C[2], MAT_SOLID); else tri(b, at[0], at[k + 1], at[k], C[2], MAT_SOLID); } memcpy(last, at, sizeof last); }
}
static inline void behind(B *b, float x0, float x1, float z, float y, float w, float h, int n) { // windows and a drainpipe for the wall nobody thought of: it looks towards -z
    if (b->lod > 1) return; for (int i = 0; i < n; i++) { const float x = mixf(x0, x1, ((float)i + .5f) / (float)n); box(b, x - w / 2 - .14f, y - .14f, z - .08f, x + w / 2 + .14f, y + h + .14f, z + .05f, WHITE, MAT_SOLID); box(b, x - w / 2, y, z - .11f, x + w / 2, y + h, z - .05f, GLASS, MAT_SOLID); if (!b->lod) { box(b, x - .05f, y, z - .14f, x + .05f, y + h, z - .08f, WHITE, MAT_SOLID); box(b, x - w / 2 - .25f, y - .26f, z - .22f, x + w / 2 + .25f, y - .14f, z + .05f, WHITE, MAT_SOLID); } }
    if (!b->lod) for (int k = 0; k < 2; k++) { const float x = k ? x1 - .2f : x0 + .2f; box(b, x - .09f, 0, z - .22f, x + .09f, y + h + 1.2f, z - .04f, 0x8b949e, MAT_SOLID); }
}
static inline void gable(B *b, float x0, float z0, float x1, float z1, float y, float rise, float over, int style, uint32_t end, int mat) { // a pitched roof, ridge along x
    float zm = (z0 + z1) / 2, k = rise / ((z1 - z0) / 2), lo = y - over * k; tri(b, v3(x1, y, z1), v3(x1, y, z0), v3(x1, y + rise, zm), end, mat); tri(b, v3(x0, y, z0), v3(x0, y, z1), v3(x0, y + rise, zm), end, mat);
    panel(b, v3(x0 - over, lo, z1 + over), v3(x1 + over, lo, z1 + over), v3(x1 + over, y + rise, zm), v3(x0 - over, y + rise, zm), (x1 - x0) / 2, 3, style, 1.05f); panel(b, v3(x1 + over, lo, z0 - over), v3(x0 - over, lo, z0 - over), v3(x0 - over, y + rise, zm), v3(x1 + over, y + rise, zm), (x1 - x0) / 2, 3, style, 1.0f);
}
static inline void hip(B *b, float x0, float z0, float x1, float z1, float y, float rise, float over, int style) { // slopes on all four sides
    x0 -= over; x1 += over; z0 -= over; z1 += over; float zm = (z0 + z1) / 2, in = (z1 - z0) * .5f; V3 R0 = v3(x0 + in, y + rise, zm), R1 = v3(x1 - in, y + rise, zm); if (R1.x < R0.x) R0.x = R1.x = (x0 + x1) / 2;
    float nx = clampf((x1 - x0) / 2.2f, 1, 15); panel(b, v3(x0, y, z1), v3(x1, y, z1), R1, R0, nx, 3, style, 1.05f); panel(b, v3(x1, y, z0), v3(x0, y, z0), R0, R1, nx, 3, style, 1); panel(b, v3(x1, y, z1), v3(x1, y, z0), R1, R1, nx / 2, 3, style, 1); panel(b, v3(x0, y, z0), v3(x0, y, z1), R0, R0, nx / 2, 3, style, 1);
}
#define LEVELS(n) for (int d = 0; d < (n); d++)
#define DONE(R, T) b.o->r = (R); b.o->top = (T); end(&b)
static inline void flag(B *b, float x, float y, float z, float w, float h) { // yours
    b->extra = X_FLAG; for (int k = 0; k < 3; k++) for (int i = 0; i < 6; i++) { float x0 = x + w * i / 6, x1 = x + w * (i + 1) / 6, y1 = y - h * k / 3, y0 = y - h * (k + 1) / 3; quad(b, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), FLAG[k], MAT_SOLID); } b->extra = 0;
}

// What people made: houses, shops, towers, the port, boats, cars and the mine.
// Every model stands at 0 with its front towards +z. Walls go 3 m below the ground, so slopes don't show.
#include "mesh.h"
#include "models.h"
#include "world.h"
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

static int imax(int a, int b) { return a > b ? a : b; }
static void quad(B *b, V3 p, V3 q, V3 r, V3 s, uint32_t col, int mat) { tri(b, p, q, r, col, mat); tri(b, p, r, s, col, mat); }
static void box(B *b, float x0, float y0, float z0, float x1, float y1, float z1, uint32_t col, int mat) {
    V3 p[8]; for (int i = 0; i < 8; i++) p[i] = v3(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0);
    static const uint8_t F[6][4] = {{4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7}, {0, 4, 6, 2}, {6, 7, 3, 2}, {0, 1, 5, 4}};
    for (int f = 0; f < (y0 > .3f ? 6 : 5); f++) quad(b, p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]], col, mat); // nobody sees under what stands on the ground
}
static void beam(B *b, V3 p, V3 q, float w, float h, uint32_t col, int mat) { // a bar from p to q
    V3 d = norm(sub(q, p)), s = norm(cross(d, fabsf(d.y) > .95f ? v3(0, 0, 1) : v3(0, 1, 0))), u = cross(s, d), c[8];
    for (int i = 0; i < 8; i++) c[i] = add(i & 4 ? q : p, add(mul(s, (i & 1 ? .5f : -.5f) * w), mul(u, (i & 2 ? .5f : -.5f) * h)));
    static const uint8_t F[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {1, 3, 7, 5}, {0, 4, 6, 2}, {2, 6, 7, 3}, {0, 1, 5, 4}};
    for (int f = 0; f < 6; f++) { V3 m = mul(add(c[F[f][0]], c[F[f][2]]), .5f), n = cross(sub(c[F[f][1]], c[F[f][0]]), sub(c[F[f][2]], c[F[f][0]])); int in = dot(n, sub(m, mul(add(p, q), .5f))) < 0; quad(b, c[F[f][0]], c[F[f][in ? 3 : 1]], c[F[f][2]], c[F[f][in ? 1 : 3]], col, mat); }
}
static void cyl(B *b, float x, float z, float r0, float r1, float y0, float y1, int n, uint32_t col, int mat, int cap) {
    for (int k = 0; k < n; k++) { float a = 6.2832f * k / n, c = 6.2832f * (k + 1) / n; V3 A = v3(x + cosf(a) * r0, y0, z + sinf(a) * r0), C = v3(x + cosf(c) * r0, y0, z + sinf(c) * r0), D = v3(x + cosf(c) * r1, y1, z + sinf(c) * r1), E_ = v3(x + cosf(a) * r1, y1, z + sinf(a) * r1), na = norm(v3(cosf(a), (r0 - r1) / (y1 - y0), sinf(a))), nc = norm(v3(cosf(c), (r0 - r1) / (y1 - y0), sinf(c)));
        pt(b, C, nc, col, mat, b->extra); pt(b, A, na, col, mat, b->extra); pt(b, E_, na, col, mat, b->extra); if (r1 > 0) { pt(b, C, nc, col, mat, b->extra); pt(b, E_, na, col, mat, b->extra); pt(b, D, nc, col, mat, b->extra); }
        if (cap && r1 > 0) tri(b, v3(x, y1, z), D, E_, col, mat); }
}
// A flat piece with a drawn pattern: p q r s anticlockwise from outside, nu patterns along p-q, nv along p-s.
static void panel(B *b, V3 p, V3 q, V3 r, V3 s, float nu, float nv, int style, float light) {
    const V3 n = norm(cross(sub(q, p), sub(r, p))), c[4] = {p, q, r, s}; static const uint8_t K[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; i++) { int k = K[i]; float u = k == 1 || k == 2 ? nu : 0, v = k > 1 ? nv : 0; pt(b, c[k], n, (uint32_t)clampf(light * 128, 0, 255) << 16 | (uint32_t)clampf(u * 16, 0, 255) << 8 | (uint32_t)clampf(v * 16, 0, 255), MAT_WALL, style); }
}
static void wall(B *b, float x0, float z0, float x1, float z1, float y0, float y1, float nu, float nv, int style, float light) { panel(b, v3(x0, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z0), nu, nv, style, light); } // left to right seen from outside
static void walls(B *b, float x0, float z0, float x1, float z1, float y0, float y1, float nx, float nz, float nv, int face, int side, float light) {
    wall(b, x0, z1, x1, z1, y0, y1, nx, nv, face, light); wall(b, x1, z1, x1, z0, y0, y1, nz, nv, side, light); wall(b, x1, z0, x0, z0, y0, y1, nx, nv, face, light); wall(b, x0, z0, x0, z1, y0, y1, nz, nv, side, light);
}
static void crate(B *b, float x0, float y0, float z0, float x1, float y1, float z1, int up, int wide, int id) { // containers, `up` high and `wide` next to each other
    #define KEY(n) ((id * 8 + (n)) / 128.f)
    wall(b, x0, z1, x1, z1, y0, y1, 1, up, W_BOX, KEY(wide - 1)); wall(b, x1, z0, x0, z0, y0, y1, 1, up, W_BOX, KEY(0)); // the long sides, then the ends: both count rows from the same side
    panel(b, v3(x1, y0, z0), v3(x1, y1, z0), v3(x1, y1, z1), v3(x1, y0, z1), up, wide, W_BOXEND, KEY(0)); panel(b, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), wide, up, W_BOXEND | W_B, KEY(0));
    panel(b, v3(x0, y1, z0), v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0), wide, 1, W_BOXTOP, KEY(up - 1));
    #undef KEY
}
// A flat roof with a raised edge.
static void flat_roof(B *b, float x0, float z0, float x1, float z1, float y, float up, uint32_t roof, int mat) {
    if (b->lod > 1 || up <= 0) { quad(b, v3(x0, y + up, z1), v3(x1, y + up, z1), v3(x1, y + up, z0), v3(x0, y + up, z0), roof, roof == ROOF ? MAT_ROOF : MAT_SOLID); return; }
    const float t = .38f; const V3 o[4] = {v3(x0, y + up, z1), v3(x1, y + up, z1), v3(x1, y + up, z0), v3(x0, y + up, z0)}, i[4] = {v3(x0 + t, y + up, z1 - t), v3(x1 - t, y + up, z1 - t), v3(x1 - t, y + up, z0 + t), v3(x0 + t, y + up, z0 + t)}; const V3 dn = v3(0, -up + .04f, 0);
    for (int k = 0; k < 4; k++) { int n = (k + 1) & 3; quad(b, o[k], o[n], i[n], i[k], mat == MAT_SOLID ? WHITE : gray(1.08f), mat); quad(b, add(i[n], dn), add(i[k], dn), i[k], i[n], mat == MAT_SOLID ? CREAM : gray(.86f), mat); }
    quad(b, add(i[0], dn), add(i[1], dn), add(i[2], dn), add(i[3], dn), roof, roof == ROOF ? MAT_ROOF : MAT_SOLID);
}
// One block of a building.
typedef struct { float x0, z0, x1, z1, y0; int n; float high, bay; int face, side; float ledge, rim; int trim; uint32_t roof; } Vol; // n floors. ledge: how far a slab sticks out at every floor. trim: material of the slabs and the roof's edge
static float volume(B *b, Vol v) {
    const int nx = imax(1, (int)lrintf((v.x1 - v.x0) / v.bay)), nz = imax(1, (int)lrintf((v.z1 - v.z0) / v.bay)), d = b->lod; const float y1 = v.y0 + v.n * v.high; const uint32_t tc = v.trim == MAT_SOLID ? WHITE : gray(1.04f);
    if (v.y0 <= .01f) walls(b, v.x0, v.z0, v.x1, v.z1, -3, 0, 1, 1, 1, W_PLAIN | (v.face & W_B), W_PLAIN | (v.side & W_B), .70f);
    for (int f = 0; f < v.n; f += 12) { int k = v.n - f < 12 ? v.n - f : 12; walls(b, v.x0, v.z0, v.x1, v.z1, v.y0 + f * v.high, v.y0 + (f + k) * v.high, nx, nz, k, v.face, v.side, 1); }
    if (v.rim > 0) walls(b, v.x0, v.z0, v.x1, v.z1, y1, y1 + v.rim, 1, 1, 1, W_PLAIN | (v.face & W_B), W_PLAIN | (v.side & W_B), 1.0f);
    flat_roof(b, v.x0, v.z0, v.x1, v.z1, y1, v.rim, v.roof ? v.roof : ROOF, v.trim);
    if (v.ledge > 0 && d < 2) for (int f = 1; f <= v.n; f++) if (!d || f == v.n || v.ledge > .7f) box(b, v.x0 - v.ledge, v.y0 + f * v.high - .17f, v.z0 - v.ledge, v.x1 + v.ledge, v.y0 + f * v.high + .13f, v.z1 + v.ledge, tc, v.trim);
    return y1 + (v.rim > 0 ? .04f : 0);
}
static void door(B *b, float x, float z, float w, float h, uint32_t col) { if (b->lod > 1) return; box(b, x - w / 2 - .12f, 0, z - .05f, x + w / 2 + .12f, h + .14f, z + .06f, WHITE, MAT_SOLID); quad(b, v3(x - w / 2, 0, z + .08f), v3(x + w / 2, 0, z + .08f), v3(x + w / 2, h, z + .08f), v3(x - w / 2, h, z + .08f), col, MAT_SOLID); }
static void pane(B *b, float x, float y, float z, float w, float h) { if (b->lod > 1) return; box(b, x - w / 2 - .12f, y - .12f, z - .05f, x + w / 2 + .12f, y + h + .12f, z + .07f, WHITE, MAT_SOLID); quad(b, v3(x - w / 2, y, z + .09f), v3(x + w / 2, y, z + .09f), v3(x + w / 2, y + h, z + .09f), v3(x - w / 2, y + h, z + .09f), GLASS, MAT_GLASS); if (!b->lod) box(b, x - .04f, y, z + .07f, x + .04f, y + h, z + .12f, WHITE, MAT_SOLID); }
static void awning(B *b, float x0, float x1, float z, float y, float out, int style) { // striped cloth over a shop window
    if (b->lod > 1) return; panel(b, v3(x0, y - out * .42f, z + out), v3(x1, y - out * .42f, z + out), v3(x1, y, z), v3(x0, y, z), (x1 - x0) / 1.1f, 1, style, 1.06f);
    if (!b->lod) wall(b, x0, z + out, x1, z + out, y - out * .42f - .32f, y - out * .42f, (x1 - x0) / 1.1f, 1, style, .92f);
}
static void balcony(B *b, float x0, float x1, float z, float y, float out, uint32_t col, int mat) {
    if (b->lod > 1) return; box(b, x0, y - .22f, z, x1, y, z + out, WHITE, MAT_SOLID); box(b, x0, y, z + out - .1f, x1, y + .95f, z + out, col, mat); if (!b->lod) { box(b, x0, y, z, x0 + .1f, y + .95f, z + out - .1f, col, mat); box(b, x1 - .1f, y, z, x1, y + .95f, z + out - .1f, col, mat); }
}
// What collects on a flat roof: a stair head, a water tank, air conditioning, solar panels.
static void roof_bits(B *b, float x0, float z0, float x1, float z1, float y, uint32_t seed, int stairs) {
    uint32_t s = seed; const int d = b->lod; if (d > 1) { if (stairs) box(b, x0 + 1, y, z0 + 1, x0 + 4, y + 2.6f, z0 + 4, gray(1), MAT_PAINT); return; }
    if (stairs) { box(b, x0 + 1, y, z0 + .8f, x0 + 4.0f, y + 2.6f, z0 + 3.6f, gray(1), stairs == 2 ? MAT_TRIM : MAT_PAINT); box(b, x0 + .7f, y + 2.6f, z0 + .5f, x0 + 4.3f, y + 2.85f, z0 + 3.9f, WHITE, MAT_SOLID); if (!d) quad(b, v3(x0 + 2, y, z0 + 3.62f), v3(x0 + 3, y, z0 + 3.62f), v3(x0 + 3, y + 2, z0 + 3.62f), v3(x0 + 2, y + 2, z0 + 3.62f), 0x6b4a30, MAT_SOLID); }
    float tx = x1 - 1.9f, tz = z0 + 1.9f; for (int i = 0; i < 4 && !d; i++) box(b, tx + (i & 1 ? .6f : -.75f), y, tz + (i & 2 ? .6f : -.75f), tx + (i & 1 ? .75f : -.6f), y + .8f, tz + (i & 2 ? .75f : -.6f), STEEL, MAT_SOLID);
    static const uint32_t TANK[3] = {0x3f7fb5, 0xe9e4d8, 0x3a3f48}; cyl(b, tx, tz, 1.05f, 1.05f, y + .8f, y + 2.3f, d ? 5 : 10, TANK[seed % 3], MAT_SOLID, 1); if (!d) cyl(b, tx, tz, 1.1f, .2f, y + 2.3f, y + 2.6f, 10, TANK[seed % 3], MAT_SOLID, 1);
    const int n = (int)((x1 - x0) * (z1 - z0) / 60); for (int i = 0; i < n && i < 5; i++) { float x = rr(&s, x0 + 4.6f, fmaxf(x1 - 4.2f, x0 + 4.7f)), z = rr(&s, z0 + 1.2f, z1 - 1.6f); if (r1(&s) < .4f) { if (!d) { quad(b, v3(x - .9f, y + .25f, z + .7f), v3(x + .9f, y + .25f, z + .7f), v3(x + .9f, y + 1.0f, z - .5f), v3(x - .9f, y + 1.0f, z - .5f), 0x1c3563, MAT_GLASS); beam(b, v3(x, y, z - .4f), v3(x, y + .95f, z - .45f), .08f, .08f, STEEL, MAT_SOLID); } } else { box(b, x - .7f, y, z - .5f, x + .7f, y + .95f, z + .5f, 0xdcd7cb, MAT_SOLID); if (!d) cyl(b, x, z, .34f, .34f, y + .95f, y + 1.02f, 8, 0x5c636c, MAT_SOLID, 1); } }
}
static void hedge(B *b, float x0, float z0, float x1, float z1, float y, float h) { box(b, x0, y, z0, x1, y + h, z1, 0x4f8a2c, MAT_SOLID); }
static void gable(B *b, float x0, float z0, float x1, float z1, float y, float rise, float over, int style, uint32_t end, int mat) { // a pitched roof, ridge along x
    float zm = (z0 + z1) / 2, k = rise / ((z1 - z0) / 2), lo = y - over * k; tri(b, v3(x1, y, z1), v3(x1, y, z0), v3(x1, y + rise, zm), end, mat); tri(b, v3(x0, y, z0), v3(x0, y, z1), v3(x0, y + rise, zm), end, mat);
    panel(b, v3(x0 - over, lo, z1 + over), v3(x1 + over, lo, z1 + over), v3(x1 + over, y + rise, zm), v3(x0 - over, y + rise, zm), (x1 - x0) / 2, 3, style, 1.05f); panel(b, v3(x1 + over, lo, z0 - over), v3(x0 - over, lo, z0 - over), v3(x0 - over, y + rise, zm), v3(x1 + over, y + rise, zm), (x1 - x0) / 2, 3, style, 1.0f);
}
static void hip(B *b, float x0, float z0, float x1, float z1, float y, float rise, float over, int style) { // slopes on all four sides
    x0 -= over; x1 += over; z0 -= over; z1 += over; float zm = (z0 + z1) / 2, in = (z1 - z0) * .5f; V3 R0 = v3(x0 + in, y + rise, zm), R1 = v3(x1 - in, y + rise, zm); if (R1.x < R0.x) R0.x = R1.x = (x0 + x1) / 2;
    float nx = clampf((x1 - x0) / 2.2f, 1, 15); panel(b, v3(x0, y, z1), v3(x1, y, z1), R1, R0, nx, 3, style, 1.05f); panel(b, v3(x1, y, z0), v3(x0, y, z0), R0, R1, nx, 3, style, 1); panel(b, v3(x1, y, z1), v3(x1, y, z0), R1, R1, nx / 2, 3, style, 1); panel(b, v3(x0, y, z0), v3(x0, y, z1), R0, R0, nx / 2, 3, style, 1);
}
#define LEVELS(n) for (int d = 0; d < (n); d++)
#define DONE(R, T) b.o->r = (R); b.o->top = (T); end(&b)

static void houses(Mesh *m) {
    B b; const float F0 = 120, F1 = 480, F2 = 5000;
    begin(&b, m, M_HOUSE, F0, F1, F2, 0); LEVELS(3) { level(&b); // one floor, porch on posts
        float y = volume(&b, (Vol){-5, -4, 5, 3, 0, 1, 3.3f, 2.5f, W_WINDOW, W_WINDOW, 0, .75f, MAT_TRIM, 0});
        box(&b, -5.3f, 2.75f, 3, 1.2f, 2.98f, 5.6f, gray(1), MAT_TRIM); if (!d) { box(&b, -5, -1.5f, 3, 1, .18f, 5.4f, CONCRETE, MAT_SOLID); for (int i = 0; i < 2; i++) box(&b, i ? .6f : -4.9f, .1f, 5.0f, i ? .85f : -4.65f, 2.8f, 5.25f, WHITE, MAT_SOLID); } door(&b, 3, 3, 1.1f, 2.2f, 0x2a7f86); roof_bits(&b, -5, -4, 5, 3, y, 3, 0); } DONE(6.5f, 5);
    begin(&b, m, M_HOUSE + 1, F0, F1, F2, 0); LEVELS(3) { level(&b); // two floors, the upper one smaller, with a terrace
        volume(&b, (Vol){-5.5f, -4, 5.5f, 4, 0, 1, 3.2f, 2.6f, W_WINDOW, W_WINDOW, 0, .8f, MAT_SOLID, 0}); float y = volume(&b, (Vol){-5.5f, -4, 1, 3, 3.2f, 1, 3.1f, 2.4f, W_WINDOW | W_B, W_WINDOW | W_B, 0, .6f, MAT_SOLID, 0});
        door(&b, -1.2f, 4, 1.1f, 2.2f, WOOD); awning(&b, 1, 5, 4, 2.8f, 1.2f, W_STRIPE | W_B); if (!d) { beam(&b, v3(2, 3.2f, 3), v3(2, 5.6f, 3), .12f, .12f, WOOD, MAT_SOLID); beam(&b, v3(5, 3.2f, 3), v3(5, 5.6f, 3), .12f, .12f, WOOD, MAT_SOLID); for (int i = 0; i < 5; i++) box(&b, 1, 5.5f, -.2f + i * .8f, 5.4f, 5.62f, .05f + i * .8f, WOOD, MAT_SOLID); hedge(&b, 1.6f, -3.4f, 5, -2.8f, 3.3f, .7f); } roof_bits(&b, -5.5f, -4, 1, 3, y, 4, 0); } DONE(6.8f, 8);
    begin(&b, m, M_HOUSE + 2, F0, F1, F2, 0); LEVELS(3) { level(&b); // wooden house, tin roof
        walls(&b, -4.6f, -3.4f, 4.6f, 3.4f, -3, 2.9f, 3, 2, 4, W_PLANK, W_PLANK, 1); gable(&b, -4.6f, -3.4f, 4.6f, 3.4f, 2.9f, 1.9f, .7f, W_SHEET | W_B, gray(.95f), MAT_PAINT); door(&b, .4f, 3.4f, 1, 2.1f, 0x245a6b); pane(&b, -2.4f, 1, 3.4f, 1.3f, 1.2f); pane(&b, 3, 1, 3.4f, 1.1f, 1.2f);
        panel(&b, v3(-4.8f, 2.3f, 5.6f), v3(4.8f, 2.3f, 5.6f), v3(4.8f, 2.75f, 3.4f), v3(-4.8f, 2.75f, 3.4f), 5, 1, W_SHEET | W_B, .96f); if (!d) { box(&b, -4.6f, -1.5f, 3.4f, 4.6f, .2f, 5.4f, WOOD, MAT_SOLID); for (int i = 0; i < 4; i++) box(&b, -4.5f + i * 2.94f, .1f, 5.15f, -4.32f + i * 2.94f, 2.35f, 5.33f, WHITE, MAT_SOLID); } } DONE(6.2f, 5.4f);
    begin(&b, m, M_HOUSE + 3, F0, F1, F2, 0); LEVELS(3) { level(&b); // two floors and a long balcony
        float y = volume(&b, (Vol){-5, -4, 5, 3, 0, 2, 3.1f, 2.5f, W_WIDE, W_WINDOW, 0, 0, MAT_SOLID, 0}); box(&b, -5.7f, y - .05f, -4.6f, 5.7f, y + .32f, 4.4f, gray(1), MAT_TRIM); balcony(&b, -5, 5, 3, 3.1f, 1.6f, gray(1), MAT_TRIM); if (!d) for (int i = 0; i < 2; i++) box(&b, i ? 4.6f : -4.95f, -.5f, 4.25f, i ? 4.95f : -4.6f, 2.9f, 4.6f, WHITE, MAT_SOLID); door(&b, -3.2f, 3, 1.1f, 2.2f, WOOD); roof_bits(&b, -5, -4, 5, 3, y + .32f, 5, 0); } DONE(6.8f, 8.5f);
    begin(&b, m, M_HOUSE + 4, F0, F1, F2, 0); LEVELS(3) { level(&b); // a shack
        walls(&b, -3.2f, -2.6f, 3.2f, 2.6f, -3, 2.3f, 2, 2, 3, W_PLANK, W_SHEET | W_B, .92f); panel(&b, v3(-3.7f, 2.25f, 3.4f), v3(3.7f, 2.25f, 3.4f), v3(3.7f, 3.35f, -3.1f), v3(-3.7f, 3.35f, -3.1f), 4, 3, W_SHEET, .86f); wall(&b, 3.2f, -2.6f, -3.2f, -2.6f, 2.3f, 3.25f, 2, 1, W_PLANK, .8f);
        tri(&b, v3(3.2f, 2.3f, 2.6f), v3(3.2f, 2.3f, -2.6f), v3(3.2f, 3.2f, -2.6f), gray(.8f), MAT_PAINT); tri(&b, v3(-3.2f, 2.3f, 2.6f), v3(-3.2f, 3.2f, -2.6f), v3(-3.2f, 2.3f, -2.6f), gray(.8f), MAT_PAINT); door(&b, 1.4f, 2.6f, .95f, 1.95f, 0x7c4a2c); pane(&b, -1.2f, .95f, 2.6f, 1.1f, .9f); if (!d) cyl(&b, 4.0f, -1.2f, .55f, .55f, -.2f, 1.2f, 8, 0x3f7fb5, MAT_SOLID, 1); } DONE(4.4f, 3.6f);
    begin(&b, m, M_HOUSE + 5, F0, F1, F2, 0); LEVELS(3) { level(&b); // villa with a tiled roof and a veranda
        walls(&b, -5.5f, -4, 5.5f, 3, -3, 0, 1, 1, 1, W_PLAIN, W_PLAIN, .7f); walls(&b, -5.5f, -4, 5.5f, 3, 0, 3.2f, 4, 3, 1, W_WINDOW, W_WINDOW, 1); hip(&b, -5.5f, -4, 5.5f, 4.6f, 3.15f, 2.3f, .7f, W_TILE | W_B); door(&b, 0, 3, 1.3f, 2.3f, 0x7c4a2c);
        if (!d) { box(&b, -5.5f, -1.5f, 3, 5.5f, .2f, 4.9f, CONCRETE, MAT_SOLID); for (int i = 0; i < 5; i++) box(&b, -5.4f + i * 2.65f, .1f, 4.55f, -5.15f + i * 2.65f, 3.2f, 4.8f, WHITE, MAT_SOLID); hedge(&b, -5.2f, 5.1f, -1.4f, 5.7f, 0, .75f); hedge(&b, 1.4f, 5.1f, 5.2f, 5.7f, 0, .75f); } } DONE(7, 6);
}

static void shops(Mesh *m) {
    B b; const float F0 = 140, F1 = 560, F2 = 5000;
    begin(&b, m, M_SHOP, F0, F1, F2, 0); LEVELS(3) { level(&b); // shop below, a flat above
        volume(&b, (Vol){-6, -5, 6, 5, 0, 1, 3.9f, 3, W_SHOP, W_PLAIN, .25f, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-6, -5, 6, 5, 3.9f, 1, 3.3f, 2.4f, W_WINDOW, W_WINDOW, 0, .85f, MAT_TRIM, 0}); awning(&b, -5.7f, 5.7f, 5, 3.5f, 1.8f, W_STRIPE | W_B); roof_bits(&b, -6, -5, 6, 5, y, 7, 1);
        if (d < 2) { box(&b, -4.6f, y + .5f, 4.55f, 4.6f, y + 2.2f, 4.8f, gray(1), MAT_TRIM); if (!d) for (int i = 0; i < 6; i++) box(&b, -3.9f + i * 1.35f, y + .95f, 4.8f, -3.05f + i * 1.35f, y + 1.75f, 4.9f, WHITE, MAT_SOLID); } } DONE(8, 11);
    begin(&b, m, M_SHOP + 1, F0, F1, F2, 0); LEVELS(3) { level(&b); // two halves in two colours
        volume(&b, (Vol){-6.5f, -5, 1, 5, 0, 1, 3.8f, 2.5f, W_SHOP, W_PLAIN, 0, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-6.5f, -5, 1, 5, 3.8f, 2, 3.2f, 2.5f, W_WINDOW, W_WINDOW, 0, .8f, MAT_SOLID, 0}); volume(&b, (Vol){1, -5, 6.5f, 4.2f, 0, 1, 3.8f, 2.7f, W_SHOP | W_B, W_PLAIN | W_B, 0, 0, MAT_SOLID, 0}); float z = volume(&b, (Vol){1, -5, 6.5f, 4.2f, 3.8f, 1, 3.2f, 2.7f, W_WIDE | W_B, W_WINDOW | W_B, 0, .9f, MAT_SOLID, 0});
        box(&b, -6.8f, 3.55f, 5, 1.2f, 3.8f, 6.3f, WHITE, MAT_SOLID); awning(&b, 1.3f, 6.3f, 4.2f, 3.4f, 1.6f, W_STRIPE); for (int f = 0; f < 2; f++) balcony(&b, -5.6f, -.2f, 5, 3.8f + f * 3.2f + .1f, 1.2f, gray(1), MAT_TRIM); roof_bits(&b, -6.5f, -5, 1, 5, y, 8, 2); if (!d) { hedge(&b, 1.8f, 3.0f, 5.8f, 3.6f, z, .7f); cyl(&b, 3.7f, 0, 1.7f, .05f, z + 2.1f, z + 2.7f, 8, 0xf4a02c, MAT_SOLID, 0); beam(&b, v3(3.7f, z, 0), v3(3.7f, z + 2.5f, 0), .1f, .1f, WHITE, MAT_SOLID); } } DONE(8.4f, 13);
    begin(&b, m, M_SHOP + 2, F0, F1, F2, 0); LEVELS(3) { level(&b); // arcade on columns
        volume(&b, (Vol){-7, -5, 7, 2.6f, 0, 1, 4.0f, 2.8f, W_SHOP | W_B, W_PLAIN | W_B, 0, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-7, -5, 7, 5.2f, 4.0f, 2, 3.2f, 2.35f, W_WINDOW, W_WINDOW, .18f, .8f, MAT_SOLID, 0}); box(&b, -7, 3.6f, 2.6f, 7, 4.0f, 5.2f, gray(.92f), MAT_PAINT); if (d < 2) for (int i = 0; i < 6; i++) box(&b, -7 + i * 2.7f, -1, 4.7f, -6.5f + i * 2.7f, 3.7f, 5.2f, gray(1.02f), MAT_PAINT); if (!d) box(&b, -7, -1.5f, 2.6f, 7, .12f, 5.4f, CONCRETE, MAT_SOLID); roof_bits(&b, -7, -5, 7, 5.2f, y, 9, 1); } DONE(8.8f, 13);
    begin(&b, m, M_SHOP + 3, F0, F1, F2, 0); LEVELS(3) { level(&b); // three floors of balconies, café below
        volume(&b, (Vol){-5.5f, -5, 5.5f, 4.4f, 0, 1, 3.8f, 2.75f, W_SHOP, W_PLAIN, 0, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-5.5f, -5, 5.5f, 4.4f, 3.8f, 3, 3.1f, 2.75f, W_WIDE, W_WINDOW, 0, .8f, MAT_TRIM, 0}); for (int f = 0; f < 3; f++) balcony(&b, -5.5f, 5.5f, 4.4f, 3.8f + f * 3.1f, 1.5f, gray(f & 1 ? 1 : .96f), MAT_TRIM); if (d < 2) box(&b, -5.9f, y - .84f + .8f, 4.0f, 5.9f, y + .28f, 6.2f, WHITE, MAT_SOLID);
        roof_bits(&b, -5.5f, -5, 5.5f, 4.4f, y, 13, 1); if (!d) for (int i = 0; i < 2; i++) { float x = i ? 2.8f : -2.8f; beam(&b, v3(x, 0, 7.4f), v3(x, 2.4f, 7.4f), .09f, .09f, WHITE, MAT_SOLID); cyl(&b, x, 7.4f, 1.5f, .05f, 2.1f, 2.7f, 8, gray(1), MAT_TRIM, 0); cyl(&b, x, 7.4f, .5f, .5f, .68f, .76f, 8, WHITE, MAT_SOLID, 1); } } DONE(8.2f, 15);
}

static void blocks_(Mesh *m) {
    B b; const float F0 = 190, F1 = 700, F2 = 6000;
    begin(&b, m, M_BLOCK, F0, F1, F2, 0); LEVELS(3) { level(&b); // five floors and a stair tower in the second colour
        volume(&b, (Vol){-9, -6.5f, 9, 6, 0, 1, 4, 3, W_SHOP, W_PLAIN, 0, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-9, -6.5f, 9, 6, 4, 4, 3.3f, 2.6f, W_WINDOW, W_WINDOW, .22f, .9f, MAT_SOLID, 0}); volume(&b, (Vol){-9.6f, -3, -5.6f, 7, 0, 6, 3.55f, 4, W_WINDOW | W_B, W_PLAIN | W_B, 0, .5f, MAT_TRIM, 0}); awning(&b, -5, 8.6f, 6, 3.6f, 1.9f, W_STRIPE | W_B); for (int f = 0; f < 4; f += 1) balcony(&b, 3.6f, 8.4f, 6, 4 + f * 3.3f + .13f, 1.3f, gray(1), MAT_TRIM); roof_bits(&b, -4, -6.5f, 9, 6, y, 21, 1); } DONE(11.5f, 23);
    begin(&b, m, M_BLOCK + 1, F0, F1, F2, 0); LEVELS(3) { level(&b); // long ribbon windows, a coloured top floor
        volume(&b, (Vol){-11, -7, 11, 7, 0, 1, 4.2f, 3.1f, W_SHOP, W_WIDE, .5f, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-11, -7, 11, 7, 4.2f, 3, 3.5f, 3.1f, W_WIDE, W_WIDE, .5f, .7f, MAT_SOLID, 0}); float z = volume(&b, (Vol){-9.4f, -5.4f, 6, 5.2f, y, 1, 3.4f, 2.6f, W_WIDE | W_B, W_WIDE | W_B, .45f, .5f, MAT_TRIM, 0x4a5a5e}); roof_bits(&b, -9.4f, -5.4f, 6, 5.2f, z, 23, 2);
        if (d < 2) { box(&b, -3, 3.4f, 7, 3, 3.75f, 10.4f, gray(1), MAT_TRIM); for (int i = 0; i < 2; i++) box(&b, i ? 2.5f : -2.8f, -1, 9.8f, i ? 2.8f : -2.5f, 3.4f, 10.1f, WHITE, MAT_SOLID); } if (!d) { hedge(&b, 7, 3, 10.2f, 6.2f, y, .8f); hedge(&b, 7, -6, 10.2f, 1.6f, y, .5f); } } DONE(13.5f, 20);
    begin(&b, m, M_BLOCK + 2, F0, F1, F2, 0); LEVELS(3) { level(&b); // steps, with gardens on the terraces
        volume(&b, (Vol){-10, -7, 10, 7, 0, 1, 4, 3.3f, W_SHOP, W_PLAIN, 0, 0, MAT_SOLID, 0}); float y0 = volume(&b, (Vol){-10, -7, 10, 7, 4, 1, 3.3f, 2.5f, W_WINDOW, W_WINDOW, 0, .9f, MAT_SOLID, 0}), y1 = volume(&b, (Vol){-10, -7, 4, 6, 7.3f, 2, 3.3f, 2.5f, W_WINDOW, W_WINDOW, 0, .9f, MAT_SOLID, 0}), y2 = volume(&b, (Vol){-10, -7, -2.5f, 5, 13.9f, 2, 3.3f, 2.5f, W_WIDE | W_B, W_WINDOW | W_B, 0, .8f, MAT_SOLID, 0});
        awning(&b, -9.6f, 9.6f, 7, 3.6f, 1.9f, W_STRIPE | W_B); if (d < 2) { hedge(&b, 5, 5.4f, 9.4f, 6.4f, y0, .9f); hedge(&b, 8.4f, -6, 9.4f, 5.4f, y0, .9f); hedge(&b, -1.8f, 4.4f, 3.4f, 5.4f, y1, .9f); } roof_bits(&b, -10, -7, -2.5f, 5, y2, 25, 0); if (!d) roof_bits(&b, -2, -7, 4, 3, y1, 26, 0); } DONE(12.5f, 23);
    begin(&b, m, M_BLOCK + 3, F0, F1, F2, 0); LEVELS(3) { level(&b); // seven floors behind upright fins
        volume(&b, (Vol){-7.5f, -7, 7.5f, 6.4f, 0, 1, 4.6f, 3, W_SHOP | W_B, W_PLAIN | W_B, 0, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-7.5f, -7, 7.5f, 6.4f, 4.6f, 6, 3.4f, 3, W_WIDE, W_WINDOW, 0, 1.0f, MAT_TRIM, 0}); if (d < 2) for (int i = 0; i < 6; i++) box(&b, -7.7f + i * 3, 4.4f, 6.4f, -7.3f + i * 3, y + 1.4f, 7.2f, gray(1.02f), MAT_PAINT); if (d < 2) box(&b, -8, 4.2f, -7.3f, 8, 4.6f, 7.4f, WHITE, MAT_SOLID); float z = volume(&b, (Vol){-4.5f, -5, 5.5f, 3, y, 1, 3, 2.5f, W_WIDE | W_B, W_PLAIN | W_B, 0, .4f, MAT_SOLID, 0}); roof_bits(&b, -4.5f, -5, 5.5f, 3, z, 28, 0); if (!d) beam(&b, v3(4, z, 1), v3(4, z + 5, 1), .14f, .14f, WHITE, MAT_SOLID); } DONE(10.6f, 32);
    begin(&b, m, M_BLOCK + 4, F0, F1, F2, 0); LEVELS(3) { level(&b); // two wings around a corner
        float y = volume(&b, (Vol){-10, -7, 10, 1.5f, 0, 5, 3.4f, 2.6f, W_WINDOW, W_WINDOW, 0, .9f, MAT_SOLID, 0}), z = volume(&b, (Vol){-10, 1.5f, -1.5f, 8, 0, 4, 3.4f, 2.6f, W_WINDOW | W_B, W_WIDE | W_B, .3f, .9f, MAT_SOLID, 0}); for (int f = 1; f < 5; f++) balcony(&b, .4f, 9.4f, 1.5f, f * 3.4f, 1.6f, gray(1), MAT_PAINT); roof_bits(&b, -10, -7, 10, 1.5f, y, 30, 2); roof_bits(&b, -10, 1.5f, -1.5f, 8, z, 31, 0); door(&b, 5, 1.5f, 1.8f, 2.5f, GLASS); if (!d) { hedge(&b, 0, 6.2f, 9.6f, 7, 0, .8f); box(&b, 3, 2.7f, 1.5f, 7, 2.95f, 4, WHITE, MAT_SOLID); } } DONE(12.6f, 21);
}

static void towers(Mesh *m) {
    B b; const float F0 = 260, F1 = 900, F2 = 8000;
    begin(&b, m, M_TOWER, F0, F1, F2, 0); LEVELS(3) { level(&b); // glass between four coloured corners, with a mast
        const float H = 57; volume(&b, (Vol){-9.5f, -9.5f, 9.5f, 9.5f, 0, 1, 5.4f, 3.2f, W_SHOP | W_B, W_SHOP | W_B, .4f, .5f, MAT_PAINT, 0}); volume(&b, (Vol){-7, -7, 7, 7, 5.4f, 15, 3.4f, 1.75f, W_GLASS | W_B, W_GLASS | W_B, 0, 0, MAT_SOLID, 0});
        for (int i = 0; i < 4; i++) { float x = i & 1 ? 5.2f : -7.6f, z = i & 2 ? 5.2f : -7.6f; box(&b, x, 5.4f, z, x + 2.4f, H + 1.6f, z + 2.4f, gray(1.04f), MAT_PAINT); } box(&b, -7.4f, H - .6f, -7.4f, 7.4f, H + 1.0f, 7.4f, gray(1), MAT_PAINT);
        if (d < 2) for (int f = 0; f < 2; f++) box(&b, -7.25f, 5.4f + 17 * (f + 1) - .4f, -7.25f, 7.25f, 5.4f + 17 * (f + 1) + .5f, 7.25f, gray(1), MAT_PAINT); float y = volume(&b, (Vol){-4.6f, -4.6f, 4.6f, 4.6f, H + 1, 1, 4.6f, 3, W_GLASS | W_B, W_GLASS | W_B, 0, .5f, MAT_PAINT, 0}); box(&b, -2.4f, y, -2.4f, 2.4f, y + 2.4f, 2.4f, gray(1.04f), MAT_PAINT);
        cyl(&b, 0, 0, .34f, .12f, y + 2.4f, y + 17, d ? 3 : 6, WHITE, MAT_SOLID, 0); if (d < 2) { box(&b, -.9f, y + 7, -.12f, .9f, y + 7.3f, .12f, RED, MAT_SOLID); box(&b, -.12f, y + 10, -.7f, .12f, y + 10.3f, .7f, RED, MAT_SOLID); } } DONE(13, 82);
    begin(&b, m, M_TOWER + 1, F0, F1, F2, 0); LEVELS(3) { level(&b); // offices: dark glass in a white frame
        volume(&b, (Vol){-11, -7.5f, 11, 7.5f, 0, 1, 5, 3.6f, W_SHOP, W_SHOP, 0, 0, MAT_SOLID, 0}); volume(&b, (Vol){-10.4f, -7, 10.4f, 7, 5, 10, 3.5f, 2.1f, W_GLASS | W_B, W_WIDE, 0, 0, MAT_SOLID, 0}); for (int i = 0; i < 2; i++) box(&b, i ? 10.4f : -11.6f, -3, -8, i ? 11.6f : -10.4f, 41.6f, 8, gray(1.04f), MAT_PAINT); box(&b, -11.6f, 40, -8, 11.6f, 41.6f, 8, gray(1.04f), MAT_PAINT); if (d < 2) { box(&b, -3.4f, 5, 7, -2.4f, 40, 7.9f, gray(1), MAT_PAINT); box(&b, -11.8f, 4.6f, -8.2f, 11.8f, 5.3f, 8.8f, gray(1), MAT_PAINT); }
        float y = volume(&b, (Vol){-6, -5, 7.6f, 5, 41.6f, 1, 4, 2.6f, W_GLASS | W_B, W_GLASS | W_B, 0, .5f, MAT_PAINT, 0}); roof_bits(&b, -6, -5, 7.6f, 5, y, 33, 0); if (!d) beam(&b, v3(-8, 41.6f, -5), v3(-8, 48, -5), .2f, .2f, WHITE, MAT_SOLID); } DONE(14, 50);
    begin(&b, m, M_TOWER + 2, F0, F1, F2, 0); LEVELS(3) { level(&b); // flats, with a balcony on every floor
        volume(&b, (Vol){-8, -6.5f, 8, 6.5f, 0, 1, 4.4f, 3.2f, W_SHOP, W_PLAIN, .3f, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-7.6f, -6.2f, 7.6f, 6.2f, 4.4f, 12, 3.1f, 2.5f, W_WINDOW, W_WINDOW, 0, 1, MAT_SOLID, 0}); if (d < 2) for (int f = 0; f < 12; f++) for (int k = 0; k < 2; k++) { float x0 = k ? 2.2f : -7.4f, yy = 4.4f + f * 3.1f; if (!d) { box(&b, x0, yy - .1f, 6.2f, x0 + 5.2f, yy + .12f, 7.7f, WHITE, MAT_SOLID); box(&b, x0, yy + .12f, 7.55f, x0 + 5.2f, yy + 1.05f, 7.7f, gray(1), MAT_TRIM); } else box(&b, x0, yy, 6.2f, x0 + 5.2f, yy + 1, 7.7f, gray(1), MAT_TRIM); }
        box(&b, -1.5f, 0, 6.0f, 1.5f, y + 2.4f, 7.2f, gray(1), MAT_TRIM); roof_bits(&b, -7.6f, -6.2f, 7.6f, 6.2f, y, 35, 1); } DONE(11, 46);
    begin(&b, m, M_TOWER + 3, F0, F1, F2, 0); LEVELS(3) { level(&b); // slender, stepping back near the top
        volume(&b, (Vol){-7.5f, -7, 7.5f, 7, 0, 1, 4.6f, 3, W_SHOP | W_B, W_SHOP | W_B, .3f, 0, MAT_SOLID, 0}); float y = volume(&b, (Vol){-6.5f, -6, 6.5f, 6, 4.6f, 7, 3.4f, 2.6f, W_WIDE, W_WINDOW, .28f, .9f, MAT_SOLID, 0}), z = volume(&b, (Vol){-4.6f, -4.4f, 4.6f, 4.4f, y, 3, 3.4f, 2.3f, W_WIDE | W_B, W_WIDE | W_B, .25f, .9f, MAT_SOLID, 0}); if (d < 2) { hedge(&b, -6, 4.6f, 6, 5.5f, y, .8f); box(&b, -7.1f, 0, -2, -6.5f, y + 2, 2, gray(1), MAT_TRIM); box(&b, 6.5f, 0, -2, 7.1f, y + 2, 2, gray(1), MAT_TRIM); } cyl(&b, 0, 0, 2.6f, 2.6f, z, z + 3.2f, d ? 6 : 14, WHITE, MAT_SOLID, 1); if (!d) cyl(&b, 0, 0, 2.75f, 2.75f, z + 2.2f, z + 2.6f, 14, RED, MAT_SOLID, 0); } DONE(10.5f, 47);
}

static void flag(B *b, float x, float y, float z, float w, float h) { // yours: coral, white and deep teal
    static const uint32_t C[3] = {RED, WHITE, 0x14606b}; b->extra = X_FLAG; for (int k = 0; k < 3; k++) for (int i = 0; i < 6; i++) { float x0 = x + w * i / 6, x1 = x + w * (i + 1) / 6, y1 = y - h * k / 3, y0 = y - h * (k + 1) / 3; quad(b, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), C[k], MAT_SOLID); } b->extra = 0;
}
static void civic(Mesh *m) {
    B b; begin(&b, m, M_HALL, 260, 900, 8000, 0); LEVELS(3) { level(&b); // the president's house
        for (int i = 0; i < 2; i++) { float x0 = i ? 7 : -18, x1 = i ? 18 : -7; volume(&b, (Vol){x0, -6, x1, 5, 0, 2, 4.2f, 2.75f, W_WINDOW, W_WINDOW, .2f, 0, MAT_SOLID, 0}); hip(&b, x0, -6, x1, 5, 8.4f, 2.9f, .8f, W_TILE | W_B); }
        volume(&b, (Vol){-7, -7, 7, 5, 0, 2, 4.6f, 2.8f, W_WINDOW, W_WINDOW, .2f, 0, MAT_SOLID, 0}); hip(&b, -7, -7, 7, 5, 9.2f, 3.6f, .8f, W_TILE | W_B);
        box(&b, -7.6f, -2, 5, 7.6f, .9f, 10.4f, CONCRETE, MAT_SOLID); if (d < 2) for (int i = 0; i < 6; i++) { float x = -6.6f + i * 2.64f; cyl(&b, x, 9.4f, .48f, .40f, .9f, 8.6f, d ? 5 : 10, WHITE, MAT_SOLID, 0); if (!d) box(&b, x - .62f, 8.3f, 8.78f, x + .62f, 8.7f, 10.02f, WHITE, MAT_SOLID); } box(&b, -7.6f, 8.6f, 4.6f, 7.6f, 9.6f, 10.3f, WHITE, MAT_SOLID); tri(&b, v3(-7.8f, 9.6f, 10.3f), v3(7.8f, 9.6f, 10.3f), v3(0, 12.4f, 10.3f), CREAM, MAT_SOLID); panel(&b, v3(8.1f, 9.55f, 10.6f), v3(8.1f, 9.55f, 2), v3(0, 12.5f, 2), v3(0, 12.5f, 10.6f), 3, 3, W_TILE | W_B, 1); panel(&b, v3(-8.1f, 9.55f, 2), v3(-8.1f, 9.55f, 10.6f), v3(0, 12.5f, 10.6f), v3(0, 12.5f, 2), 3, 3, W_TILE | W_B, 1);
        door(&b, 0, 5, 2.4f, 4, 0x7c4a2c); for (int i = 0; i < 3 && d < 2; i++) box(&b, -5, -1.5f, 10.4f, 5, .9f - .3f * (i + 1) + .001f, 10.9f + i * .5f, CONCRETE, MAT_SOLID); cyl(&b, 0, 1, .16f, .10f, 12.4f, 20, d ? 3 : 6, WHITE, MAT_SOLID, 0); flag(&b, .15f, 19.8f, 1, 4.6f, 2.7f); if (!d) for (int i = 0; i < 4; i++) hedge(&b, i < 2 ? -17.5f + i * 5 : 8.6f + (i - 2) * 5, 6.2f, i < 2 ? -13.6f + i * 5 : 12.5f + (i - 2) * 5, 7.2f, 0, .9f); } DONE(21, 21);
    begin(&b, m, M_STALL, 90, 300, 0, 0); LEVELS(2) { level(&b); // market stall
        for (int i = 0; i < 4 && !d; i++) beam(&b, v3(i & 1 ? 1.6f : -1.6f, 0, i & 2 ? 1.1f : -1.1f), v3(i & 1 ? 1.6f : -1.6f, i & 2 ? 2.2f : 2.7f, i & 2 ? 1.1f : -1.1f), .08f, .08f, WHITE, MAT_SOLID); panel(&b, v3(-1.9f, 2.1f, 1.6f), v3(1.9f, 2.1f, 1.6f), v3(1.9f, 2.75f, -1.3f), v3(-1.9f, 2.75f, -1.3f), 3.5f, 1, W_STRIPE, 1.05f); box(&b, -1.6f, 0, -.2f, 1.6f, .9f, .9f, WOOD, MAT_SOLID);
        if (!d) for (int i = 0; i < 4; i++) { static const uint32_t C[4] = {0xf0a030, 0xd8402c, 0x6fae30, 0xf3d04a}; box(&b, -1.5f + i * .77f, .9f, -.1f, -.85f + i * .77f, 1.12f, .8f, C[i], MAT_SOLID); } } DONE(2.4f, 3);
    begin(&b, m, M_LAMP, 130, 420, 0, 0); LEVELS(2) { level(&b); cyl(&b, 0, 0, .11f, .07f, 0, 6.2f, d ? 3 : 5, 0x3d4650, MAT_SOLID, 0); if (!d) { beam(&b, v3(0, 6.1f, 0), v3(0, 6.4f, 1.7f), .08f, .08f, 0x3d4650, MAT_SOLID); box(&b, -.16f, 6.28f, 1.2f, .16f, 6.42f, 2.1f, 0x3d4650, MAT_SOLID); } } DONE(2, 7);
}

static void hull(B *b, float len, float beam_, float deck, float keel, float line, float rise, uint32_t side, uint32_t low, uint32_t top, int n, float sharp) { // bow towards +x
    V3 P[24][4]; for (int i = 0; i <= n; i++) { float t = (float)i / n, x = (t - .5f) * len, w = beam_ / 2 * (t < .12f ? mixf(.80f, 1, t / .12f) : powf(fmaxf(1 - powf(ramp(.12f + sharp, 1, t), 2.2f), 0), .75f)), y = deck + rise * powf(fmaxf(t - .55f, 0) / .45f, 2); float out = t > .9f ? len * .035f * (t - .9f) * 10 : 0; P[i][0] = v3(x - out, -keel, w * .70f); P[i][1] = v3(x - out * .4f, line, w * .94f); P[i][2] = v3(x, y - .12f * deck, w * .99f); P[i][3] = v3(x + out * .3f, y, w); }
    const uint32_t C[3] = {low, side, WHITE}; for (int k = -1; k <= 1; k += 2) for (int i = 0; i < n; i++) for (int j = 0; j < 3; j++) { V3 A = P[i][j], C1 = P[i + 1][j], D = P[i + 1][j + 1], E_ = P[i][j + 1]; A.z *= k; C1.z *= k; D.z *= k; E_.z *= k; if (k > 0) quad(b, A, C1, D, E_, C[j], C[j] ? MAT_SOLID : MAT_PAINT); else quad(b, C1, A, E_, D, C[j], MAT_SOLID); }
    for (int i = 0; i < n; i++) { V3 A = P[i][3], C1 = P[i + 1][3], D = C1, E_ = A; D.z *= -1; E_.z *= -1; const float in = .10f * deck; A.y -= in; C1.y -= in; D.y -= in; E_.y -= in; quad(b, A, C1, D, E_, top, MAT_SOLID); } // the deck, a little below its rail
    V3 a0 = P[0][0], a1 = P[0][3]; quad(b, v3(a0.x, a0.y, -a0.z), v3(a0.x, a0.y, a0.z), v3(a1.x, a1.y, a1.z), v3(a1.x, a1.y, -a1.z), side, MAT_SOLID);
}
static void port(Mesh *m) {
    B b; begin(&b, m, M_CRANE, 330, 1100, 8000, 0); LEVELS(3) { level(&b); // reaches over the ship, which lies towards +z
        const uint32_t P = gray(1), Q = gray(.86f); const float Y = 25; float w = d < 2 ? 1.3f : 1.7f;
        for (int i = 0; i < 2; i++) { float x = i ? 7.5f : -7.5f; beam(&b, v3(x, 0, -8), v3(x, Y, -8), w, w, P, MAT_PAINT); beam(&b, v3(x, 0, 8), v3(x, Y + 14, 5), w, w, P, MAT_PAINT); beam(&b, v3(x, 9, -8), v3(x, 9, 7.6f), w * .9f, w * 1.1f, Q, MAT_PAINT); if (d < 2) { beam(&b, v3(x, 9.5f, -8), v3(x, Y - 1, 7), .7f, .7f, Q, MAT_PAINT); beam(&b, v3(x, Y + 13.4f, 5), v3(x * .5f, Y + 2, -14), .5f, .5f, Q, MAT_PAINT); } beam(&b, v3(x * .45f, Y, -20), v3(x * .45f, Y, 42), .9f, 2.0f, P, MAT_PAINT); beam(&b, v3(x, Y + 13.6f, 5), v3(x * .45f, Y + 1, 30), .34f, .34f, Q, MAT_PAINT); if (!d) { beam(&b, v3(x, Y + 13.6f, 5), v3(x * .45f, Y + 1, 40), .28f, .28f, Q, MAT_PAINT); box(&b, x - 1.6f, -.4f, -9.6f, x + 1.6f, .9f, -6.4f, DARK, MAT_SOLID); box(&b, x - 1.6f, -.4f, 6.4f, x + 1.6f, .9f, 9.6f, DARK, MAT_SOLID); } }
        beam(&b, v3(-7.5f, Y, -8), v3(7.5f, Y, -8), w, w * 1.3f, P, MAT_PAINT); beam(&b, v3(-7.5f, Y, 6), v3(7.5f, Y, 6), w, w * 1.3f, P, MAT_PAINT); beam(&b, v3(-7.5f, Y + 13.8f, 5), v3(7.5f, Y + 13.8f, 5), w, w, P, MAT_PAINT); if (d < 2) { beam(&b, v3(-7.5f, 9, -8), v3(7.5f, 9, -8), w * .8f, w, Q, MAT_PAINT); for (int i = 0; i < 6; i++) beam(&b, v3(-3.4f, Y, -18 + i * 11.6f), v3(3.4f, Y, -18 + i * 11.6f), .5f, .8f, Q, MAT_PAINT); }
        box(&b, -3.6f, Y + 1, -19.5f, 3.6f, Y + 5, -11, WHITE, MAT_SOLID); box(&b, -2.6f, Y - 1.6f, 17, 2.6f, Y - .6f, 21, Q, MAT_PAINT); if (d < 2) { box(&b, -1.4f, Y - 4.4f, 14.4f, 1.4f, Y - 1.6f, 17, WHITE, MAT_SOLID); quad(&b, v3(-1.2f, Y - 4, 17.05f), v3(1.2f, Y - 4, 17.05f), v3(1.2f, Y - 2.4f, 17.05f), v3(-1.2f, Y - 2.4f, 17.05f), GLASS, MAT_GLASS); for (int i = 0; i < 4 && !d; i++) beam(&b, v3(i & 1 ? 1 : -1, Y - 1.6f, i & 2 ? 20.4f : 17.6f), v3(i & 1 ? 1 : -1, 15.6f, i & 2 ? 20.4f : 17.6f), .09f, .09f, DARK, MAT_SOLID); box(&b, -3, 15, 17.7f, 3, 15.6f, 20.3f, 0xf0a030, MAT_SOLID); crate(&b, -6.1f, 12.4f, 17.8f, 6.1f, 15, 20.2f, 1, 1, 3); } } DONE(44, 42);
    begin(&b, m, M_SHIP, 420, 1400, 9000, 0); LEVELS(3) { level(&b); // a container ship
        hull(&b, 92, 15, 7.4f, 3, 1.15f, 2.6f, NAVY, 0xb8392b, 0x8a5a48, d == 0 ? 22 : d == 1 ? 14 : 8, .52f); static const uint8_t H[7] = {3, 4, 4, 3, 4, 3, 2}; for (int i = 0; i < 7; i++) { static const uint8_t ACROSS[7] = {5, 5, 5, 5, 4, 3, 2}; float x = -23.5f + i * 8.6f, wide = ACROSS[i] * 1.32f; crate(&b, x, 6.4f, -wide, x + 8.0f, 6.4f + 2.6f * H[i], wide, H[i], ACROSS[i], i + 4); } // each stack is one box; its containers are drawn on it
        for (int i = 0; i < 5; i++) { float in = i * .35f; volume(&b, (Vol){-37 + in, -6.6f + in * .8f, -28.2f - in * .4f, 6.6f - in * .8f, 6.4f + i * 2.9f, 1, 2.9f, 2.2f, W_WIDE, W_WIDE, d < 2 ? .35f : 0, 0, MAT_SOLID, WHITE}); } box(&b, -34, 20.9f, -7.6f, -28.4f, 21.2f, 7.6f, WHITE, MAT_SOLID); box(&b, -41, 6.4f, -2.2f, -37.6f, 18, 2.2f, RED, MAT_SOLID); box(&b, -41.1f, 14.4f, -2.3f, -37.5f, 16.2f, 2.3f, WHITE, MAT_SOLID); cyl(&b, -32, 0, .22f, .12f, 21, 29, d ? 3 : 6, WHITE, MAT_SOLID, 0); if (d < 2) { box(&b, -32.2f, 25.5f, -2, -31.8f, 25.8f, 2, WHITE, MAT_SOLID); cyl(&b, 41, 0, .3f, .16f, 9, 16, 5, WHITE, MAT_SOLID, 0); for (int k = -1; k <= 1; k += 2) box(&b, -36, 9.4f, k * 7.0f - .7f, -31, 11, k * 7.0f + .7f, 0xf07a28, MAT_SOLID); } } DONE(48, 30);
    begin(&b, m, M_COASTER, 300, 1000, 8000, 0); LEVELS(3) { level(&b); // a smaller freighter, waiting
        hull(&b, 46, 9.6f, 4.4f, 2, .8f, 2.0f, 0x2a5f8e, 0xb8392b, 0x7c6a5c, d == 0 ? 18 : d == 1 ? 12 : 8, .50f); volume(&b, (Vol){-19.5f, -4, -12.5f, 4, 4, 3, 2.7f, 2, W_WIDE, W_WIDE, d < 2 ? .25f : 0, 0, MAT_SOLID, WHITE}); box(&b, -21.4f, 4, -1.2f, -19.5f, 13, 1.2f, 0xf07a28, MAT_SOLID); crate(&b, -10, 3.9f, -3.9f, -1.9f, 9.1f, 3.9f, 2, 3, 1); crate(&b, -1.6f, 3.9f, -3.9f, 6.5f, 6.5f, 3.9f, 1, 3, 2); if (d < 2) { beam(&b, v3(8.6f, 4, 0), v3(8.6f, 15, 0), .6f, .6f, WHITE, MAT_SOLID); beam(&b, v3(8.6f, 9, 0), v3(-4, 16, 0), .4f, .4f, 0xf0a030, MAT_SOLID); } } DONE(25, 17);
    begin(&b, m, M_BOX, 150, 500, 3000, 0); LEVELS(1) { level(&b); crate(&b, -6.1f, 0, -1.22f, 6.1f, 2.6f, 1.22f, 1, 1, 0); } b.o->far[0] = 3000; DONE(6.3f, 2.6f);
    for (int v = 0; v < 2; v++) { begin(&b, m, M_SHED + v, 230, 800, 6000, 0); LEVELS(3) { level(&b); const float X = v ? 12 : 16, Z = v ? 9 : 8, H = v ? 5 : 6.4f; walls(&b, -X, -Z, X, Z, -3, 0, 1, 1, 1, W_PLAIN, W_PLAIN, .7f); walls(&b, -X, -Z, X, Z, 0, H, X / 1.6f, Z / 1.6f, 1, W_SHEET, W_SHEET, 1); // warehouses
            if (!v) gable(&b, -X, -Z, X, Z, H, 2.6f, .6f, W_SHEET | W_B, gray(.94f), MAT_PAINT); else { V3 L = v3(0, H, Z + .4f); int n = d == 0 ? 10 : d == 1 ? 6 : 4; for (int i = 1; i <= n; i++) { float a = 3.1416f * i / n; V3 q = v3(0, H + 4.4f * sinf(a), (Z + .4f) * cosf(a)); panel(&b, v3(-X - .4f, L.y, L.z), v3(X + .4f, L.y, L.z), v3(X + .4f, q.y, q.z), v3(-X - .4f, q.y, q.z), 12, .7f, W_SHEET | W_B, 1.03f); tri(&b, v3(X, H, 0), v3(X, L.y, L.z * .95f), v3(X, q.y, q.z * .95f), gray(.9f), MAT_PAINT); tri(&b, v3(-X, H, 0), v3(-X, q.y, q.z * .95f), v3(-X, L.y, L.z * .95f), gray(.9f), MAT_PAINT); L = q; } }
            for (int i = 0; i < (v ? 2 : 3) && d < 2; i++) { float x = v ? -5.5f + i * 11 : -10 + i * 10; box(&b, x - 2.6f, 0, Z - .1f, x + 2.6f, 4.8f, Z + .12f, WHITE, MAT_SOLID); wall(&b, x - 2.2f, Z + .16f, x + 2.2f, Z + .16f, 0, 4.4f, 1, 5, W_PLANK | W_B, .8f); } if (!d) for (int i = 0; i < 4; i++) box(&b, -X + 3 + i * (X * 2 - 6) / 3 - .6f, H + (v ? 4.2f : 2.3f), -.6f, -X + 3 + i * (X * 2 - 6) / 3 + .6f, H + (v ? 5.0f : 3.3f), .6f, STEEL, MAT_SOLID); } DONE(18, 10); }
    begin(&b, m, M_TANK, 200, 700, 5000, 0); LEVELS(3) { level(&b); int n = d == 0 ? 20 : d == 1 ? 12 : 8; cyl(&b, 0, 0, 6.5f, 6.5f, -2, 8.6f, n, WHITE, MAT_SOLID, 1); cyl(&b, 0, 0, 6.56f, 6.56f, 6.4f, 7.6f, n, gray(1), MAT_PAINT, 0); if (!d) for (int i = 0; i < 11; i++) { float a = i * .13f; box(&b, cosf(a) * 6.9f - .5f, i * .78f, sinf(a) * 6.9f - .4f, cosf(a) * 6.9f + .4f, i * .78f + .12f, sinf(a) * 6.9f + .4f, STEEL, MAT_SOLID); } } DONE(7, 9);
}

static void beach(Mesh *m) {
    B b; begin(&b, m, M_PARASOL, 80, 330, 0, 0); LEVELS(2) { level(&b); const int n = d ? 6 : 10; for (int k = 0; k < n; k++) { float a = 6.2832f * k / n, c = 6.2832f * (k + 1) / n; tri(&b, v3(cosf(c) * 1.45f, 2.05f, sinf(c) * 1.45f), v3(cosf(a) * 1.45f, 2.05f, sinf(a) * 1.45f), v3(0, 2.6f, 0), k & 1 ? WHITE : gray(1.05f), k & 1 ? MAT_SOLID : MAT_PAINT); } if (!d) { beam(&b, v3(0, -.3f, 0), v3(0, 2.5f, 0), .06f, .06f, WHITE, MAT_SOLID); for (int i = 0; i < 2; i++) { float x = i ? .45f : -1.35f; box(&b, x, .22f, -.6f, x + .8f, .34f, 1.3f, i ? WHITE : gray(1), i ? MAT_SOLID : MAT_TRIM); quad(&b, v3(x, .34f, -.6f), v3(x + .8f, .34f, -.6f), v3(x + .8f, .85f, -1.15f), v3(x, .85f, -1.15f), WHITE, MAT_SOLID); } } } DONE(1.8f, 2.7f);
    begin(&b, m, M_BAR, 120, 450, 3000, 0); LEVELS(3) { level(&b); cyl(&b, 0, 0, 4.6f, 1.6f, 2.5f, 4.2f, d ? 7 : 12, 0xc79f58, MAT_SOLID, 0); cyl(&b, 0, 0, 2.4f, .05f, 3.9f, 5.8f, d ? 7 : 12, 0xd8b068, MAT_SOLID, 0); if (d < 2) { cyl(&b, 0, 0, 2.6f, 2.6f, -.6f, 1.1f, d ? 7 : 12, WOOD, MAT_SOLID, 0); cyl(&b, 0, 0, 2.9f, 2.9f, 1.1f, 1.22f, d ? 7 : 12, 0xd8a868, MAT_SOLID, 1); } if (!d) for (int i = 0; i < 6; i++) { float a = i * 1.0472f; beam(&b, v3(cosf(a) * 3.6f, -.4f, sinf(a) * 3.6f), v3(cosf(a) * 3.6f, 2.9f, sinf(a) * 3.6f), .16f, .16f, 0x7c5a36, MAT_SOLID); cyl(&b, cosf(a + .5f) * 3.6f, sinf(a + .5f) * 3.6f, .22f, .22f, 0, .75f, 6, RED, MAT_SOLID, 1); } } DONE(4.8f, 6);
    begin(&b, m, M_SAIL, 160, 700, 6000, 0); LEVELS(3) { level(&b); b.extra = X_FLOAT; hull(&b, 8.4f, 2.6f, .95f, .6f, .12f, .3f, WHITE, 0x2a6f9e, 0xc79a62, d ? 6 : 12, .30f); if (d < 2) box(&b, -1.8f, .8f, -.7f, 1, 1.35f, .7f, WHITE, MAT_SOLID); beam(&b, v3(.5f, .8f, 0), v3(.5f, 10.4f, 0), .12f, .12f, 0xd8d8d8, MAT_SOLID); // curved sails: two strips each
        for (int k = 0; k < 2; k++) { V3 T = v3(k ? .8f : .3f, k ? 8.6f : 10.1f, 0), A = v3(k ? 4.0f : -3.4f, k ? 1.2f : 1.7f, 0), C = v3(k ? .9f : .3f, 1.7f, 0), M0 = lerp(A, T, .5f), M1 = lerp(lerp(A, C, .5f), T, .33f); M1.z = .75f; tri(&b, A, C, M1, 0xfdfbf4, MAT_SOLID); tri(&b, C, T, M1, 0xfdfbf4, MAT_SOLID); tri(&b, T, M0, M1, k ? gray(1.05f) : 0xfdfbf4, k ? MAT_PAINT : MAT_SOLID); tri(&b, M0, A, M1, k ? gray(1.05f) : 0xfdfbf4, k ? MAT_PAINT : MAT_SOLID); } b.extra = 0; } DONE(5, 11);
    begin(&b, m, M_BOAT, 130, 520, 4000, 0); LEVELS(3) { level(&b); b.extra = X_FLOAT; hull(&b, 9, 3, 1.2f, .7f, .2f, .6f, 0, 0xb8392b, 0xb98a55, d ? 6 : 12, .30f); box(&b, -2.6f, .9f, -.95f, .2f, 2.7f, .95f, WHITE, MAT_SOLID); if (d < 2) { box(&b, -2.9f, 2.7f, -1.15f, .6f, 2.85f, 1.15f, gray(1), MAT_PAINT); quad(&b, v3(.22f, 1.6f, .8f), v3(.22f, 1.6f, -.8f), v3(.22f, 2.5f, -.8f), v3(.22f, 2.5f, .8f), GLASS, MAT_GLASS); beam(&b, v3(-1.4f, 2.8f, 0), v3(-1.4f, 4.8f, 0), .07f, .07f, WHITE, MAT_SOLID); } b.extra = 0; } DONE(5, 5);
}

static void disc(B *b, float x, float y, float z, float r, int n, uint32_t col) { for (int i = 1; i < n - 1; i++) { float a = 6.2832f * i / n, c = 6.2832f * (i + 1) / n; V3 O = v3(x + r, y, z), A = v3(x + cosf(a) * r, y + sinf(a) * r, z), C = v3(x + cosf(c) * r, y + sinf(c) * r, z); if (z > 0) tri(b, O, A, C, col, MAT_SOLID); else tri(b, O, C, A, col, MAT_SOLID); } }
static void wheel(B *b, float x, float z, float r) { // one on each side, with a dark arch behind it
    if (b->lod > 1) return; const int n = b->lod ? 6 : 12;
    for (int k = -1; k <= 1; k += 2) { if (!b->lod) disc(b, x, r + .03f, k * (z - .035f), r * 1.26f, n, 0x15171b); disc(b, x, r, k * z, r, n, 0x23262b); if (b->lod) continue; disc(b, x, r, k * (z + .012f), r * .56f, n, 0xc9ced4); disc(b, x, r, k * (z + .02f), r * .2f, 6, 0x5a6068);
        for (int i = 0; i < n; i++) { float a = 6.2832f * i / n, c = 6.2832f * (i + 1) / n; V3 A = v3(x + cosf(a) * r, r + sinf(a) * r, k * z), C = v3(x + cosf(c) * r, r + sinf(c) * r, k * z), u = v3(0, 0, -k * .24f); if (k > 0) quad(b, A, add(A, u), add(C, u), C, 0x191b1f, MAT_SOLID); else quad(b, C, add(C, u), add(A, u), A, 0x191b1f, MAT_SOLID); } }
}
static void slice(B *b, const float (*p)[2], int n, float hz, uint32_t col, int mat) { // a side view, given anticlockwise, made hz thick each way
    for (int i = 1; i < n - 1; i++) { V3 A = v3(p[0][0], p[0][1], hz), C = v3(p[i][0], p[i][1], hz), D = v3(p[i + 1][0], p[i + 1][1], hz); tri(b, A, C, D, col, mat); A.z = C.z = D.z = -hz; tri(b, A, D, C, col, mat); }
    for (int i = 0; i < n; i++) { const float *u = p[i], *v = p[(i + 1) % n]; quad(b, v3(u[0], u[1], hz), v3(u[0], u[1], -hz), v3(v[0], v[1], -hz), v3(v[0], v[1], hz), col, mat); }
}
static void car(B *b) {
    static const float BODY[9][2] = {{-2.08f, .34f}, {2.10f, .34f}, {2.17f, .60f}, {2.07f, .84f}, {1.0f, 1.0f}, {-1.72f, 1.02f}, {-2.12f, .97f}, {-2.18f, .62f}, {-2.12f, .45f}}, FAR[6][2] = {{-2.1f, .34f}, {2.1f, .34f}, {2.12f, .84f}, {1.0f, 1.0f}, {-1.7f, 1.02f}, {-2.14f, .95f}};
    if (b->lod) slice(b, FAR, 6, .88f, gray(1), MAT_PAINT); else slice(b, BODY, 9, .88f, gray(1), MAT_PAINT);
    const float x0[2] = {-1.70f, -1.12f}, x1[2] = {1.02f, .28f}, y[2] = {1.0f, 1.50f}, z[2] = {.80f, .64f}; const uint32_t G = 0x1c3140; // the cabin: glass with posts and a roof
    for (int k = -1; k <= 1; k += 2) { V3 q[4] = {v3(x0[0], y[0], k * z[0]), v3(x1[0], y[0], k * z[0]), v3(x1[1], y[1], k * z[1]), v3(x0[1], y[1], k * z[1])}; if (k > 0) quad(b, q[0], q[1], q[2], q[3], G, MAT_GLASS); else quad(b, q[1], q[0], q[3], q[2], G, MAT_GLASS);
        if (!b->lod) { beam(b, q[1], q[2], .09f, .09f, gray(1), MAT_PAINT); beam(b, q[0], q[3], .13f, .09f, gray(1), MAT_PAINT); beam(b, v3(-.42f, y[0], k * (z[0] + .005f)), v3(-.42f, y[1], k * (z[1] + .005f)), .09f, .05f, gray(1), MAT_PAINT); } }
    quad(b, v3(x1[0], y[0], z[0]), v3(x1[0], y[0], -z[0]), v3(x1[1], y[1], -z[1]), v3(x1[1], y[1], z[1]), G, MAT_GLASS); quad(b, v3(x0[0], y[0], -z[0]), v3(x0[0], y[0], z[0]), v3(x0[1], y[1], z[1]), v3(x0[1], y[1], -z[1]), G, MAT_GLASS);
    box(b, x0[1] - .05f, y[1] - .02f, -z[1] - .04f, x1[1] + .06f, y[1] + .06f, z[1] + .04f, gray(1), MAT_TRIM); wheel(b, 1.36f, .90f, .34f); wheel(b, -1.32f, .90f, .34f); if (b->lod) return;
    box(b, 2.10f, .36f, -.86f, 2.24f, .50f, .86f, 0xcfd4d8, MAT_SOLID); box(b, -2.26f, .38f, -.86f, -2.12f, .52f, .86f, 0xcfd4d8, MAT_SOLID); box(b, 2.08f, .56f, -.46f, 2.18f, .74f, .46f, 0x23262b, MAT_SOLID); box(b, -2.21f, .60f, -.24f, -2.14f, .74f, .24f, WHITE, MAT_SOLID); // bumpers, grille, number plate
    for (int k = -1; k <= 1; k += 2) { box(b, 2.06f, .58f, k * .68f - .15f, 2.19f, .78f, k * .68f + .15f, 0xfff6dc, MAT_SOLID); box(b, -2.21f, .62f, k * .70f - .13f, -2.10f, .84f, k * .70f + .13f, 0xc02a20, MAT_SOLID); for (int i = 0; i < 2; i++) box(b, (i ? -.42f : .72f) - .012f, .44f, k * .885f - .004f, (i ? -.42f : .72f) + .012f, 1.0f, k * .885f + .004f, 0x30343a, MAT_SOLID); box(b, -.32f, .84f, k * .895f - .02f, -.14f, .88f, k * .895f + .02f, 0xcfd4d8, MAT_SOLID); }
}
static void traffic(Mesh *m) { // all drive towards +x
    B b; begin(&b, m, M_CAR, 60, 200, 1300, 0); LEVELS(3) { level(&b); car(&b); } DONE(2.4f, 1.7f);
    begin(&b, m, M_TRUCK, 90, 300, 2000, 0); LEVELS(3) { level(&b); box(&b, 1.9f, .5f, -1.15f, 3.9f, 2.7f, 1.15f, gray(1), MAT_PAINT); if (d < 2) { quad(&b, v3(3.93f, 1.5f, 1), v3(3.93f, 1.5f, -1), v3(3.93f, 2.5f, -1), v3(3.93f, 2.5f, 1), 0x1b2a35, MAT_GLASS); box(&b, -3.9f, .5f, -.6f, 1.9f, .8f, .6f, DARK, MAT_SOLID); } box(&b, -3.9f, .9f, -1.25f, 1.6f, 1.2f, 1.25f, gray(1), MAT_TRIM); for (int k = -1; k <= 1; k += 2) box(&b, -3.9f, 1.2f, k * 1.2f - .06f, 1.6f, 2.2f, k * 1.2f + .06f, gray(1), MAT_TRIM); box(&b, -3.95f, 1.2f, -1.25f, -3.8f, 2.2f, 1.25f, gray(1), MAT_TRIM); box(&b, 1.5f, 1.2f, -1.25f, 1.65f, 2.6f, 1.25f, gray(1), MAT_TRIM);
        V3 R[4] = {v3(-3.8f, 2.0f, 1.1f), v3(1.5f, 2.0f, 1.1f), v3(1.5f, 2.0f, -1.1f), v3(-3.8f, 2.0f, -1.1f)}, T0 = v3(-2.2f, 2.9f, 0), T1 = v3(.2f, 2.8f, 0); quad(&b, R[0], R[1], T1, T0, 0xb0532e, MAT_SOLID); quad(&b, R[2], R[3], T0, T1, 0x9a4526, MAT_SOLID); tri(&b, R[1], R[2], T1, 0xb0532e, MAT_SOLID); tri(&b, R[3], R[0], T0, 0x9a4526, MAT_SOLID); wheel(&b, 2.7f, 1.2f, .52f); wheel(&b, -1.8f, 1.2f, .52f); wheel(&b, -3.0f, 1.2f, .52f); } DONE(4.2f, 3);
    begin(&b, m, M_BUS, 90, 300, 2000, 0); LEVELS(3) { level(&b); box(&b, -5, .5f, -1.25f, 5, 1.55f, 1.25f, gray(1), MAT_PAINT); box(&b, -4.95f, 1.55f, -1.2f, 4.95f, 2.6f, 1.2f, 0x1b2a35, MAT_GLASS); box(&b, -5, 2.6f, -1.25f, 5, 3.0f, 1.25f, gray(1), MAT_TRIM); if (!d) for (int i = 0; i < 7; i++) box(&b, -4.9f + i * 1.6f, 1.55f, -1.24f, -4.7f + i * 1.6f, 2.6f, 1.24f, gray(1), MAT_PAINT); wheel(&b, 3.3f, 1.22f, .5f); wheel(&b, -3.2f, 1.22f, .5f); } DONE(5.2f, 3);
}

static void landmarks(Mesh *m) {
    B b; begin(&b, m, M_MAST, 420, 1500, 9000, 0); LEVELS(3) { level(&b); const float H = 46; const int n = d ? 5 : 9; for (int i = 0; i < n; i++) { float t0 = (float)i / n, t1 = (float)(i + 1) / n, w0 = mixf(3.2f, .35f, powf(t0, .8f)), w1 = mixf(3.2f, .35f, powf(t1, .8f)); uint32_t col = i & 1 ? WHITE : RED; // red and white lattice
            for (int k = 0; k < 4; k++) { float a = .7854f + 1.5708f * k, c = a + 1.5708f; V3 A = v3(cosf(a) * w0, H * t0, sinf(a) * w0), C = v3(cosf(a) * w1, H * t1, sinf(a) * w1), D = v3(cosf(c) * w0, H * t0, sinf(c) * w0), E_ = v3(cosf(c) * w1, H * t1, sinf(c) * w1); beam(&b, A, C, d ? .5f : .34f, d ? .5f : .34f, col, MAT_SOLID); if (d < 2) { beam(&b, A, E_, .18f, .18f, col, MAT_SOLID); if (!d) { beam(&b, D, C, .18f, .18f, col, MAT_SOLID); beam(&b, C, E_, .18f, .18f, col, MAT_SOLID); } } } } beam(&b, v3(0, H, 0), v3(0, H + 9, 0), .3f, .3f, RED, MAT_SOLID); if (d < 2) { cyl(&b, .9f, 0, 1.0f, 1.0f, 33, 33.6f, 8, WHITE, MAT_SOLID, 1); box(&b, -3.5f, -2, 4, 3.5f, 3, 8, WHITE, MAT_SOLID); box(&b, -3.8f, 3, 3.7f, 3.8f, 3.3f, 8.3f, 0x3a7f86, MAT_SOLID); } } DONE(6, 56);
    begin(&b, m, M_LIGHT, 300, 1200, 9000, 0); LEVELS(3) { level(&b); int n = d == 0 ? 16 : d == 1 ? 10 : 6; for (int i = 0; i < 5; i++) cyl(&b, 0, 0, mixf(3.1f, 2.0f, i / 5.f), mixf(3.1f, 2.0f, (i + 1) / 5.f), i ? i * 3.6f : -3, (i + 1) * 3.6f, n, i & 1 ? RED : WHITE, MAT_SOLID, 0); cyl(&b, 0, 0, 2.9f, 2.9f, 18, 18.4f, n, WHITE, MAT_SOLID, 1); if (!d) for (int i = 0; i < 10; i++) { float a = i * .6283f; beam(&b, v3(cosf(a) * 2.75f, 18.4f, sinf(a) * 2.75f), v3(cosf(a) * 2.75f, 19.4f, sinf(a) * 2.75f), .07f, .07f, WHITE, MAT_SOLID); } cyl(&b, 0, 0, 1.45f, 1.45f, 18.4f, 21, n, 0xffe9a8, MAT_GLASS, 0); cyl(&b, 0, 0, 1.9f, .1f, 21, 22.8f, n, RED, MAT_SOLID, 0); volume(&b, (Vol){3, -3, 9, 3, 0, 1, 3, 2.6f, W_WINDOW, W_WINDOW, 0, 0, MAT_SOLID, 0}); hip(&b, 3, -3, 9, 3, 3, 1.6f, .5f, W_TILE | W_B); } DONE(9, 23);
}
static void mine(Mesh *m) {
    B b; begin(&b, m, M_HEAD, 280, 1000, 7000, 0); LEVELS(3) { level(&b); const uint32_t P = gray(1); float w = d < 2 ? .7f : 1.0f; // the wheel over the shaft
        for (int k = -1; k <= 1; k += 2) { beam(&b, v3(k * 2.2f, 0, 1.8f), v3(k * 1.3f, 19, 0), w, w, P, MAT_PAINT); beam(&b, v3(k * 2.2f, 0, -1.8f), v3(k * 1.3f, 19, 0), w, w, P, MAT_PAINT); beam(&b, v3(k * 3.4f, 0, -13), v3(k * 1.3f, 18.4f, 0), w, w, P, MAT_PAINT); if (d < 2) for (int i = 0; i < 4; i++) { float y = 3.4f + i * 4, t = y / 19, x = k * mixf(2.2f, 1.3f, t), z = mixf(1.8f, 0, t); beam(&b, v3(x, y, z), v3(x, y, -z), .3f, .3f, P, MAT_PAINT); if (!d) { beam(&b, v3(x, y, z), v3(k * mixf(2.2f, 1.3f, t + .2f), y + 4, -mixf(1.8f, 0, t + .2f)), .2f, .2f, P, MAT_PAINT); if (k > 0) { beam(&b, v3(x, y, z), v3(-x, y, z), .3f, .3f, P, MAT_PAINT); beam(&b, v3(x, y, -z), v3(-x, y, -z), .3f, .3f, P, MAT_PAINT); } } } }
        const int n = d == 0 ? 16 : 8; for (int i = 0; i < n; i++) { float a = 6.2832f * i / n, c = 6.2832f * (i + 1) / n; beam(&b, v3(0, 20.4f + sinf(a) * 2.5f, cosf(a) * 2.5f), v3(0, 20.4f + sinf(c) * 2.5f, cosf(c) * 2.5f), .4f, .34f, DARK, MAT_SOLID); if (!d && !(i & 1)) beam(&b, v3(0, 20.4f, 0), v3(0, 20.4f + sinf(a) * 2.4f, cosf(a) * 2.4f), .12f, .12f, DARK, MAT_SOLID); } box(&b, -2.2f, 18.6f, -1.3f, 2.2f, 19.1f, 1.3f, STEEL, MAT_SOLID);
        volume(&b, (Vol){-5, -23, 5, -14, 0, 1, 5, 3, W_WINDOW | W_B, W_WINDOW | W_B, 0, 0, MAT_SOLID, 0}); gable(&b, -5, -23, 5, -14, 5, 2.2f, .5f, W_SHEET, gray(.95f), MAT_TRIM); if (d < 2) beam(&b, v3(0, 6.8f, -15), v3(0, 22.6f, -.8f), .12f, .12f, DARK, MAT_SOLID); } DONE(24, 24);
    begin(&b, m, M_ORE, 200, 700, 4000, 0); LEVELS(3) { level(&b); uint32_t s = 91; int n = d == 0 ? 14 : 8; float R[3] = {6.5f, 3.9f, 1.1f}, Y[4] = {-.8f, 2.1f, 4.0f, 4.6f}; V3 last[16]; for (int j = 0; j < 3; j++) { V3 ring[16]; for (int i = 0; i < n; i++) { float a = 6.2832f * i / n + rr(&s, -.12f, .12f), r = R[j] * rr(&s, .88f, 1.12f); ring[i] = v3(cosf(a) * r, Y[j] + rr(&s, -.2f, .2f), sinf(a) * r); } for (int i = 0; i < n; i++) { int k = (i + 1) % n; if (j) quad(&b, last[k], last[i], ring[i], ring[k], gray(rr(&s, .80f, 1.10f)), MAT_ROCK); if (j == 2) tri(&b, v3(0, Y[3], 0), ring[k], ring[i], gray(1.08f), MAT_ROCK); } memcpy(last, ring, sizeof last); } // a heap of ore under its conveyor
        beam(&b, v3(-15, 1.2f, 0), v3(0, 8.6f, 0), 1.5f, .5f, STEEL, MAT_SOLID); if (d < 2) { beam(&b, v3(-15, 1.6f, 0), v3(0, 9.0f, 0), 1.0f, .16f, 0x9a4a2c, MAT_SOLID); for (int k = -1; k <= 1; k += 2) { beam(&b, v3(-3.4f, 0, k * 1.6f), v3(-3.4f, 6.8f, k * .6f), .3f, .3f, gray(1), MAT_TRIM); beam(&b, v3(-9, 0, k * 1.4f), v3(-9, 4, k * .6f), .3f, .3f, gray(1), MAT_TRIM); } } box(&b, -18.5f, -2, -2.2f, -14.4f, 3.6f, 2.2f, gray(1), MAT_TRIM); } DONE(16, 9);
    begin(&b, m, M_PORTAL, 200, 700, 4000, 0); LEVELS(2) { level(&b); quad(&b, v3(-2.6f, -.5f, .2f), v3(2.6f, -.5f, .2f), v3(2.6f, 4.4f, .2f), v3(-2.6f, 4.4f, .2f), 0x0b0a0c, MAT_SOLID); for (int k = -1; k <= 1; k += 2) box(&b, k * 3 - .55f, -1.5f, -6, k * 3 + .55f, 4.6f, 1.2f, 0x8a6238, MAT_SOLID); box(&b, -4.2f, 4.4f, -6, 4.2f, 5.6f, 1.5f, 0x8a6238, MAT_SOLID); if (!d) { for (int i = 0; i < 9; i++) box(&b, -1.3f, -.05f, .6f + i * 1.3f, 1.3f, .1f, 1.0f + i * 1.3f, 0x6b4a30, MAT_SOLID); for (int k = -1; k <= 1; k += 2) box(&b, k * .75f - .06f, .08f, -1, k * .75f + .06f, .2f, 12, STEEL, MAT_SOLID); } } DONE(8, 6); // the way in, with rails
}

// ---- this world's own quay, jetties and bridges ----
static void settle(B *b, uint32_t from, float x, float z, float ax, float az, float slope) { // moves what was built since `from` into place: x runs along (ax, az), y rises by slope
    for (uint32_t i = from; i < b->m->nv; i++) { Vtx *v = &b->m->v[i]; float u = v->p[0], w = v->p[2], n = v->n[0], k = v->n[2]; v->p[0] = x + u * ax - w * az; v->p[1] += u * slope; v->p[2] = z + u * az + w * ax; v->n[0] = (int8_t)lrintf(n * ax - k * az); v->n[2] = (int8_t)lrintf(n * az + k * ax); }
    fresh(b);
}
static void quay(B *b, float L, float y) { // the front edge is z = 0, water in front of it
    box(b, -L, -11, -6.4f, L, y, 0, 0xbdb5a8, MAT_SOLID); quad(b, v3(-L, y + .01f, -.6f), v3(L, y + .01f, -.6f), v3(L, y + .01f, -6.4f), v3(-L, y + .01f, -6.4f), 0xffffff, MAT_SLAB); box(b, -L, y, -.6f, L, y + .26f, -.02f, 0xe4ddcf, MAT_SOLID); box(b, -L, -.5f, 0, L, .35f, .1f, 0x55574f, MAT_SOLID); // weed at the waterline
    quad(b, v3(-L, y + .015f, -1.45f), v3(L, y + .015f, -1.45f), v3(L, y + .015f, -1.75f), v3(-L, y + .015f, -1.75f), 0xf2b632, MAT_SOLID);
    for (int k = 0; k < 2; k++) { float z = k ? -19 : -3; box(b, -L + 3, y - .02f, z - .11f, L - 3, y + .07f, z + .11f, 0x4c4a4c, MAT_SOLID); }
    for (float x = -L + 4; x < L - 1; x += 7.6f) { box(b, x - .35f, -.7f, 0, x + .35f, y - .25f, .45f, DARK, MAT_SOLID); box(b, x - .5f, y - .9f, 0, x + .5f, y - .4f, .5f, 0x3b3f48, MAT_SOLID); }
    for (float x = -L + 8; x < L - 1; x += 15.2f) { cyl(b, x, -1.05f, .2f, .17f, y, y + .5f, 7, DARK, MAT_SOLID, 1); cyl(b, x, -1.05f, .34f, .34f, y + .5f, y + .66f, 7, DARK, MAT_SOLID, 1); }
    for (int e = -1; e <= 1; e += 2) box(b, e * L - .5f, y, -6.4f, e * L + .5f, y + .26f, -.6f, 0xe4ddcf, MAT_SOLID);
}
static void jetty(B *b, float L, float hw, float y) { // boards on posts, x runs out to sea
    const int big = hw > 2, n = (int)ceilf(L / 28), posts = (int)(L / 4.6f); for (int i = 0; i < n; i++) { float x0 = L * i / n, x1 = L * (i + 1) / n; panel(b, v3(x0, y, -hw), v3(x0, y, hw), v3(x1, y, hw), v3(x1, y, -hw), hw / 1.5f, (x1 - x0) / 2.1f, W_PLANK, 1.05f); }
    for (int e = -1; e <= 1; e += 2) { box(b, 0, y - .34f, e * hw - .09f, L, y + .02f, e * hw + .09f, 0x8a5f38, MAT_SOLID); if (big) { box(b, 1.5f, y + .98f, e * (hw - .12f) - .06f, L, y + 1.08f, e * (hw - .12f) + .06f, WHITE, MAT_SOLID); box(b, 1.5f, y + .52f, e * (hw - .12f) - .03f, L, y + .58f, e * (hw - .12f) + .03f, WHITE, MAT_SOLID); }
        for (int i = 0; i <= posts; i++) { float x = 1.5f + (L - 1.8f) * i / posts, up = big ? 1.1f : i & 1 ? .85f : .12f; cyl(b, x, e * (hw + (big ? -.12f : .05f)), .17f, .15f, -5, y + up, 6, 0x7a5432, MAT_SOLID, 1); if (up > .5f) cyl(b, x, e * (hw + (big ? -.12f : .05f)), .19f, .19f, y + up, y + up + .1f, 6, WHITE, MAT_SOLID, 1); } }
    box(b, L - .12f, y - .34f, -hw, L + .06f, y + .02f, hw, 0x8a5f38, MAT_SOLID); if (big) box(b, L - .16f, y + .98f, -hw + .1f, L - .04f, y + 1.08f, hw - .1f, WHITE, MAT_SOLID);
}
static void bridge(B *b, float L, float hw, float y, uint32_t road) {
    const float r = hw - 1.1f; box(b, -1, y - 1.0f, -hw, L + 1, y + .02f, hw, CONCRETE, MAT_SOLID); quad(b, v3(-1, y + .035f, r), v3(L + 1, y + .035f, r), v3(L + 1, y + .035f, -r), v3(-1, y + .035f, -r), road, MAT_SOLID);
    for (float x = 1; x < L - 2.8f; x += 7) quad(b, v3(x, y + .05f, .09f), v3(x + 2.8f, y + .05f, .09f), v3(x + 2.8f, y + .05f, -.09f), v3(x, y + .05f, -.09f), WHITE, MAT_SOLID);
    const int posts = (int)(L / 2.6f) + 1, legs = (int)(L / 17) + 1; for (int e = -1; e <= 1; e += 2) { float z = e * (hw - .14f); box(b, -1, y, fminf(e * r, e * hw), L + 1, y + .17f, fmaxf(e * r, e * hw), 0xe4ddcf, MAT_SOLID); box(b, -1, y + 1.05f, z - .07f, L + 1, y + 1.17f, z + .07f, gray(1.05f), MAT_TRIM); box(b, -1, y + .62f, z - .03f, L + 1, y + .68f, z + .03f, gray(1.05f), MAT_TRIM); for (int i = 0; i <= posts; i++) { float x = -.9f + (L + 1.8f) * i / posts; box(b, x - .05f, y + .1f, z - .05f, x + .05f, y + 1.05f, z + .05f, gray(1.05f), MAT_TRIM); } }
    for (int i = 0; i < legs; i++) { float x = L * (i + .5f) / legs; box(b, x - .7f, -13, -hw * .55f, x + .7f, y - 1.7f, hw * .55f, 0xb8b0a2, MAT_SOLID); box(b, x - 1.0f, y - 1.8f, -hw * .9f, x + 1.0f, y - .95f, hw * .9f, 0xc4bcae, MAT_SOLID); }
}
void works_build(Mesh *m, const State *s) {
    B b; begin(&b, m, M_TOWN, 1e7f, 1e7f, 1e7f, 1e7f); level(&b); const Yard *y = &s->town.port; uint32_t from = m->nv;
    if (y->half > 0) { quay(&b, y->half, y->y); settle(&b, from, y->x, y->z, y->ax, y->az, 0); }
    for (int i = 0; i < s->ndecks; i++) { const Deck *d = &s->decks[i]; float x = d->x1 - d->x0, z = d->z1 - d->z0, L = hyp(x, z); if (L < 1 || d->kind == DECK_QUAY) continue; from = m->nv; if (d->kind == DECK_PIER) jetty(&b, L, d->hw, d->y0); else bridge(&b, L, d->hw, d->y0, colour_of(s->world.kind, P_ROAD)); settle(&b, from, d->x0, d->z0, x / L, z / L, (d->y1 - d->y0) / L); }
    end(&b);
}

void built_build(Mesh *m) { houses(m); shops(m); blocks_(m); towers(m); civic(m); port(m); beach(m); traffic(m); landmarks(m); mine(m); }

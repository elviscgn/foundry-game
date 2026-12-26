// The planes. Bodies and engines are rings joined by a smooth skin, wings are real wing sections, and glass comes in panes with a frame around each.
// x points forward, wings lie along z.
#include "smooth.h"
#include "models.h"

typedef struct { float lead, tail, y, z, thick; } Slice; // one slice of a wing: front and back edge, height, how far out, how thick at its thickest

static uint32_t top_, low_, trim_; // the colours of the plane that is being made
#define MARK (*mat = MAT_PAINT, gray(1)) // the colour of the country it belongs to
#define PANE 0x1d3b49

// ---- wings ----
enum { FOIL = 11 }; static const float AT[FOIL] = {1, .74f, .42f, .16f, .035f, 0, .035f, .16f, .42f, .74f, 1}, HIGH[FOIL] = {-.02f, -.16f, -.36f, -.36f, -.2f, 0, .3f, .56f, .64f, .34f, .02f}; // round the section, from the back edge under it to the front and back over it
static void wing(B *b, const Slice *s, int n, float z0, int upright, Paint paint) { // upright: a fin at z0. Otherwise both wings
    for (int side = -1; side <= (upright ? -1 : 1); side += 2) { static V3 g[512], c[32]; static uint32_t col[512]; static uint8_t mat[512];
        for (int i = 0; i < n; i++) { const Slice q = s[i]; for (int j = 0; j < FOIL; j++) { const float x = mixf(q.lead, q.tail, AT[j]), h = q.thick * (upright ? (j < 5 ? -HIGH[10 - j] : HIGH[j]) : HIGH[j]); g[i * FOIL + j] = upright ? v3(x, q.y, z0 + h) : v3(x, q.y + h, (float)side * q.z); } c[i] = upright ? v3(mixf(q.lead, q.tail, .4f), q.y, z0) : v3(mixf(q.lead, q.tail, .4f), q.y, (float)side * q.z); }
        for (int i = 0; i + 1 < n; i++) for (int j = 0; j < FOIL - 1; j++) { int m = MAT_SOLID; uint32_t k = paint(i, j < 5 ? -1 : 1, &m); if ((!j || j == FOIL - 2) && i && i < n - 2) k = m == MAT_PAINT ? gray(.86f) : dim(k, .84f); col[i * (FOIL - 1) + j] = k; mat[i * (FOIL - 1) + j] = (uint8_t)m; } // the flaps along the back edge are a little darker
        skin(b, g, c, n, FOIL, 0, col, mat); }
}
static float over(const Slice *s, int n, float x, float z) { // how high the top of a wing is there
    int i = 0; while (i + 2 < n && s[i + 1].z < z) i++; const float t = clampf((z - s[i].z) / (s[i + 1].z - s[i].z), 0, 1), lead = mixf(s[i].lead, s[i + 1].lead, t), tail = mixf(s[i].tail, s[i + 1].tail, t), f = clampf((lead - x) / (lead - tail), 0, 1);
    int j = 5; while (j + 2 < FOIL && AT[j + 1] < f) j++; return mixf(s[i].y, s[i + 1].y, t) + mixf(s[i].thick, s[i + 1].thick, t) * mixf(HIGH[j], HIGH[j + 1], clampf((f - AT[j]) / (AT[j + 1] - AT[j]), 0, 1));
}
static void facing(B *b, const V3 p[4], V3 out, uint32_t col, int mat) { const V3 f = cross(sub(p[2], p[0]), sub(p[3], p[1])); if (dot(f, out) > 0) quad(b, p[0], p[1], p[2], p[3], col, mat); else quad(b, p[3], p[2], p[1], p[0], col, mat); } // seen from `out`
static void badge(B *b, const Slice *s, int n, float x, float z, float r) { // the mark of their country, painted on the wing: a diamond with a white edge
    static const float R[4] = {0, .34f, .66f, 1}; const int m = b->lod ? 8 : 20; for (int side = -1; side <= 1; side += 2) for (int k = 0; k < m; k++) for (int q = 0; q < 3; q++) {
        V3 p[4]; for (int e = 0; e < 4; e++) { const float a = 6.2832f * (float)(k + (e == 1 || e == 2)) / (float)m, l = r * R[q + (e > 1)] / (fabsf(cosf(a)) + fabsf(sinf(a))), X = x + cosf(a) * l, Z = z + sinf(a) * l; p[e] = v3(X, over(s, n, X, Z) + .035f, Z * (float)side); }
        const uint32_t col = q == 2 ? 0xf4f1e8 : gray(1); const int mat = q == 2 ? MAT_SOLID : MAT_PAINT; facing(b, p, v3(0, 1, 0), col, mat); }
}
static void crest(B *b, Ring o, float r) { // the same mark on both sides of the body
    static const float R[4] = {0, .34f, .66f, 1}; const int m = b->lod ? 8 : 20; for (int side = -1; side <= 1; side += 2) for (int k = 0; k < m; k++) for (int q = 0; q < 3; q++) {
        V3 p[4]; for (int e = 0; e < 4; e++) { const float a = 6.2832f * (float)(k + (e == 1 || e == 2)) / (float)m, l = r * R[q + (e > 1)] / (fabsf(cosf(a)) + fabsf(sinf(a))), Y = sinf(a) * l, h = Y > 0 ? o.up : o.down; p[e] = v3(o.x + cosf(a) * l, o.y + Y, (float)side * (o.w * powf(fmaxf(1 - powf(fabsf(Y) / h, o.e), 0), 1 / o.e) + .045f)); }
        const uint32_t col = q == 2 ? 0xf4f1e8 : gray(1); const int mat = q == 2 ? MAT_SOLID : MAT_PAINT; facing(b, p, v3(0, 0, (float)side), col, mat); }
}

// ---- parts ----
static uint32_t all_glass(int i, float up, int *mat) { *mat = MAT_GLASS; return PANE; }
static uint32_t cowl(int i, float up, int *mat) { return i >= 7 ? 0x17191b : i == 6 ? dim(trim_, 1.5f) : i == 5 ? MARK : i == 3 ? dim(up > -.2f ? top_ : low_, .6f) : up > -.2f ? top_ : low_; }
static uint32_t hub(int i, float up, int *mat) { return MARK; }
static void dome(B *b, float x, float y, float r, float tall, float guns) { // a glass turret, its guns point back or, if guns is above 0, forward
    Ring q[7]; for (int i = 0; i < 7; i++) { const float t = -cosf(3.1416f * (float)i / 6), l = sqrtf(fmaxf(1 - t * t, .002f)); q[i] = (Ring){x + t * r, y, l * r * .82f, l * tall, .1f, 2.2f}; } pod(b, q, 7, b->lod ? 6 : 10, 0, all_glass);
    if (b->lod < 2) for (int k = -1; k <= 1; k += 2) beam(b, v3(x, y + tall * .45f, .16f * (float)k), v3(x + guns, y + tall * .62f, .16f * (float)k), .075f, .075f, 0x1b1d1f, MAT_SOLID);
}
static void screw(B *b, float x, float y, float z, float r, int blades, float turn) { // blades that are twisted, with yellow tips
    static const Ring H[5] = {{-.05f, 0, .3f, .3f, .3f, 2}, {.2f, 0, .29f, .29f, .29f, 2}, {.45f, 0, .22f, .22f, .22f, 2}, {.62f, 0, .11f, .11f, .11f, 2}, {.67f, 0, .01f, .01f, .01f, 2}}; Ring h[5]; for (int i = 0; i < 5; i++) h[i] = H[i], h[i].x += x, h[i].y = y; if (b->lod < 2) pod(b, h, 5, b->lod ? 6 : 10, z, hub);
    for (int k = 0; k < blades; k++) { const float a = turn + 6.2832f * (float)k / (float)blades; const V3 o = v3(0, cosf(a), sinf(a)), s = v3(0, -o.z, o.y); static const float W[4] = {.1f, .2f, .19f, .1f}, T[4] = {.17f, .12f, .06f, .03f}, L[4] = {.14f, .45f, .84f, 1}; const V3 c = v3(x + .15f, y, z);
        for (int q = 0; q < 3; q++) { V3 p[4]; for (int e = 0; e < 4; e++) { const int i = q + (e > 1); const float g = e == 0 || e == 3 ? -1 : 1; p[e] = add(c, add(mul(o, L[i] * r), add(mul(s, g * W[i] * r * .42f), v3(g * T[i], 0, 0)))); } const uint32_t col = q == 2 ? 0xe9b32c : 0x25282b; quad(b, p[0], p[1], p[2], p[3], col, MAT_SOLID); quad(b, p[3], p[2], p[1], p[0], col, MAT_SOLID); } }
}
static void radial(B *b, float x, float y, float z, float r, float back, float turn, int blades) { // a round engine: open in front, with its cooling flaps, and a long tail over the wing
    const Ring R[10] = {{x - back, y + .1f, .05f, .05f, .05f, 2}, {x - back * .72f, y + .06f, r * .48f, r * .48f, r * .5f, 2}, {x - back * .42f, y, r * .84f, r * .84f, r * .86f, 2}, {x - 1.32f * r, y, r * .95f, r * .95f, r * .95f, 2}, {x - 1.2f * r, y, r * 1.04f, r * 1.04f, r * 1.04f, 2}, {x - .34f * r, y, r * 1.03f, r * 1.03f, r * 1.03f, 2}, {x - .08f * r, y, r * .95f, r * .95f, r * .95f, 2}, {x, y, r * .8f, r * .8f, r * .8f, 2}, {x - .1f * r, y, r * .68f, r * .68f, r * .68f, 2}, {x - .45f * r, y, r * .05f, r * .05f, r * .05f, 2}};
    pod(b, R, 10, b->lod ? b->lod > 1 ? 6 : 9 : 18, z, cowl); if (!b->lod) { for (int i = 0; i < 9; i++) { const float a = .7f * (float)i; beam(b, v3(x - .2f * r, y + cosf(a) * r * .2f, z + sinf(a) * r * .2f), v3(x - .2f * r, y + cosf(a) * r * .68f, z + sinf(a) * r * .68f), .17f * r, .2f * r, 0x6d7276, MAT_SOLID); } beam(b, v3(x - 1.2f * r, y - r * .75f, z + r * .5f), v3(x - 2.1f * r, y - r * .82f, z + r * .52f), .16f * r, .16f * r, 0x4a3a30, MAT_SOLID); }
    screw(b, x, y, z, r * 2.25f, blades, turn);
}

// ---- 1: two engines, slim, one tall fin ----
static uint32_t planes(int i, float up, int *mat) { return up > 0 ? top_ : low_; }
static uint32_t tips(int i, float up, int *mat) { return i >= 4 ? MARK : up > 0 ? top_ : low_; }
static uint32_t fin(int i, float up, int *mat) { return i >= 2 ? MARK : top_; }
static uint32_t fort(int i, float up, int *mat) { if ((i >= 29 && i < 31 && up > .1f && up < .6f) || i >= 32) { *mat = MAT_GLASS; return PANE; } return i >= 5 && i < 7 ? MARK : i >= 26 && i < 32 && up > .75f ? 0x3c4a3f : up > -.25f ? top_ : low_; }
static void big_four(Mesh *m, int id) {
    B b; begin(&b, m, id, 260, 900, 9000, 0); LEVELS(3) { level(&b); stand(0, 0, 0, 0); top_ = 0xb9c2c7; low_ = 0x9aa5ab; frame_ = trim_ = 0x7d898f; Ring f[64];
        static const Ring R[10] = {{-11.6f, .8f, .2f, .22f, .22f, 2}, {-10.4f, .75f, .42f, .5f, .5f, 2}, {-7.6f, .5f, .72f, .84f, .8f, 2}, {-3.6f, .2f, .98f, 1.12f, 1.1f, 2}, {.4f, 0, 1.08f, 1.24f, 1.24f, 2}, {3.6f, 0, 1.08f, 1.3f, 1.24f, 2}, {6.4f, 0, 1.02f, 1.24f, 1.14f, 2}, {8.1f, -.08f, .86f, .86f, .92f, 2}, {9.2f, -.16f, .58f, .56f, .6f, 2}, {9.75f, -.2f, .05f, .05f, .05f, 2}}; const int n = finer(R, 10, 4, f); pod(&b, f, n, d ? d > 1 ? 7 : 10 : 20, 0, fort);
        static const Ring C[7] = {{3.3f, 1.16f, .3f, .06f, .1f, 2.4f}, {3.9f, 1.16f, .62f, .46f, .1f, 2.6f}, {4.7f, 1.14f, .7f, .66f, .1f, 2.6f}, {5.6f, 1.12f, .7f, .66f, .1f, 2.6f}, {6.3f, 1.06f, .62f, .4f, .1f, 2.5f}, {6.8f, 1, .4f, .14f, .1f, 2.4f}, {7, .96f, .2f, .05f, .1f, 2.2f}}; pod(&b, C, 7, d ? 8 : 14, 0, all_glass); dome(&b, 1.9f, 1.2f, .68f, .58f, 1.7f); dome(&b, -11, .9f, .62f, .4f, -1.7f); if (!d) dome(&b, -3.4f, 1.15f, .66f, .4f, -1.6f);
        static const Slice W[7] = {{3.6f, -1.6f, -.5f, .5f, .95f}, {3.3f, -1.4f, -.36f, 4, .82f}, {2.6f, -1.15f, -.04f, 8, .6f}, {2, -.95f, .24f, 11.4f, .42f}, {1.5f, -.7f, .42f, 13.8f, .28f}, {1.1f, -.45f, .52f, 14.8f, .16f}, {.4f, 0, .56f, 15.2f, .04f}}, T[6] = {{-8, -10.7f, .72f, .1f, .34f}, {-8.35f, -10.75f, .76f, 2.6f, .28f}, {-8.75f, -10.7f, .8f, 4.6f, .2f}, {-9.05f, -10.6f, .82f, 5.4f, .15f}, {-9.3f, -10.4f, .83f, 5.8f, .1f}, {-9.7f, -10.1f, .84f, 6, .03f}}, F[7] = {{-3.4f, -10.9f, 1, 0, .16f}, {-6, -11.1f, 1.5f, 0, .24f}, {-7.8f, -11.3f, 2.4f, 0, .28f}, {-8.8f, -11.5f, 3.6f, 0, .24f}, {-9.6f, -11.5f, 4.7f, 0, .18f}, {-10.1f, -11.4f, 5.1f, 0, .12f}, {-10.7f, -11.1f, 5.3f, 0, .03f}};
        wing(&b, W, 7, 0, 0, tips); wing(&b, T, 6, 0, 0, planes); wing(&b, F, 7, 0, 1, fin); for (int k = -1; k <= 1; k += 2) { radial(&b, 5.2f, -.4f, 4 * (float)k, .82f, 6, .2f + (float)k * .4f, 3); radial(&b, 4.5f, -.06f, 8.2f * (float)k, .8f, 5.4f, 1 + (float)k * .3f, 3); } if (d < 2) { badge(&b, W, 7, .5f, 11, 1.4f); crest(&b, (Ring){-4.9f, .3f, .9f, 1.02f, 1, 2}, .84f); } } DONE(16, 6.4f);
}
// ---- 3: twin fins, a square body and a high wing ----
void air_build(Mesh *m) { big_four(m, M_BOMBER); }

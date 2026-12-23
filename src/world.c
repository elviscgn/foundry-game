// The hour 1 island: shape, colours, village, pier, mine, ship and distant rival.
#include "game.h"
#include <math.h>
#include <string.h>

typedef struct { float x, y, z; } V3;
typedef uint32_t Col; // 0xRRGGBB
static V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static V3 add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 mul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 norm(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-9f ? mul(a, 1 / l) : v3(0, 1, 0); }
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static float sat(float t) { return fminf(fmaxf(t, 0), 1); }
static float smooth(float a, float b, float x) { float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }

static uint32_t hash(int x, int z, uint32_t salt) {
    uint32_t h = (uint32_t)x * 0x9e3779b1u ^ ((uint32_t)z * 0x85ebca77u + salt * 0x27d4eb2fu);
    h ^= h >> 15; h *= 0xc2b2ae3du; h ^= h >> 13; h *= 0x165667b1u; return h ^ h >> 16;
}
static float rnd(int x, int z, uint32_t salt) { return (hash(x, z, salt) >> 8) * 0x1p-24f; }
static float noise(float x, float z, uint32_t salt) { // -1..1
    float fx = floorf(x), fz = floorf(z), u = x - fx, w = z - fz; int i = (int)fx, j = (int)fz;
    u = u * u * (3 - 2 * u); w = w * w * (3 - 2 * w);
    return 2 * mix(mix(rnd(i, j, salt), rnd(i + 1, j, salt), u), mix(rnd(i, j + 1, salt), rnd(i + 1, j + 1, salt), u), w) - 1;
}
static float fbm(float x, float z, uint32_t s) { return noise(x, z, s) * .55f + noise(x * 2.1f, z * 2.1f, s + 1) * .3f + noise(x * 4.3f, z * 4.3f, s + 2) * .15f; }
static float seg(float x, float z, float ax, float az, float bx, float bz) {
    float dx = bx - ax, dz = bz - az, t = sat(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz));
    return hypotf(x - ax - dx * t, z - az - dz * t);
}

static const float PATHS[][4] = { // dirt tracks
    {47, -5, 70, -4}, {70, -4, 98, 4}, {98, 4, 112, -30}, {112, -30, 116, -66},
    {98, 4, 92, 40}, {92, 40, 66, 84}, {66, 84, 38, 116}, {38, 116, 22, 140}, {70, -4, 66, -40},
};
static float path_dist(float x, float z) {
    float d = 1e9f, w = noise(x * .11f, z * .11f, 40) * 1.6f;
    for (unsigned i = 0; i < sizeof PATHS / sizeof *PATHS; i++) d = fminf(d, seg(x + w, z - w, PATHS[i][0], PATHS[i][1], PATHS[i][2], PATHS[i][3]));
    return d;
}
static float mine_dist(float x, float z) { return seg(x, z, 114, -64, 152, -100); }
static float hill_dist(float x, float z) { return hypotf(x - 18, (z - 154) * 1.1f) + fbm(x * .03f, z * .03f, 21) * 16; }
static float mesa_dist(float x, float z) { return hypotf((x - 195) * .85f, z + 135) + fbm(x * .022f, z * .022f, 11) * 24; }

static float height(float x, float z) {
    float coast = fbm(x * .012f, z * .012f, 3);
    float land = 292 * (1 + .13f * coast) - hypotf(x - 70, (z - 10) * 1.05f);
    float t = sat((-55 - x) / 365);
    float bay = seg(x, z, -55, -5, -420, -80) - (85 + 70 * t) + fbm(x * .03f, z * .03f, 5) * 13;
    float s = fminf(land, bay), h;
    if (s < 0) h = fmaxf(-14, s * .13f);
    else h = fminf(s, 18) * .095f + smooth(16, 75, s) * (4.5f + 4.5f * fbm(x * .018f, z * .018f, 7));
    float v = smooth(72, 40, hypotf((x - 86) * 1.15f, z - 2)); // the village needs level ground
    if (s > 0) h = mix(h, fminf(h, 2.6f + .4f * noise(x * .06f, z * .06f, 9)), v);
    h += smooth(66, 14, hill_dist(x, z)) * 25;
    float m = mesa_dist(x, z);
    h += smooth(108, 82, m) * 27 + smooth(80, 70, m) * 20 + smooth(70, 0, m) * 3;
    float rough = smooth(3, 14, h); // angular rock, but only off the beach
    h += rough * noise(x * .16f, z * .16f, 13) * 1.1f;
    float d = mine_dist(x, z);
    if (d < 40) h = fminf(h, 3.0f + fmaxf(0, d - 6.5f) * 2.4f);
    float p = path_dist(x, z);
    if (h > 2.5f) h -= smooth(4, 1, p) * .25f;
    return h;
}

void world_heights(State *s) {
    for (int j = 0; j < GRID; j++) for (int i = 0; i < GRID; i++)
        s->h[j][i] = height(i * CELL - WORLD / 2, j * CELL - WORLD / 2);
}

// ---- mesh building ----
typedef struct { Mesh *m; V3 o; float c, s, k; int mat, full; } B; // origin, yaw, scale
static Col shade(Col c, float k) {
    int r = (int)((c >> 16) * k), g = (int)((c >> 8 & 255) * k), b = (int)((c & 255) * k);
    r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b;
    return (Col)(r << 16 | g << 8 | b);
}
static Col blend(Col a, Col b, float t) {
    t = sat(t); Col o = 0;
    for (int i = 0; i < 24; i += 8) o |= (Col)mix(a >> i & 255, b >> i & 255, t) << i;
    return o;
}
static V3 xf(const B *b, V3 p) { p = mul(p, b->k); return v3(b->o.x + p.x * b->c - p.z * b->s, b->o.y + p.y, b->o.z + p.x * b->s + p.z * b->c); }
static void put(B *b, V3 p, V3 n, Col c, float sway) {
    if (b->m->nv >= b->m->cap) { b->full = 1; return; }
    b->m->v[b->m->nv++] = (Vtx){{p.x, p.y, p.z}, {(int8_t)(n.x * 127), (int8_t)(n.y * 127), (int8_t)(n.z * 127), (int8_t)b->mat},
        {c >> 16, c >> 8 & 255, c & 255, (uint8_t)(sat(sway) * 255)}};
}
static void tri_n(B *b, V3 p, V3 q, V3 r, V3 n, Col c, Col d, Col e, float s0, float s1, float s2) { put(b, p, n, c, s0); put(b, q, n, d, s1); put(b, r, n, e, s2); }
static void tri(B *b, V3 p, V3 q, V3 r, Col c) { // counter-clockwise from outside
    p = xf(b, p); q = xf(b, q); r = xf(b, r); V3 n = norm(cross(sub(q, p), sub(r, p)));
    tri_n(b, p, q, r, n, c, c, c, 0, 0, 0);
}
static void quad(B *b, V3 p, V3 q, V3 r, V3 s, Col c) { tri(b, p, q, r, c); tri(b, p, r, s, c); }
// p,q at the bottom, r,s at the top: darker towards the ground, a free bit of corner shading.
static void wall(B *b, V3 p, V3 q, V3 r, V3 s, Col c) {
    p = xf(b, p); q = xf(b, q); r = xf(b, r); s = xf(b, s); V3 n = norm(cross(sub(q, p), sub(r, p))); Col d = shade(c, .72f);
    tri_n(b, p, q, r, n, d, d, c, 0, 0, 0); tri_n(b, p, r, s, n, d, c, c, 0, 0, 0);
}
static void box(B *b, float x0, float y0, float z0, float x1, float y1, float z1, Col c) {
    wall(b, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), c);
    wall(b, v3(x1, y0, z0), v3(x0, y0, z0), v3(x0, y1, z0), v3(x1, y1, z0), c);
    wall(b, v3(x1, y0, z1), v3(x1, y0, z0), v3(x1, y1, z0), v3(x1, y1, z1), c);
    wall(b, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), c);
    quad(b, v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0), v3(x0, y1, z0), c);
    quad(b, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y0, z1), v3(x0, y0, z1), shade(c, .6f));
}
static void beam(B *b, V3 p, V3 q, float r, Col c) { // square bar between two points
    V3 d = norm(sub(q, p)), u = norm(cross(d, fabsf(d.y) > .9f ? v3(1, 0, 0) : v3(0, 1, 0))), w = cross(d, u), a[4];
    for (int i = 0; i < 4; i++) a[i] = mul(add(mul(u, i == 0 || i == 3 ? 1 : -1), mul(w, i < 2 ? 1 : -1)), r);
    for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; quad(b, add(p, a[j]), add(p, a[i]), add(q, a[i]), add(q, a[j]), c); }
    quad(b, add(q, a[3]), add(q, a[2]), add(q, a[1]), add(q, a[0]), c);
}
static B at(Mesh *m, float x, float y, float z, float yaw, float k) { return (B){m, {x, y, z}, cosf(yaw), sinf(yaw), k, MAT_SOLID, 0}; }

static const float IX = .525731f, IZ = .850651f;
static void blob(B *b, V3 c, V3 r, float jag, int split, uint32_t id, Col col, float flat_y) {
    const V3 P[12] = {{-IX,0,IZ},{IX,0,IZ},{-IX,0,-IZ},{IX,0,-IZ},{0,IZ,IX},{0,IZ,-IX},{0,-IZ,IX},{0,-IZ,-IX},{IZ,IX,0},{-IZ,IX,0},{IZ,-IX,0},{-IZ,-IX,0}};
    static const uint8_t F[20][3] = {{0,1,4},{0,4,9},{9,4,5},{4,8,5},{4,1,8},{8,1,10},{8,10,3},{5,8,3},{5,3,2},{2,3,7},{7,3,10},{7,10,6},{7,6,11},{11,6,0},{0,6,1},{6,10,1},{9,11,0},{9,2,11},{9,5,2},{7,11,2}};
    for (int f = 0; f < 20; f++) {
        V3 t[6] = {P[F[f][0]], P[F[f][1]], P[F[f][2]]};
        for (int i = 0; i < 3; i++) t[3 + i] = norm(add(t[i], t[(i + 1) % 3]));
        V3 q[6];
        for (int i = 0; i < 6; i++) {
            float k = 1 + jag * (2 * rnd((int)lroundf(t[i].x * 97) + (int)lroundf(t[i].y * 991), (int)lroundf(t[i].z * 97), id) - 1);
            q[i] = v3(c.x + t[i].x * r.x * k, c.y + fmaxf(t[i].y, flat_y) * r.y * k, c.z + t[i].z * r.z * k);
        }
        Col k = shade(col, .94f + .12f * rnd(f, 3, id));
        if (!split) tri(b, q[0], q[1], q[2], k);
        else { tri(b, q[0], q[3], q[5], k); tri(b, q[3], q[1], q[4], k); tri(b, q[5], q[4], q[2], k); tri(b, q[3], q[4], q[5], k); }
    }
}

// ---- things ----
typedef struct { float x, z, yaw, k; uint32_t id; } Thing;
static void palm(Mesh *m, Thing t, float y) {
    B b = at(m, t.x, y - .3f, t.z, 0, 1);
    float H = (6.5f + 3.5f * rnd(t.id, 1, 60)) * t.k, lean = 1 + 2.2f * rnd(t.id, 2, 60);
    V3 dir = v3(cosf(t.yaw), 0, sinf(t.yaw)), prev = b.o; 
    enum { S = 8, N = 6 };
    for (int i = 0; i < S; i++) {
        float a = (float)i / S, e = (float)(i + 1) / S;
        V3 p = prev, q = add(b.o, add(mul(dir, lean * e * e), v3(0, H * e, 0)));
        float r0 = mix(.3f, .17f, a) * t.k * 1.12f, r1 = mix(.3f, .17f, e) * t.k * .92f; // stepped rings
        Col c = shade(i & 1 ? 0x9a6a42 : 0x8a5c38, .95f + .1f * rnd(t.id, i, 61));
        for (int k = 0; k < N; k++) {
            float u = k * 6.2832f / N, w = (k + 1) * 6.2832f / N;
            V3 A = v3(cosf(u), 0, sinf(u)), D = v3(cosf(w), 0, sinf(w)), n = norm(add(A, D));
            V3 p0 = add(p, mul(A, r0)), p1 = add(p, mul(D, r0)), q0 = add(q, mul(A, r1)), q1 = add(q, mul(D, r1));
            tri_n(&b, p0, q0, q1, n, c, c, c, a * a * .3f, e * e * .3f, e * e * .3f); tri_n(&b, p0, q1, p1, n, c, c, c, a * a * .3f, e * e * .3f, a * a * .3f);
        }
        prev = q;
    }
    enum { FR = 13, L = 7 };
    for (int f = 0; f < FR; f++) {
        float yaw = f * 6.2832f / FR + rnd(t.id, f, 62) * .5f, len = (3.7f + 1.2f * rnd(t.id, f, 63)) * t.k, lift = .25f + .75f * rnd(t.id, f, 64);
        V3 d = v3(cosf(yaw), 0, sinf(yaw)), side = v3(-d.z, 0, d.x);
        Col c = blend(0x3f8f2c, 0x86bf32, rnd(t.id, f, 65));
        V3 sp[L + 1];
        for (int i = 0; i <= L; i++) { float a = (float)i / L; sp[i] = add(prev, add(mul(d, len * (a - .18f * a * a)), v3(0, len * (lift * a - (.55f + lift * .65f) * a * a), 0))); }
        for (int i = 0; i < L; i++) for (int h = -1; h <= 1; h += 2) { // serrated leaf, folded along its spine
            float a = (float)i / L, wd = .80f * t.k * sinf(3.14f * (.16f + .8f * a));
            V3 tip = add(add(sp[i], mul(sub(sp[i + 1], sp[i]), 1.35f)), add(mul(side, h * wd), v3(0, -.32f * wd, 0)));
            V3 p = sp[i], q = sp[i + 1], n = norm(cross(sub(q, p), sub(tip, p))); if (n.y < 0) n = mul(n, -1);
            n = norm(add(n, v3(0, .5f, 0))); Col e = shade(c, h > 0 ? 1 : .86f);
            tri_n(&b, p, q, tip, n, shade(e, .9f), e, shade(e, 1.12f), .3f + .5f * a, .35f + .55f * a, .4f + .6f * a);
        }
    }
}

static const Col PAINT[] = {0x3fa6a0, 0xe0a83a, 0xe2694a, 0xefe3c8, 0x5a8fc4, 0xb98a5e, 0xd98f86, 0x86b06a};
static const Col TIN[] = {0xb9bdb8, 0xa9b0b0, 0xa8583a, 0x8d4a32, 0xc9c6bb, 0x6f97a0, 0x9a6a4c};
static void house(State *s, Mesh *m, Thing t, float y) {
    uint32_t id = t.id; B b = at(m, t.x, y, t.z, t.yaw, 1);
    float w = 2.6f + 1.5f * rnd(id, 0, 70), d = 2.1f + .9f * rnd(id, 1, 70), h = 2.5f + .7f * rnd(id, 2, 70);
    Col paint = PAINT[hash(id, 3, 70) % 8], trim = shade(paint, .6f), wood = 0x7a5436;
    if (s->nblocks < MAX_HOUSES) s->blocks[s->nblocks++] = (Block){t.x, t.z, w, d, b.c, b.s};
    box(&b, -w - .15f, -1.5f, -d - .15f, w + .15f, .22f, d + .15f, 0xa79c8a);
    box(&b, -w, .2f, -d, w, h, d, paint);
    for (int i = 0; i < 3; i++) if (rnd(id, i, 71) < .6f) { // patches nailed over the walls
        float x = mix(-w + .5f, w - .5f, rnd(id, i, 72)), yy = mix(.5f, h - 1, rnd(id, i, 73));
        box(&b, x - .4f, yy, -d - .05f, x + .4f, yy + .7f, -d, TIN[hash(id, i, 74) % 7]);
    }
    float dx = mix(-w + .8f, w - .8f, rnd(id, 4, 70));
    box(&b, dx - .5f, .2f, d, dx + .5f, 2.15f, d + .06f, wood); box(&b, dx - .4f, .2f, d, dx + .4f, 2.05f, d + .1f, shade(PAINT[hash(id, 5, 70) % 8], .75f));
    for (int k = -1; k <= 1; k += 2) { float x = k * w * .55f; if (fabsf(x - dx) < 1.15f) continue;
        box(&b, x - .5f, 1.05f, d, x + .5f, 1.95f, d + .07f, trim); box(&b, x - .38f, 1.15f, d, x + .38f, 1.85f, d + .1f, 0x24353c); }
    box(&b, w, 1.1f, -.5f, w + .07f, 1.9f, .5f, trim); box(&b, w, 1.2f, -.38f, w + .1f, 1.8f, .38f, 0x24353c);
    // Corrugated roof: strips of mismatched sheet, each folded to a ridge.
    int gable = rnd(id, 6, 70) < .7f, n = 12; float ov = .45f, rise = gable ? 1.25f : .8f; Col base = TIN[hash(id, 7, 70) % 7], other = TIN[hash(id, 8, 70) % 7];
    for (int i = 0; i < n; i++) {
        float x0 = mix(-w - ov, w + ov, (float)i / n), x1 = mix(-w - ov, w + ov, (i + 1.f) / n), xm = (x0 + x1) / 2, r = .07f;
        for (int k = 0; k < (gable ? 2 : 1); k++) {
            float z0 = gable ? (k ? -d - ov : d + ov) : d + ov, z1 = gable ? 0 : -d - ov, y0 = h - .12f, y1 = h + rise;
            Col c = shade(rnd(id * 7 + i / 3, k, 75) < .3f ? other : base, .92f + .14f * rnd(id + i, k, 76));
            V3 a = v3(x0, y0, z0), e = v3(xm, y0 + r, z0), f = v3(x1, y0, z0), A = v3(x0, y1, z1), E = v3(xm, y1 + r, z1), F = v3(x1, y1, z1);
            if (k) { quad(&b, e, a, A, E, c); quad(&b, f, e, E, F, shade(c, .9f)); } else { quad(&b, a, e, E, A, c); quad(&b, e, f, F, E, shade(c, .9f)); }
        }
    }
    for (int k = -1; k <= 1; k += 2) { // gable ends
        float x = k * w; V3 a = v3(x, h, d), e = v3(x, h, -d), top = v3(x, h + rise * (gable ? .8f : .75f), gable ? 0 : -d);
        if (k > 0) tri(&b, a, e, top, shade(paint, .92f)); else tri(&b, e, a, top, shade(paint, .92f));
    }
    if (!gable) quad(&b, v3(w, h, -d), v3(-w, h, -d), v3(-w, h + rise * .75f, -d), v3(w, h + rise * .75f, -d), shade(paint, .92f));
    if (rnd(id, 9, 70) < .5f) { // porch
        box(&b, -w, .0f, d, w, .2f, d + 1.7f, wood);
        for (int k = -1; k <= 1; k += 2) box(&b, k * (w - .15f) - .07f, .2f, d + 1.5f, k * (w - .15f) + .07f, 2.2f, d + 1.64f, shade(wood, 1.15f));
        quad(&b, v3(-w - .2f, 2.1f, d + 1.9f), v3(w + .2f, 2.1f, d + 1.9f), v3(w + .2f, h - .1f, d), v3(-w - .2f, h - .1f, d), other);
    }
    for (int i = 0; i < 3; i++) if (rnd(id, i, 77) < .55f) { // clutter
        float x = -w - .7f - .1f * i, z = -d + .8f + i * 1.2f;
        box(&b, x - .35f, -.3f, z - .35f, x + .35f, .45f + .3f * rnd(id, i, 78), z + .35f, i & 1 ? 0x2f6f8f : 0x9b7146);
    }
}

static void boat(Mesh *m, float x, float y, float z, float yaw, Col c, float k) {
    B b = at(m, x, y, z, yaw, k); enum { S = 7 }; V3 L[S], R[S], K[S];
    for (int i = 0; i < S; i++) { float t = (float)i / (S - 1), w = .95f * powf(sinf(3.14159f * (.12f + .83f * t)), .6f), sh = .25f * (2 * t - 1) * (2 * t - 1);
        float px = mix(-2.8f, 3.1f, t); L[i] = v3(px, .75f + sh * 1.6f, -w); R[i] = v3(px, .75f + sh * 1.6f, w); K[i] = v3(px * .86f, -.25f + sh * .8f, 0); }
    for (int i = 0; i + 1 < S; i++) {
        quad(&b, K[i], K[i + 1], R[i + 1], R[i], c); quad(&b, K[i + 1], K[i], L[i], L[i + 1], c);
        V3 u = v3(0, -.3f, 0); quad(&b, add(R[i], u), add(R[i + 1], u), add(L[i + 1], u), add(L[i], u), 0x8b6542);
        beam(&b, R[i], R[i + 1], .06f, 0xf2ead6); beam(&b, L[i], L[i + 1], .06f, 0xf2ead6);
    }
    quad(&b, K[0], R[0], L[0], K[0], c);
    for (int i = -1; i <= 1; i++) box(&b, i * 1.2f - .16f, .55f, -.75f, i * 1.2f + .16f, .64f, .75f, 0xb98a5e);
}

static void pier(Mesh *m) {
    B b = at(m, 0, 0, -5, 0, 1); int n = 0;
    for (float x = -8; x < 47; x += .62f, n++) { // uneven planks
        float y = 1.7f + .07f * (rnd(n, 0, 80) - .5f), e = .25f * rnd(n, 1, 80);
        if (rnd(n, 2, 80) < .04f) continue;
        box(&b, x, y - .1f, -1.5f - e, x + .55f, y, 1.5f + .25f * rnd(n, 3, 80), shade(0x9c7550, .8f + .35f * rnd(n, 4, 80)));
    }
    for (int i = 0; i < 12; i++) for (int k = -1; k <= 1; k += 2) {
        float x = -7 + i * 4.6f; if (x > 40) continue;
        float l = .35f * (rnd(i, k, 81) - .5f), top = 1.9f + .8f * rnd(i, k, 82) * (i % 2 == 0);
        beam(&b, v3(x + l, -9, k * 1.55f), v3(x, top, k * 1.6f), .13f, 0x6b4c34);
    }
    for (int k = -1; k <= 1; k += 2) beam(&b, v3(-8, 1.52f, k * 1.2f), v3(47, 1.52f, k * 1.2f), .1f, 0x5d4230);
    box(&b, -6.5f, 1.7f, .3f, -5.6f, 2.4f, 1.2f, 0xb07f4c); box(&b, -5.4f, 1.7f, .5f, -4.7f, 2.2f, 1.2f, 0x9b7146); box(&b, -6.3f, 2.4f, .4f, -5.7f, 2.9f, 1, 0xb98a5e);
}

static void mine(State *s, Mesh *m) {
    float yaw = atan2f(-36, 38), y = ground_at(s, 146, -94.3f); // tunnel runs along local +x
    B b = at(m, 146, y - .1f, -94.3f, yaw, 1);
    Col wd = 0x7d5a3a; 
    for (int i = 0; i < 4; i++) { float x = -9 + i * 3.2f, w = 2.5f;
        box(&b, x - .2f, -.6f, -w - .2f, x + .2f, 3.3f, -w + .2f, wd); box(&b, x - .2f, -.6f, w - .2f, x + .2f, 3.3f, w + .2f, wd); box(&b, x - .25f, 3.3f, -w - .6f, x + .25f, 3.75f, w + .6f, shade(wd, 1.15f)); }
    for (int i = 0; i < 9; i++) { float z = -2.8f + i * .63f; box(&b, -9.2f, 3.75f, z, 1.6f, 3.87f, z + .56f, shade(0x94704b, .8f + .3f * rnd(i, 0, 85))); }
    box(&b, .8f, -.6f, -3.3f, 7, 5.4f, 3.3f, 0xa8482c); // rock face
    quad(&b, v3(.78f, 0, -2.1f), v3(.78f, 0, 2.1f), v3(.78f, 3.2f, 2.1f), v3(.78f, 3.2f, -2.1f), 0x120d0c);
    for (int i = 0; i < 26; i++) box(&b, -32 + i * 1.25f, -.12f, -.85f, -31.7f + i * 1.25f, .1f, .85f, 0x6b4c34);
    for (int k = -1; k <= 1; k += 2) beam(&b, v3(-32, .17f, k * .55f), v3(.7f, .17f, k * .55f), .05f, 0x7f8588);
    box(&b, -15, .45f, -.75f, -12.8f, 1.35f, .75f, 0x5b6468); blob(&b, v3(-13.9f, 1.35f, 0), v3(.95f, .45f, .65f), .2f, 0, 5, 0xc4512e, -.2f); // ore cart
    for (int k = -1; k <= 1; k += 2) for (int j = 0; j < 2; j++) box(&b, -14.7f + j * 1.2f, .15f, k * .62f - .08f, -14.3f + j * 1.2f, .55f, k * .62f + .08f, 0x33383a);
    for (int i = 0; i < 7; i++) { float x = -18 - 2 * rnd(i, 0, 86) - i * .8f, z = 3.4f + 1.6f * rnd(i, 1, 86); // baskets of ore
        box(&b, x - .35f, 0, z - .35f, x + .35f, .5f, z + .35f, 0xc79a5b); blob(&b, v3(x, .5f, z), v3(.32f, .22f, .32f), .2f, 0, i, 0xb9472a, -.1f); }
}

static void ship(Mesh *m) {
    B b = at(m, -215, 0, -118, .32f, 1); enum { S = 9 }; static const float W[S] = {6.5f, 8.6f, 9, 9, 9, 9, 8.4f, 5.6f, .25f};
    V3 T[2][S], M[2][S], D[2][S];
    for (int i = 0; i < S; i++) for (int k = 0; k < 2; k++) { float x = mix(-56, 56, i / (S - 1.f)), z = (k ? 1 : -1) * W[i], up = i >= 7 ? (i - 6) * 1.6f : 0;
        T[k][i] = v3(x + (i == 8 ? 4 : 0), 8.5f + up, z); M[k][i] = v3(x, 1.4f, z * .97f); D[k][i] = v3(x - (i == 8 ? 3 : 0), -3, z * .85f); }
    Col hull = 0x23395c, red = 0xb03c2c;
    for (int i = 0; i + 1 < S; i++) {
        quad(&b, M[1][i], M[1][i + 1], T[1][i + 1], T[1][i], hull); quad(&b, M[0][i + 1], M[0][i], T[0][i], T[0][i + 1], hull);
        quad(&b, D[1][i], D[1][i + 1], M[1][i + 1], M[1][i], red); quad(&b, D[0][i + 1], D[0][i], M[0][i], M[0][i + 1], red);
        V3 u = v3(0, -1, 0); quad(&b, add(T[1][i], u), add(T[1][i + 1], u), add(T[0][i + 1], u), add(T[0][i], u), 0x7d4a3c);
        beam(&b, T[1][i], T[1][i + 1], .18f, 0xf0ede4); beam(&b, T[0][i], T[0][i + 1], .18f, 0xf0ede4);
    }
    quad(&b, M[0][0], M[1][0], T[1][0], T[0][0], hull); quad(&b, D[0][0], D[1][0], M[1][0], M[0][0], red);
    Col wh = 0xf0ede4;
    box(&b, -50, 7.5f, -7, -36, 13, 7, wh); box(&b, -49, 13, -6.2f, -37, 17, 6.2f, wh); box(&b, -48, 17, -5.4f, -38.5f, 20.5f, 5.4f, wh); box(&b, -46, 20.5f, -8.2f, -39.5f, 23.4f, 8.2f, wh);
    box(&b, -39.6f, 21.3f, -7.8f, -39.3f, 22.7f, 7.8f, 0x20303a); box(&b, -45.5f, 21.3f, 8.1f, -40, 22.7f, 8.3f, 0x20303a);
    for (int f = 0; f < 3; f++) for (int i = 0; i < 6; i++) box(&b, -48 + i * 1.8f, 9.5f + f * 4 - (f > 0), (f == 0 ? 7 : f == 1 ? 6.2f : 5.4f), -47.1f + i * 1.8f, 10.6f + f * 4 - (f > 0), (f == 0 ? 7 : f == 1 ? 6.2f : 5.4f) + .1f, 0x20303a);
    box(&b, -48.5f, 23.4f, -2.2f, -44.5f, 29, 2.2f, 0xe0a83a); box(&b, -48.6f, 27.4f, -2.3f, -44.4f, 29.2f, 2.3f, 0x20303a);
    for (int i = 0; i < 4; i++) { float x = -28 + i * 18; box(&b, x - 6, 7.5f, -6, x + 6, 9.4f, 6, 0x5d7a74); }
    for (int i = 0; i < 3; i++) { float x = -19 + i * 18; beam(&b, v3(x, 7.5f, 0), v3(x, 24, 0), .55f, 0xe7d9b0); beam(&b, v3(x, 11, 0), v3(x + 11, 21, 3), .28f, 0xe7d9b0); beam(&b, v3(x, 11, 0), v3(x - 11, 21, -3), .28f, 0xe7d9b0); beam(&b, v3(x - 2, 23, 0), v3(x + 2, 23, 0), .3f, 0xe7d9b0); }
    beam(&b, v3(50, 9, 0), v3(50, 17, 0), .2f, 0xe7d9b0);
}

static void distant(Mesh *m) {
    B b = at(m, -500, 0, -2700, .12f, 1); b.mat = MAT_FAR;
    blob(&b, v3(0, 0, 0), v3(1250, 34, 260), .12f, 1, 900, 0x6f8f62, 0); blob(&b, v3(900, 0, -200), v3(520, 190, 260), .25f, 1, 901, 0x7d8f78, 0);
    for (int i = 0; i < 120; i++) { float u = 2 * rnd(i, 0, 90) - 1, x = u * 820, c = expf(-u * u * 5), h = 22 + 60 * rnd(i, 1, 90) + 330 * c * powf(rnd(i, 2, 90), 1.6f), w = 14 + 16 * rnd(i, 3, 90), z = 160 * (rnd(i, 4, 90) - .3f);
        Col k = blend(0x8fb4c8, 0xe9e4d6, rnd(i, 5, 90)); box(&b, x - w, 20, z - w, x + w, 25 + h, z + w, k); if (h > 190) box(&b, x - w * .5f, 25 + h, z - w * .5f, x + w * .5f, 62 + h, z + w * .5f, k); }
    box(&b, 28, 20, 0, 72, 430, 44, 0xd8e6ea); beam(&b, v3(50, 430, 22), v3(50, 530, 22), 5, 0xe8f0f0);
    B i2 = at(m, 1500, 0, -1500, 0, 1); i2.mat = MAT_FAR; blob(&i2, v3(0, 0, 0), v3(330, 85, 170), .25f, 1, 902, 0x5f9a4c, 0);
    for (int i = 0; i < 26; i++) { // clouds
        float a = i * 2.399f, r = 1300 + 2600 * rnd(i, 0, 95); B c = at(m, cosf(a) * r, 420 + 330 * rnd(i, 1, 95), sinf(a) * r, rnd(i, 2, 95) * 3, 1 + 1.1f * rnd(i, 3, 95)); c.mat = MAT_CLOUD;
        int n = 4 + (int)(4 * rnd(i, 4, 95));
        for (int k = 0; k < n; k++) { float t = (k + .5f) / n * 2 - 1, q = 1 - .55f * t * t; blob(&c, v3(t * 170, 12 * rnd(k, i, 96), 60 * (rnd(k, i, 97) - .5f)), v3(72 * q, 62 * q * (.7f + .6f * rnd(k, i, 98)), 60 * q), .1f, 1, (uint32_t)(i * 16 + k), 0xffffff, -.22f); }
    }
}

// ---- assembling ----
// How much red earth shows through on level ground: over .5 is bare. The shader colours the land from this.
static float red_soil(float x, float z) {
    float wob = fbm(x * .05f, z * .05f, 51);
    return sat(fmaxf(.5f + .9f * (wob + .75f * smooth(52, 26, hill_dist(x, z)) - .375f), smooth(14, 8, mine_dist(x, z))));
}

int world_build(State *s, Mesh *m) {
    enum { MAXT = 1400 }; Thing palms[260], rocks[260], homes[MAX_HOUSES]; int np = 0, nr = 0, nh = 0;
    m->nv = m->nchunk = 0; s->nblocks = s->nprops = 0; uint32_t cap = m->cap; m->cap = dyn_first(0);
    memset(s->cellv, 0, sizeof s->cellv);
    for (int j = 0; j < 9; j++) for (int i = 0; i < 7; i++) {
        float x = 50 + i * 13 + 5 * (rnd(i, j, 100) - .5f), z = -56 + j * 14 + 5 * (rnd(i, j, 101) - .5f), y = ground_at(s, x, z), p = path_dist(x, z);
        if (y < 1.4f || y > 5 || p < 6.2f || mine_dist(x, z) < 16 || hypotf((x - 88) * 1.1f, z - 2) > 62 || rnd(i, j, 102) < .12f) continue;
        homes[nh++] = (Thing){x, z, 1.5708f + .7f * (rnd(i, j, 103) - .5f) + (rnd(i, j, 104) < .3f ? 1.5708f : 0), 1, (uint32_t)(j * 16 + i)};
    }
    palms[np++] = (Thing){7.5f, 119, 3.0f, .95f, 9001}; palms[np++] = (Thing){27, 112, .3f, .9f, 9002};
    for (int i = 0; i < 3000 && np < 230; i++) {
        float x = (rnd(i, 0, 110) - .5f) * 700, z = (rnd(i, 1, 110) - .5f) * 700, y = ground_at(s, x, z); int ok = 1;
        if (y < 1.1f || y > 12 || path_dist(x, z) < 3.2f || mine_dist(x, z) < 14) continue;
        if (rnd(i, 2, 110) > (y < 3.2f ? .75f : .3f) || fabsf(ground_at(s, x + 2, z) - y) > 1.2f) continue;
        for (int k = 0; k < nh && ok; k++) ok = hypotf(homes[k].x - x, homes[k].z - z) > 5.6f;
        for (int k = 0; k < np && ok; k++) ok = hypotf(palms[k].x - x, palms[k].z - z) > 3.4f;
        if (ok) palms[np++] = (Thing){x, z, rnd(i, 3, 110) * 6.28f, .8f + .4f * rnd(i, 4, 110), (uint32_t)i};
    }
    for (int i = 0; i < 4000 && nr < 250; i++) {
        float x = (rnd(i, 0, 120) - .5f) * 640, z = (rnd(i, 1, 120) - .5f) * 640, y = ground_at(s, x, z), near = fminf(hill_dist(x, z) - 45, mesa_dist(x, z) - 112);
        if (y < 2.4f || path_dist(x, z) < 3.5f || mine_dist(x, z) < 11 || rnd(i, 2, 120) > (near < 0 ? .5f : .05f) || hypotf(x - 14, z - 124) < 6 || fabsf(ground_at(s, x + 2, z) - y) + fabsf(ground_at(s, x, z + 2) - y) > 2.2f) continue;
        rocks[nr++] = (Thing){x, z, rnd(i, 3, 120) * 6.28f, .5f + 2 * rnd(i, 4, 120) * rnd(i, 5, 120), (uint32_t)i};
    }
    int full = 0; const float CS = WORLD / NCHUNK; const int CN = (GRID - 1) / NCHUNK;
    for (int i = 0; i < np; i++) s->props[s->nprops++] = (Prop){palms[i].x, palms[i].z, .5f};
    for (int i = 0; i < nr; i++) s->props[s->nprops++] = (Prop){rocks[i].x, rocks[i].z, rocks[i].k * .9f};
    for (int i = 0; i < 6; i++) s->props[s->nprops++] = (Prop){147 - i * 2.4f, -95.3f + i * 2.4f, 2.6f}; // the mine's frame and rails
    static V3 LN[GRID][GRID]; static Col LC[GRID][GRID]; // scratch, refilled every build
    for (int j = 0; j < GRID; j++) for (int i = 0; i < GRID; i++) {
        int l = i ? i - 1 : 0, r = i < GRID - 1 ? i + 1 : i, u = j ? j - 1 : 0, d = j < GRID - 1 ? j + 1 : j; float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2;
        LN[j][i] = norm(v3((s->h[j][l] - s->h[j][r]) / ((r - l) * CELL), 1, (s->h[u][i] - s->h[d][i]) / ((d - u) * CELL)));
        s->soil[j][i][0] = (uint8_t)(sat(path_dist(x, z) / 8) * 255); s->soil[j][i][1] = (uint8_t)(red_soil(x, z) * 255);
        LC[j][i] = s->h[j][i] < -5 ? 0 : (Col)s->soil[j][i][0] << 16 | (Col)s->soil[j][i][1] << 8;
    }
    for (int cj = 0; cj < NCHUNK; cj++) for (int ci = 0; ci < NCHUNK; ci++) {
        Chunk *c = &m->chunk[m->nchunk]; B b = at(m, 0, 0, 0, 0, 1); c->first = m->nv;
        for (int j = cj * CN; j < (cj + 1) * CN; j++) for (int i = ci * CN; i < (ci + 1) * CN; i++) {
            b.mat = MAT_LAND; V3 p[4], nrm[4]; Col soil[4]; float top = -99;
            for (int k = 0; k < 4; k++) { int u = i + (k & 1), w = j + (k >> 1); nrm[k] = LN[w][u]; soil[k] = LC[w][u]; p[k] = v3(u * CELL - WORLD / 2, s->h[w][u], w * CELL - WORLD / 2); top = fmaxf(top, p[k].y); }
            if (top < -5) continue; // the water hides it
            s->cellv[j][i] = m->nv + 1;
            static const uint8_t D[2][2][3] = {{{0, 2, 1}, {1, 2, 3}}, {{0, 3, 1}, {0, 2, 3}}};
            for (int h = 0; h < 2; h++) {
                const uint8_t *t = D[(i + j) & 1][h]; for (int a = 0; a < 3; a++) put(&b, p[t[a]], nrm[t[a]], soil[t[a]], 0);
            }
        }
        float x0 = ci * CS - WORLD / 2, z0 = cj * CS - WORLD / 2;
        #define HERE(X, Z) ((X) >= x0 && (X) < x0 + CS && (Z) >= z0 && (Z) < z0 + CS)
        for (int i = 0; i < nh; i++) if (HERE(homes[i].x, homes[i].z)) house(s, m, homes[i], ground_at(s, homes[i].x, homes[i].z));
        for (int i = 0; i < np; i++) if (HERE(palms[i].x, palms[i].z)) palm(m, palms[i], ground_at(s, palms[i].x, palms[i].z));
        for (int i = 0; i < nr; i++) if (HERE(rocks[i].x, rocks[i].z)) { Thing t = rocks[i]; B k = at(m, t.x, ground_at(s, t.x, t.z), t.z, t.yaw, t.k); blob(&k, v3(0, .1f, 0), v3(1.25f, .85f + .4f * rnd(t.id, 6, 120), 1), .22f, 0, t.id, 0xcf5a33, -.6f); }
        if (HERE(20, -5)) pier(m);
        if (HERE(146, -94.3f)) mine(s, m);
        if (HERE(-215, -118)) ship(m);
        if (HERE(10, -5)) { static const float BT[][3] = {{-3, -9.5f, .2f}, {8, -.5f, 3.3f}, {14, -9.2f, .1f}, {-20, 14, 1.1f}, {4, 27, 2.4f}}; for (int i = 0; i < 5; i++) boat(m, BT[i][0], .05f, BT[i][1], BT[i][2], PAINT[i], 1); }
        if (HERE(41, 14)) { boat(m, 41, ground_at(s, 41, 14) + .2f, 14, 1.3f, PAINT[2], 1); boat(m, 43, ground_at(s, 43, 20) + .2f, 20, 1.5f, PAINT[4], .9f); boat(m, 42.5f, ground_at(s, 42.5f, -17) + .2f, -17, 1.2f, PAINT[1], 1); }
        c->count = m->nv - c->first; c->dfirst = m->nv; b.mat = MAT_GRASS;
        for (int j = 0; j < 62; j++) for (int i = 0; i < 62; i++) { // tufts
            int gi = ci * 62 + i, gj = cj * 62 + j; float x = x0 + (i + rnd(gi, gj, 130)) * CS / 62, z = z0 + (j + rnd(gi, gj, 131)) * CS / 62, y = ground_at(s, x, z);
            if (y < 2.1f || fbm(x * .07f, z * .07f, 132) < -.12f || path_dist(x, z) < 2.6f) continue;
            float e = .5f; V3 n = norm(v3(ground_at(s, x - e, z) - ground_at(s, x + e, z), 2 * e, ground_at(s, x, z - e) - ground_at(s, x, z + e)));
            if (n.y < .86f || red_soil(x, z) > .47f) continue;
            Col k = blend(0x669f38, 0xa3c04c, rnd(gi, gj, 133));
            for (int q = 0; q < 4; q++) { float a = 6.28f * (q / 4.f + rnd(gi, gj, 134 + q)), hh = .28f + .34f * rnd(gi, gj, 140 + q), w = .06f, lx = cosf(a) * .2f, lz = sinf(a) * .2f; V3 o = v3(x + lx * .5f, y - .05f, z + lz * .5f);
                tri_n(&b, add(o, v3(-lz * w * 5, 0, lx * w * 5)), add(o, v3(lz * w * 5, 0, -lx * w * 5)), add(o, v3(lx, hh, lz)), v3(0, 1, 0), shade(k, .72f), shade(k, .72f), shade(k, 1.1f), 0, 0, .35f); }
        }
        c->dcount = m->nv - c->dfirst; full |= b.full;
        for (int a = 0; a < 3; a++) { c->lo[a] = 1e9f; c->hi[a] = -1e9f; }
        for (uint32_t i = c->first; i < m->nv; i++) for (int a = 0; a < 3; a++) { c->lo[a] = fminf(c->lo[a], m->v[i].p[a] - .6f); c->hi[a] = fmaxf(c->hi[a], m->v[i].p[a] + .6f); }
        if (m->nv > c->first) m->nchunk++;
    }
    Chunk *f = &m->chunk[m->nchunk++]; memset(f, 0, sizeof *f); f->first = m->nv; distant(m); f->count = m->nv - f->first;
    // Water: colour comes from depth stored per corner, so it never needs blending.
    m->water_first = m->nv; B w = at(m, 0, 0, 0, 0, 1);
    for (int j = 0; j < 200; j++) for (int i = 0; i < 200; i++) {
        V3 p[4]; Col c[4]; float low = 99;
        for (int k = 0; k < 4; k++) { int u = (i + (k & 1)) * 2, q = (j + (k >> 1)) * 2; p[k] = v3(u * CELL - WORLD / 2, 0, q * CELL - WORLD / 2); float d = -s->h[q][u]; low = fminf(low, -d);
            int rim = u < q ? u : q; rim = GRID - 1 - u < rim ? GRID - 1 - u : rim; rim = GRID - 1 - q < rim ? GRID - 1 - q : rim;
            if (d > 0) d += (14 - d) * powf(1 - sat(rim * CELL / 70), 1.5f); /* shallows melt into the deep sea before the map ends */ c[k] = (Col)(sqrtf(sat((d + 1) / 15)) * 255) << 16; }
        if (low > .6f) continue;
        V3 n = v3(0, 1, 0); tri_n(&w, p[0], p[2], p[1], n, c[0], c[2], c[1], 0, 0, 0); tri_n(&w, p[1], p[2], p[3], n, c[1], c[2], c[3], 0, 0, 0);
    }
    float a = WORLD / 2, z = 9000; Col deep = (Col)(sqrtf(1.f) * 255) << 16; const float Q[4][4] = {{-z, -z, z, -a}, {-z, a, z, z}, {-z, -a, -a, a}, {a, -a, z, a}};
    for (int i = 0; i < 4; i++) { V3 p = v3(Q[i][0], 0, Q[i][1]), r = v3(Q[i][2], 0, Q[i][3]), q = v3(p.x, 0, r.z), t = v3(r.x, 0, p.z), n = v3(0, 1, 0); tri_n(&w, p, q, t, n, deep, deep, deep, 0, 0, 0); tri_n(&w, t, q, r, n, deep, deep, deep, 0, 0, 0); }
    m->water_count = m->nv - m->water_first;
    // The pickaxe, modelled around where you hold it: y up the handle, -z away from you.
    m->hand_first = m->nv; B p = at(m, 0, 0, 0, 0, 1); p.mat = MAT_HAND;
    beam(&p, v3(0, -.30f, 0), v3(0, .46f, 0), .019f, 0x9a6a3e); box(&p, -.034f, .40f, -.05f, .034f, .49f, .05f, 0x4c535c);
    beam(&p, v3(0, .445f, -.04f), v3(0, .43f, -.20f), .026f, 0x6d7782); beam(&p, v3(0, .43f, -.19f), v3(0, .385f, -.31f), .016f, 0xa9b4be);
    beam(&p, v3(0, .445f, .04f), v3(0, .43f, .18f), .024f, 0x6d7782); m->hand_count = m->nv - m->hand_first;
    int bad = full || w.full || p.full || m->nv >= m->cap; m->cap = cap;
    m->half = m->used = m->ndug = m->fx_count = 0; memset(m->col, 0, sizeof m->col);
    for (int y = 0; y < BY; y++) for (int z = 0; z < BX; z++) for (int x = 0; x < BX; x++) if (s->world.brick[y][z][x]) for (int e = 0; e < 4; e++) if (x >= (e & 1) && z >= (e >> 1)) s->dirty[z - (e >> 1)][x - (e & 1)] = 1;
    dig_update(s, m);
    return bad;
}

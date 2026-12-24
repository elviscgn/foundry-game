// The shape of the land: a seed and a kind of world become heights. Everything else is placed on top of this.
#include "game.h"
#include "home.h"
#include "noise.h"
#include <dispatch/dispatch.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x, z, r, h, k, c, s; } Hill; // k: how much longer than wide; c, s: turned
typedef struct { Pt p[7]; float w0, w1; } Inlet;     // sea winding inland, w0 wide at the mouth, w1 at its end
typedef struct {
    uint32_t seed, kind; float R, cx, cz;
    float hx, hz, nx, nz, port;                     // harbour beach, the way inland from it, and the side of the port
    float px, pz;                                   // middle of the flat land behind the beach
    Hill lobe[40], hill[96]; int nlobe, nhill, ninlet, nriver; Inlet inlet[14]; Pt river[64]; float rw, bx, bz, br, bk; // b: the harbour's round water
} Plan;

static float seg(float x, float z, float ax, float az, float bx, float bz, float *at) {
    float dx = bx - ax, dz = bz - az, t = clampf(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz + 1e-6f), 0, 1);
    if (at) *at = t;
    return hyp(x - ax - dx * t, z - az - dz * t);
}
static float river_dist(const Plan *p, float x, float z, float *along) {
    float best = 1e9f, t; for (int i = 0; i + 1 < p->nriver; i++) { float d = seg(x, z, p->river[i].x, p->river[i].z, p->river[i + 1].x, p->river[i + 1].z, &t); if (d < best) { best = d; if (along) *along = (i + t) / (p->nriver - 1); } }
    return best;
}

static void add_lobe(Plan *p, float x, float z, float r) { if (p->nlobe < 40) p->lobe[p->nlobe++] = (Hill){.x = x, .z = z, .r = r}; }
static int add_hill(Plan *p, float x, float z, float r, float h, float k, float turn) {
    if (p->nhill >= 96) return 0;
    p->hill[p->nhill++] = (Hill){x, z, r, h, k, cosf(turn), sinf(turn)}; return 1;
}
static Pt wander(const Plan *p, Pt a, Pt b, float t, float sway, uint32_t salt) { // a point on a winding line from a to b
    float dx = b.x - a.x, dz = b.z - a.z, e = sinf(t * 3.1416f), off = sway * (1.5f * noise(t * 2.6f, 7.7f, p->seed + salt) + .5f * noise(t * 7.1f, 3.3f, p->seed + salt + 1)) * e;
    return (Pt){a.x + dx * t - dz * off, a.z + dz * t + dx * off};
}
static void add_inlet(Plan *p, Pt mouth, Pt end, float w0, float w1) { if (p->ninlet >= 14) return; Inlet *c = &p->inlet[p->ninlet++]; for (int i = 0; i < 7; i++) c->p[i] = wander(p, mouth, end, i / 6.f, .38f, 200 + 7 * (uint32_t)p->ninlet); c->w0 = w0; c->w1 = w1; }
static void river(Plan *p, float x, float z, float tx, float tz, float w) { // wanders from the hills to the sea
    p->nriver = 64; p->rw = w; for (int i = 0; i < 64; i++) p->river[i] = wander(p, (Pt){x, z}, (Pt){tx, tz}, i / 63.f, .30f, 90);
}

static float coast(const Plan *, float, float);
static void make_plan(Plan *p, uint32_t kind, uint32_t seed) {
    memset(p, 0, sizeof *p); p->seed = seed * 131 + kind * 7919; p->kind = kind; const uint32_t s = p->seed;
    if (kind == LAND_ZANZIBAR) { p->hx = HOME_X - HOME_HX; p->hz = HOME_Z; p->nx = 1; p->px = HOME_X; p->pz = HOME_Z; p->bx = p->hx; p->bz = p->hz; p->port = -1; return; } // Stone Town looks west, and its port lies to the north
    #define R01(i) rnd(i, 0, s + 500)
    #define SPAN(i, a, b) mixf(a, b, R01(i))
    // The harbour faces roughly towards the sun, so the town is lit from the front when you look at it from the sea.
    float ha = .59f + (R01(4) < .5f ? -1 : 1) * SPAN(5, .45f, 1.15f), dx = cosf(ha), dz = sinf(ha), side = R01(9) < .5f ? -1 : 1, size = kind == LAND_CHAIN ? .62f : 1; p->nx = -dx; p->nz = -dz; p->port = -side;
    float lx = -dz * side, lz = dx * side; // along the beach
    #define AT(out, along) dx * (out) + lx * (along), dz * (out) + lz * (along)
    // Land gathers around the harbour like two arms, with more of it behind.
    float fwd = SPAN(6, 40, 150) * size; p->hx = dx * fwd; p->hz = dz * fwd; p->px = p->hx - dx * 130; p->pz = p->hz - dz * 130;
    p->br = SPAN(7, 105, 165) * mixf(size, 1, .5f); p->bk = SPAN(8, 1.1f, 1.7f); p->bx = p->hx + dx * p->br; p->bz = p->hz + dz * p->br;
    add_lobe(p, AT(fwd - SPAN(10, 300, 360) * size, SPAN(11, -90, 90) * size), SPAN(12, 300, 360) * size);
    add_lobe(p, AT(fwd + SPAN(13, -90, 50) * size, SPAN(14, 270, 340) * size), SPAN(15, 190, 260) * size);
    add_lobe(p, AT(fwd + SPAN(16, -110, 40) * size, -SPAN(17, 270, 340) * size), SPAN(18, 180, 250) * size);
    add_lobe(p, AT(fwd + SPAN(19, 190, 330) * size, SPAN(20, 330, 430) * size), SPAN(21, 105, 180) * size);
    if (R01(22) < .6f) add_lobe(p, AT(fwd + SPAN(23, 120, 260) * size, -SPAN(24, 350, 450) * size), SPAN(25, 80, 160) * size);
    for (int i = 0; i < 4; i++) { float a = ha + 3.1416f + SPAN(26 + i, -1.45f, 1.45f), q = SPAN(30 + i, 330, 590) * size; add_lobe(p, dx * fwd * .4f + cosf(a) * q, dz * fwd * .4f + sinf(a) * q, SPAN(34 + i, 110, 235) * size); }
    p->R = 760;
    // More water reaching in from outside: bays, or long fjords.
    if (kind == LAND_VOLCANO) { p->hill[0] = (Hill){p->hx - dx * SPAN(80, 470, 520) + lx * SPAN(81, -110, 110), p->hz - dz * SPAN(80, 470, 520) + lz * SPAN(81, -110, 110), SPAN(82, 560, 640), SPAN(83, 144, 158), 1, 1, 0}; p->nhill = 1; add_lobe(p, p->hill[0].x, p->hill[0].z, SPAN(84, 370, 430)); }
    int more = kind == LAND_CHAIN ? 1 : kind == LAND_PINES ? 6 : kind == LAND_CANYON ? 2 : 3;
    for (int i = 0; i < more; i++) {
        float a = ha + 6.2832f * (i + 1 + .5f * (R01(40 + i) - .5f)) / (more + 1), q = 880, b = a + SPAN(47 + i, -.45f, .45f), deep = (kind == LAND_PINES ? SPAN(54 + i, 130, 330) : SPAN(54 + i, 330, 520)) * mixf(size, 1, .3f);
        float x1 = cosf(b) * deep, z1 = sinf(b) * deep, gap = hyp(x1 - p->px, z1 - p->pz); if (gap < 300) { x1 += (x1 - p->px) / gap * (300 - gap); z1 += (z1 - p->pz) / gap * (300 - gap); }
        if (kind == LAND_VOLCANO) { float ox = x1 - p->hill[0].x, oz = z1 - p->hill[0].z, l = hyp(ox, oz); if (l < 390) { x1 += ox / l * (390 - l); z1 += oz / l * (390 - l); } }
        add_inlet(p, (Pt){cosf(a) * q, sinf(a) * q}, (Pt){x1, z1}, kind == LAND_PINES ? SPAN(61 + i, 45, 80) : SPAN(61 + i, 80, 170), kind == LAND_PINES ? SPAN(68 + i, 12, 24) : SPAN(68 + i, 28, 70));
    }
    if (kind == LAND_RED) {
        // The home mesa stands behind the town, a little to one side. The rest go wherever there is room.
        float o = SPAN(81, 40, 170), back = SPAN(80, 400, 450); add_hill(p, p->hx - dx * back + lx * o, p->hz - dz * back + lz * o, SPAN(82, 125, 165), SPAN(83, 66, 84), SPAN(84, 1.1f, 1.5f), SPAN(85, 0, 3));
        for (int i = 0; i < 80 && p->nhill < 9; i++) {
            float a = 6.2832f * R01(100 + i * 5), q = SPAN(101 + i * 5, 130, 760), r = SPAN(102 + i * 5, 42, 140), x = cosf(a) * q, z = sinf(a) * q; int ok = hyp(x - p->px, z - p->pz) > r * 1.3f + 215 && hyp(x - p->bx, z - p->bz) > r + p->br * p->bk + 40;
            for (int k = 0; k < p->nhill; k++) ok &= hyp(x - p->hill[k].x, z - p->hill[k].z) > (r + p->hill[k].r) * 1.05f;
            if (ok && coast(p, x, z) < (r < 60 ? -60 : 10)) ok = 0; // only small stacks stand in the sea
            if (ok) add_hill(p, x, z, r, 22 + r * SPAN(103 + i * 5, .22f, .38f), SPAN(104 + i * 5, 1, 1.7f), a);
        }
        river(p, p->hill[0].x - lx * (p->hill[0].r + 60), p->hill[0].z - lz * (p->hill[0].r + 60), p->bx - lx * p->bk * p->br * .72f, p->bz - lz * p->bk * p->br * .72f, SPAN(86, 6, 8));
    } else if (kind == LAND_CHAIN) {
        // One big island, and curved strings of small ones on the same shallow bank.
        for (int i = 0; i < 3; i++) add_hill(p, p->lobe[i ? 4 + i : 0].x, p->lobe[i ? 4 + i : 0].z, p->lobe[i ? 4 + i : 0].r * 1.15f, SPAN(80 + i, 26, 46), 1, 0);
        for (int arm = 0; arm < 4; arm++) {
            float t = ha + (arm == 0 ? 1.25f : arm == 1 ? -1.35f : arm == 2 ? 2.6f : -2.5f) + SPAN(90 + arm, -.3f, .3f), x = p->lobe[0].x * .5f + cosf(t) * 330, z = p->lobe[0].z * .5f + sinf(t) * 330, bend = SPAN(97 + arm, .18f, .5f) * (R01(94 + arm) < .5f ? -1 : 1), step = 0;
            for (int i = 0; i < 7; i++) { int n = 120 + arm * 40 + i * 5; float r = SPAN(n, 24, 118) * (i % 3 == 1 ? .6f : 1); x += cosf(t) * (step + r); z += sinf(t) * (step + r); step = r + SPAN(n + 1, 10, 62); t += bend * SPAN(n + 2, .5f, 1.4f);
                if (hyp(x, z) > 880) break; if (hyp(x - p->bx, z - p->bz) < r + p->br * p->bk + 60) continue; add_lobe(p, x, z, r); add_hill(p, x, z, r, r * SPAN(n + 3, .10f, .42f), SPAN(n + 4, 1, 1.9f), t); }
        }
    } else if (kind == LAND_VOLCANO) {
        for (int i = 0; i < 60 && p->nhill < 6; i++) { // smaller cones on its flanks
            float t = 6.2832f * R01(100 + i * 4), q = SPAN(101 + i * 4, 300, 640), x = p->hill[0].x + cosf(t) * q, z = p->hill[0].z + sinf(t) * q, r = SPAN(102 + i * 4, 60, 120); if (hyp(x - p->px, z - p->pz) > 320 && hyp(x, z) < 720) add_hill(p, x, z, r, r * SPAN(103 + i * 4, .30f, .46f), 1, 0); }
    } else if (kind == LAND_CANYON) {
        // The river cuts from the far side of the plateau to the harbour; side canyons join it.
        for (int i = 0; i < 4; i++) p->lobe[i].r *= 1.2f;
        river(p, p->hx - dx * 640 + lx * SPAN(80, -260, 260), p->hz - dz * 640 + lz * SPAN(80, -260, 260), p->bx - lx * p->bk * p->br * .66f, p->bz - lz * p->bk * p->br * .66f, SPAN(86, 7, 10));
        for (int i = 0; i < 7; i++) { Pt o = p->river[5 + i * 6]; float t = atan2f(-dz, -dx) + (i & 1 ? 1 : -1) * SPAN(100 + i, .55f, 1.25f), l = SPAN(110 + i, 130, 360); add_hill(p, o.x, o.z, SPAN(120 + i, 8, 20), l, 1, t); }
    } else if (kind == LAND_TOWERS) {
        for (int i = 0; i < 2600 && p->nhill < 88; i++) {
            float a = 6.2832f * R01(1000 + i * 5), q = sqrtf(R01(1001 + i * 5)) * 940, x = cosf(a) * q, z = sinf(a) * q, r = SPAN(1002 + i * 5, 15, 40), room = hyp(x - p->px, z - p->pz); if (R01(1002 + i * 5) > .85f) r *= 1.5f;
            float shore = coast(p, x, z); if (shore < -190 || fbm(x / 210, z / 210, s + 70, 2) < (shore > 10 ? -.12f : .10f) || room < 200 + r || fabsf(x) > 930 || fabsf(z) > 930) continue; // they stand in groups
            float ux = x - p->hx, uz = z - p->hz, out = ux * dx + uz * dz, off = fabsf(ux * lx + uz * lz); if (out > -20 && off < 55 + r) continue; // leave ships a way in
            int ok = 1; for (int k = 0; k < p->nhill; k++) ok &= hyp(x - p->hill[k].x, z - p->hill[k].z) > (r + p->hill[k].r) * .86f;
            if (ok) add_hill(p, x, z, r, fminf(r * SPAN(1003 + i * 5, 1.5f, 2.6f) + 14, 118), SPAN(1004 + i * 5, 1, 1.6f), a * 3);
        }
        river(p, p->px - dx * 420 - lx * 200, p->pz - dz * 420 - lz * 200, p->bx - lx * p->bk * p->br * .72f, p->bz - lz * p->bk * p->br * .72f, SPAN(86, 6, 9));
    }
    if (kind == LAND_PINES) for (int i = 0; i < 260 && p->nhill < 13; i++) { // peaks, away from the town
        float a = 6.2832f * R01(100 + i * 4), q = SPAN(101 + i * 4, 120, 700), x = cosf(a) * q, z = sinf(a) * q, r = SPAN(102 + i * 4, 150, 270); if (hyp(x - p->px, z - p->pz) < r + 90 || coast(p, x, z) < 34) continue;
        int ok = 1; for (int k = 0; k < p->nhill; k++) ok &= hyp(x - p->hill[k].x, z - p->hill[k].z) > 165; if (ok) add_hill(p, x, z, r, SPAN(103 + i * 4, 96, 172), 1, 0); }
    #undef AT
    #undef R01
    #undef SPAN
}

// Metres to the coast, roughly: above 0 on land.
static float coast(const Plan *p, float x, float z) {
    const uint32_t s = p->seed; const float k = p->kind == LAND_CHAIN ? .6f : 1;
    float ax = 330 * fbm(x / 520, z / 520, s + 1, 3), az = 330 * fbm(x / 520, z / 520, s + 5, 3), near = ramp(420, 170, hyp(x - p->hx, z - p->hz)); // calmer near the harbour, so the town always has its bay
    float bend = k * (1 - .75f * near), wx = x + ax * bend, wz = z + az * bend, rough = 30 * fbm(x / 95, z / 95, s + 9, 4) * (1 - .5f * near), d = -1e9f;
    for (int i = 0; i < p->nlobe; i++) { const Hill *h = &p->lobe[i]; int far = p->kind == LAND_CHAIN && i >= 9; d = smax(d, h->r - (far ? hyp(x + ax * .25f - h->x, z + az * .25f - h->z) : hyp(wx - h->x, wz - h->z)), far ? 22 : 85); }
    float u = wx - p->bx, v = wz - p->bz, out = -(u * p->nx + v * p->nz), off = u * p->nz - v * p->nx; // the harbour: round at the back, opening to the sea
    d = smin(d, hyp(out > 0 ? out * .22f : out, off / p->bk) - p->br, 40);
    for (int i = 0; i < p->ninlet; i++) { const Inlet *c = &p->inlet[i]; for (int j = 0; j < 6; j++) { float t, q = seg(x + ax * .3f, z + az * .3f, c->p[j].x, c->p[j].z, c->p[j + 1].x, c->p[j + 1].z, &t); d = smin(d, q - mixf(c->w0, c->w1, (j + t) / 6), 34); } }
    d += rough * mixf(.35f, 1, ramp(-90, -8, d));
    d = smin(d, 965 - fmaxf(fabsf(x), fabsf(z)), 40); // no land at the edge of the map
    if (d < -45 && d > -230 && p->kind != LAND_CANYON) { float isle = 105 * (noise(x / 74, z / 74, s + 15) - .58f); isle = (isle > 0 ? isle : isle * 4) - 300 * (1 - ramp(-230, -160, d) * ramp(-45, -75, d)) - 200 * ramp(200, 90, hyp(x - p->bx, z - p->bz)); d = smax(d, isle, 10); } // islets just offshore
    return d;
}

// Broken rock: every block about `size` metres wide gets one number, -1..1, with a tight seam between blocks.
static float blocks(float x, float z, float size, uint32_t s) {
    x /= size; z /= size; int i = (int)floorf(x), j = (int)floorf(z); float d1 = 9, d2 = 9, v1 = 0, v2 = 0;
    for (int q = 0; q < 9; q++) { int a = i + q % 3 - 1, b = j + q / 3 - 1; float dx = a + .1f + .8f * rnd(a, b, s) - x, dz = b + .1f + .8f * rnd(a, b, s + 1) - z, d = sqrtf(dx * dx + dz * dz), v = rnd(a, b, s + 2) * 2 - 1; if (d < d1) { d2 = d1; v2 = v1; d1 = d; v1 = v; } else if (d < d2) { d2 = d; v2 = v; } }
    return mixf((v1 + v2) / 2, v1, ramp(0, 3.2f / size, d2 - d1));
}
// A flat-topped hill, from how far inside its edge you are: rubble, a cliff, a ledge, a second cliff.
static float cliffs(float e, float h, float ledge) { return h * (.22f * ramp(-52, 3, e) + .40f * ramp(0, 9, e) + .38f * ramp(12 + ledge, 20 + ledge, e)); }

static float shape(const Plan *p, float x, float z) {
    const uint32_t s = p->seed; float d = coast(p, x, z), q = -d;
    if (d < 0) { // the sea floor: as steep as the beach at first, then a shallow shelf, then deep
        float shelf = p->kind == LAND_CHAIN ? .45f : p->kind == LAND_PINES ? 1.9f : p->kind == LAND_VOLCANO ? 1.5f : 1, y = -(.052f * q + .00032f * q * q + .64f * (1 - expf(-q / 8))) * shelf; y = fmaxf(y, -24);
        if (p->kind == LAND_CHAIN) y = fmaxf(y, -2.6f - 21 * ramp(120, 300, q) - 1.2f * fbm(x / 90, z / 90, s + 21, 3));
        y = mixf(y, -24, ramp(880, 1005, fmaxf(fabsf(x), fabsf(z)))); // deep water all round, so nothing shows where the map ends
        if (p->kind != LAND_TOWERS && p->kind != LAND_RED) return y;
        float up = y; for (int i = 0; i < p->nhill; i++) { const Hill *h = &p->hill[i]; float u = x - h->x, v = z - h->z; if (u * u + v * v > 4 * h->r * h->r * h->k * h->k) continue;
            float a = u * h->c + v * h->s, b = -u * h->s + v * h->c, e = h->r - hyp(a / h->k, b) + (p->kind == LAND_RED ? 34 * fbm(x / 95, z / 95, s + 31, 2) + 9 * blocks(x, z, 34, s + 33) + 4.5f * blocks(x, z, 13, s + 36) : 8 * fbm(x / 26, z / 26, s + 31, 3) + 2.5f * blocks(x, z, 9, s + 36));
            if (p->kind == LAND_TOWERS) up = fmaxf(up, y + (h->h - y) * ramp(-2, 11, e) * (.86f + .14f * ramp(0, 30, e))); else if (e > -20) up = fmaxf(up, y + (h->h - y) * (.62f * ramp(-3, 8, e) + .38f * ramp(18, 27, e))); }
        return up;
    }
    float bluff = ramp(.02f, .22f, fbm(x / 210, z / 210, s + 17, 2) + (p->kind == LAND_PINES || p->kind == LAND_VOLCANO ? .10f : p->kind == LAND_CHAIN ? -.16f : 0)) * ramp(150, 260, hyp(x - p->hx, z - p->hz)); // rocky headlands instead of beach
    float inland = ramp(14, 170, d), y = 2.0f * (1 - expf(-d / 15)) + .010f * d + bluff * (6.5f + 4 * noise(x / 60, z / 60, s + 18)) * ramp(-2, 7, d + 4 * noise(x / 14, z / 14, s + 19)), n1 = fbm(x / 250, z / 250, s + 21, 4), n2 = fbm(x / 58, z / 58, s + 26, 3);
    float plain = ramp(330, 170, hyp(x - p->px, z - p->pz)); // the town needs gentle ground
    float rough = 1 - .92f * plain, up = 0;
    switch (p->kind) {
    case LAND_RED:
        y += inland * rough * (15 * fmaxf(n1 + .32f, 0) + 3.2f * n2);
        for (int i = 0; i < p->nhill; i++) { const Hill *h = &p->hill[i]; float u = x - h->x, v = z - h->z, a = u * h->c + v * h->s, b = -u * h->s + v * h->c, r = hyp(a / h->k, b); if (r > h->r + 110) continue;
            float e = h->r - r + 34 * fbm(x / 95, z / 95, s + 31, 2) + 9 * blocks(x, z, 34, s + 33) + 4.5f * blocks(x, z, 13, s + 36); up = fmaxf(up, cliffs(e, h->h, 16 + 26 * noise(x / 70, z / 70, s + 38)) + (e > 30 ? 3.5f * n2 + .035f * (e - 30) : 0) + 1.6f * blocks(x, z, 13, s + 39) * ramp(2, 8, e) * ramp(40, 20, e)); }
        y = smax(y, y * .5f + up, 4); break;
    case LAND_CHAIN:
        for (int i = 0; i < p->nhill; i++) { const Hill *h = &p->hill[i]; float r = hyp(x - h->x, z - h->z) / (h->r * h->k); up += h->h * (1 - ramp(0, .82f, r)); }
        y += rough * (up * ramp(16, 110, d) * (.75f + .9f * n1 + .25f * n2) + inland * (6 * fmaxf(n1 + .2f, 0) + 2 * n2)); break;
    case LAND_VOLCANO: {
        y += inland * rough * (9 * fmaxf(n1 + .3f, 0) + 2.6f * n2);
        for (int i = 0; i < p->nhill; i++) { const Hill *h = &p->hill[i]; float u = x - h->x + 26 * n1, v = z - h->z + 26 * n2 * .5f, r = hyp(u, v) / h->r; if (r >= 1) continue; float a = atan2f(v, u), cone = powf(1 - r, i ? 1.35f : 1.75f), rib = ridges(cosf(a) * 3.1f + r * .8f, sinf(a) * 3.1f - r * .8f, s + 41 + (uint32_t)i, 3), lip = i ? .16f : .105f;
            float c = h->h * cone * (1 - (i ? .1f : .34f) * (1 - rib) * ramp(.10f, .32f, r) * ramp(.96f, .45f, r)); if (r < lip * 1.5f) { float rim = h->h * powf(1 - lip * 1.18f, i ? 1.35f : 1.75f), bowl = rim - (i ? 9 : 31) * (1 - ramp(.30f, 1, r / lip)); c = fminf(c, mixf(bowl, c, ramp(1, 1.35f, r / lip))); } up = fmaxf(up, c); }
        y += up * ramp(8, 90, d) * (1 - .9f * plain); break; }
    case LAND_CANYON: {
        float along = 0, w = river_dist(p, x + 16 * fbm(x / 60, z / 60, s + 43, 3), z + 16 * fbm(x / 60, z / 60, s + 47, 3), &along), e = w - mixf(26, 74, along * along) ; for (int i = 0; i < p->nhill; i++) { const Hill *c = &p->hill[i]; float t, k = seg(x + 22 * n1, z + 22 * n2, c->x, c->z, c->x + c->c * c->h, c->z + c->s * c->h, &t); e = fminf(e, k - c->r * (1.15f - t * .75f)); }
        float back = d - 52 - 60 * fmaxf(noise(x / 210, z / 210, s + 51) + .25f, 0), town = hyp(x - p->px, z - p->pz) - 205; e = fminf(fminf(e, back), town) + 10 * fbm(x / 44, z / 44, s + 53, 2) + 6 * blocks(x, z, 27, s + 56) + 3.5f * blocks(x, z, 11, s + 59);
        up = cliffs(e, 46, 14 + 16 * noise(x / 80, z / 80, s + 57)); float e2 = e - 95 - 150 * (noise(x / 260, z / 260, s + 58) + .25f); up += cliffs(e2, 27, 10) * ramp(20, 80, e);
        y += inland * rough * (2.5f * n2 + 3 * fmaxf(n1, 0)) + up + (e > 28 ? 2.5f * n2 + 5 * n1 : 0); break; }
    case LAND_TOWERS:
        y += inland * rough * (20 * fmaxf(n1 + .28f, 0) + 5 * n2);
        for (int i = 0; i < p->nhill; i++) { const Hill *h = &p->hill[i]; float u = x - h->x, v = z - h->z, a = u * h->c + v * h->s, b = -u * h->s + v * h->c, r = hyp(a / h->k, b); if (r > h->r + 40) continue; float e = h->r - r + 8 * fbm(x / 26, z / 26, s + 31, 3) + 2.5f * blocks(x, z, 9, s + 36); up = fmaxf(up, h->h * (.13f * ramp(-24, 0, e) + .75f * ramp(-1, 11, e) + .12f * ramp(8, 34, e))); }
        y = smax(y, y * .3f + up, 5); break;
    default: { // pines: old mountains, drowned valleys
        float m = ramp(-4, 105, d) * (1 - .97f * plain), r = ridges(x / 330, z / 330, s + 61, 5), wx = x + 60 * n1, wz = z + 60 * n2; for (int i = 0; i < p->nhill; i++) { const Hill *h = &p->hill[i]; float q = hyp(wx - h->x, wz - h->z) / h->r; if (q < 1) up = smax(up, h->h * powf(1 - q, 1.15f), 14); }
        y += m * (up * (.46f + 1.05f * r) + 44 * powf(r, 1.3f) + 6 * n2); break; }
    }
    if (p->nriver) { // a river at sea level, so the same water fills it
        float along, w = river_dist(p, x + 7 * n2, z + 7 * n1, &along), half = p->rw * mixf(.22f, 1.7f, powf(along, 1.4f)), bank = fmaxf(w - half, 0), bed = -2.2f * ramp(half + 1, half * .4f, w); float valley = bed + 1.3f * ramp(0, 5, bank) + .0022f * bank * bank + .05f * bank; if (w < 90) y = smin(y, w < half ? bed : valley, 1.5f);
    }
    return y;
}

// Rain: thousands of drops run downhill, carrying soil. This is what makes slopes look like real land.
static void rain(float *h, int n, float cell, int drops, float strength, uint32_t seed) {
    for (int d = 0; d < drops; d++) {
        float x = 2 + rnd(d, 1, seed) * (n - 5), z = 2 + rnd(d, 2, seed) * (n - 5), dx = 0, dz = 0, v = 1, water = 1, load = 0;
        for (int life = 0; life < 56; life++) {
            int i = (int)x, j = (int)z; float u = x - i, w = z - j, *q = &h[j * n + i], a = q[0], b = q[1], c = q[n], e = q[n + 1];
            float gx = (b - a) * (1 - w) + (e - c) * w, gz = (c - a) * (1 - u) + (e - b) * u, old = a * (1 - u) * (1 - w) + b * u * (1 - w) + c * (1 - u) * w + e * u * w; if (old < .4f) break;
            dx = dx * .08f - gx * .92f; dz = dz * .08f - gz * .92f; float l = hyp(dx, dz); if (l < 1e-5f) break; dx /= l; dz /= l;
            x += dx; z += dz; if (x < 2 || z < 2 || x > n - 4 || z > n - 4) break;
            int i2 = (int)x, j2 = (int)z; float u2 = x - i2, w2 = z - j2, *r = &h[j2 * n + i2], now = r[0] * (1 - u2) * (1 - w2) + r[1] * u2 * (1 - w2) + r[n] * (1 - u2) * w2 + r[n + 1] * u2 * w2, dh = now - old;
            float cap = fmaxf(-dh / cell, .012f) * v * water * 3.2f, move;
            if (load > cap || dh > 0) move = dh > 0 ? fminf(dh, load) : (load - cap) * .3f; else move = -fminf((cap - load) * .32f * strength, -dh * .9f);
            load -= move; float *t = move > 0 ? q : q; t[0] += move * (1 - u) * (1 - w); t[1] += move * u * (1 - w); t[n] += move * (1 - u) * w; t[n + 1] += move * u * w;
            v = sqrtf(fmaxf(v * v - dh * 4 / cell, .05f)); water *= .985f;
        }
    }
}

static float shape_at(const Plan *p, float x, float z) { return p->kind == LAND_ZANZIBAR ? home_shape(x, z, p->seed) : shape(p, x, z); }
void shape_sketch(uint32_t kind, uint32_t seed, float out[SKETCH][SKETCH], float town[2]) {
    Plan *p = malloc(sizeof *p); make_plan(p, kind, seed); town[0] = p->hx + p->nx * 60; town[1] = p->hz + p->nz * 60;
    const float L = land_size(kind); dispatch_apply(SKETCH, DISPATCH_APPLY_AUTO, ^(size_t j) { for (int i = 0; i < SKETCH; i++) out[j][i] = shape_at(p, (i + .5f) * L / SKETCH - L / 2, ((int)j + .5f) * L / SKETCH - L / 2); });
    free(p);
}
void shape_land(State *s) {
    Plan *p = malloc(sizeof *p); make_plan(p, s->world.kind, s->world.seed);
    const int O = land_from(p->kind); dispatch_apply(GRID, DISPATCH_APPLY_AUTO, ^(size_t j) { for (int i = 0; i < GRID; i++) s->h[j][i] = i < O || (int)j < O || i >= GRID - O || (int)j >= GRID - O ? -24 : shape_at(p, i * CELL - WORLD / 2, (int)j * CELL - WORLD / 2); });
    static const float wet[LANDS] = {[LAND_RED] = .35f, [LAND_CHAIN] = .5f, [LAND_VOLCANO] = 1, [LAND_CANYON] = .3f, [LAND_TOWERS] = .3f, [LAND_PINES] = 1, [LAND_ZANZIBAR] = .7f};
    const int N = GRID - 2 * O, HALF_N = (N + 1) / 2; float *before = malloc(sizeof(float) * (size_t)(HALF_N * HALF_N)), *after = malloc(sizeof(float) * (size_t)(HALF_N * HALF_N));
    for (int j = 0; j < HALF_N; j++) for (int i = 0; i < HALF_N; i++) before[j * HALF_N + i] = after[j * HALF_N + i] = s->h[O + j * 2][O + i * 2];
    rain(after, HALF_N, CELL * 2, p->kind == LAND_ZANZIBAR ? 130000 : 60000, wet[p->kind], p->seed + 77);
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { // add only what the rain changed, so fine detail stays
        int a = i >> 1, b = j >> 1, a1 = a + (i & 1), b1 = b + (j & 1);
        #define CH(u, v) (after[(v) * HALF_N + (u)] - before[(v) * HALF_N + (u)])
        s->h[O + j][O + i] += (CH(a, b) + CH(a1, b) + CH(a, b1) + CH(a1, b1)) / 4;
    }
    free(before); free(after);
    // Low spots the sea can't reach would show as puddles. Find what is connected to the open sea and fill the rest.
    uint8_t *sea = calloc(GRID, GRID); int *todo = malloc(sizeof(int) * GRID * GRID), n = 0; float *h = s->h[0]; const int E = GRID - 1 - O;
    #define WET(q) do { const int at = (q); if (h[at] < 0 && !sea[at]) { sea[at] = 1; todo[n++] = at; } } while (0)
    for (int i = O; i <= E; i++) { WET(O * GRID + i); WET(E * GRID + i); WET(i * GRID + O); WET(i * GRID + E); }
    while (n) { const int a = todo[--n], x = a % GRID, z = a / GRID; if (x > O) WET(a - 1); if (x < E) WET(a + 1); if (z > O) WET(a - GRID); if (z < E) WET(a + GRID); }
    #undef WET
    for (int z = O; z <= E; z++) for (int x = O; x <= E; x++) { const int i = z * GRID + x; if (h[i] >= .3f || sea[i]) continue; const int wet = (x > O && sea[i - 1]) || (x < E && sea[i + 1]) || (z > O && sea[i - GRID]) || (z < E && sea[i + GRID]); if (h[i] < 0 || !wet) h[i] = fmaxf(h[i], wet ? .12f : .3f); }
    free(sea); free(todo);
    s->site = (Site){.harbour = {p->hx, p->hz}, .inland = {p->nx, p->nz}, .plain = {p->px, p->pz}, .bay = {p->bx, p->bz}, .port = p->port}; if (p->kind == LAND_VOLCANO) { s->site.crater[0] = p->hill[0].x; s->site.crater[1] = p->hill[0].z; s->site.crater[2] = p->hill[0].r * .105f; }
    free(p);
}

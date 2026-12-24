// What stands on the globe: forests, mountains, cities and clouds, all from the same little models as the island.
#include "game.h"
#include "earth.h"
#include "countries.h"
#include "models.h"
#include "noise.h"
#include <string.h>
#define RAD .0174532925f
#define TOYS 60000

enum { ON_EARTH = 1 << VIEW_EARTH, ON_NATIONS = 1 << VIEW_NATIONS, ON_ORE = 1 << VIEW_ORE };
typedef struct { GlobeToy t; uint8_t model, views; float far, lon, lat; } Toy; // far: it folds into the ground when the eye is further away than this
static Toy toy[TOYS]; static int toys, first[MODELS + 1]; // sorted by model
static uint8_t LOD[MODELS];

static int light_lod(const Mesh *m, int model, uint32_t most) { int l = 0; while (l + 1 < MLOD && m->model[model].lod[l].count > most * 3 && m->model[model].lod[l + 1].count) l++; return l; }
static uint8_t views; // in which views the next things stand there
static void put(int model, const float d[3], const Ground *g, float size, float tall, float turn, uint32_t a, uint32_t b, float far) {
    if (toys == TOYS) return; const float r = 1 + RELIEF * g->high; toy[toys++] = (Toy){.t = {.p = {d[0] * r, d[1] * r, d[2] * r}, .size = size, .tall = tall, .turn = turn, .a = a, .b = b, .country = g->country}, .model = (uint8_t)model, .far = far, .views = views, .lon = atan2f(d[0], d[2]), .lat = asinf(clampf(d[1], -1, 1))};
}
static float near_city[COUNTRIES + EARTH_PROVINCES][3]; static int cities;
static int free_of_cities(const float d[3], float r) { for (int i = 0; i < cities; i++) { const float x = d[0] - near_city[i][0], y = d[1] - near_city[i][1], z = d[2] - near_city[i][2]; if (x * x + y * y + z * z < r * r) return 0; } return 1; }
static void step(const float d[3], float east, float north, float o[3]) { const float l = hyp(d[0], d[2]) + 1e-6f, e[3] = {d[2] / l, 0, -d[0] / l}, n[3] = {-d[1] * d[0] / l, l, -d[1] * d[2] / l}; float s = 0; for (int a = 0; a < 3; a++) o[a] = d[a] + e[a] * east + n[a] * north, s += o[a] * o[a]; s = 1 / sqrtf(s); for (int a = 0; a < 3; a++) o[a] *= s; }

static void city(const float mid[3], int rich, int big, uint32_t s, int home) { // a ring of houses around taller ones. rich: 1..5
    static const uint32_t WALL[6] = {0xf4ead8, 0xf2c9a0, 0xe9e4da, 0xd9b38c, 0xbfd8dc, 0xf0b7a0}, ROOF[4] = {0xc9502f, 0xb8653a, 0x8f4a35, 0xd88a4a}; const float M = .00018f * (home ? .62f : 1); const int n = big ? 5 + rich * 3 : 3 + rich;
    memcpy(near_city[cities++], mid, sizeof near_city[0]);
    for (int i = 0; i < n; i++) { const float r = .0030f * (home ? .62f : 1) * sqrtf((float)i) * 1.25f, a = i * 2.39996f + (s % 7); float d[3]; Ground g; step(mid, cosf(a) * r, sinf(a) * r, d); if (!globe_ground(d, &g) || g.shore < 5) continue;
        const uint32_t q = hash2((int)s, i, 77); const int tall = big && i < rich * 2 - 1, mid_ = !tall && i < n * 2 / 3; const int model = tall ? M_TOWER + (int)(q % 4) : mid_ && rich > 1 ? M_BLOCK + (int)(q % 5) : M_HOUSE + (int)(q % 4);
        put(model, d, &g, M * (tall ? .80f : mid_ ? .85f : 1.45f), tall ? .72f + .10f * rich + .3f * ((q >> 8) % 100) / 100 : 1, floorf((q >> 16) % 4) * 1.5708f + .2f * (s % 5), WALL[(q >> 4) % 6], ROOF[(q >> 9) % 4], big ? 1.75f : .85f); }
}
void globe_plant(const Mesh *m) {
    routes_ready(); toys = cities = 0; const Earth *E = globe_map(); Ground g; float d[3];
    views = ON_EARTH | ON_NATIONS; // Cities first: every country's port, and a town in the middle of every province.
    for (int i = 0; i < COUNTRIES; i++) { const Country *c = &COUNTRY[i]; float at[3]; if (i) earth_dir(c->lon, c->lat, at); else earth_dir(42.05f, -6.05f, at);
        for (int k = 0; k < 90; k++) { const float r = .0035f * sqrtf((float)k), a = k * 2.4f; step(at, cosf(a) * r, sinf(a) * r, d); if (globe_ground(d, &g) && g.country == i && g.shore >= (i ? 16 : 10)) { city(d, c->skill, 1, (uint32_t)i + 1, !i); break; } } }
    for (int i = 0; i < EARTH_PROVINCES; i++) { const EarthProvince *p = &E->province[i]; earth_dir(p->lon, p->lat, d); if (p->country >= COUNTRIES || !globe_ground(d, &g) || g.country != p->country || g.shore < 14 || !free_of_cities(d, .045f)) continue; city(d, COUNTRY[p->country].skill, 0, (uint32_t)i + 100, !p->country); }
    views = ON_EARTH; // Mountains.
    for (int pass = 0; pass < 2; pass++) { const float h = pass ? .0118f : .0165f; const int rows = (int)(3.14159f / h); for (int y = 0; y < rows; y++) { const float la = -1.5708f + (y + .5f) * h, cl = cosf(la); const int cols = (int)(6.28319f * cl / h) + 1; for (int x = 0; x < cols; x++) {
        const uint32_t q = hash2(x, y, 500 + (uint32_t)pass); const float jx = ((q & 1023) / 1023.f - .5f) * .7f, jy = ((q >> 10 & 1023) / 1023.f - .5f) * .7f, r = (q >> 20) / 4095.f, lat = la + jy * h, lon = -3.14159f + (x + .5f + jx) * 6.28319f / cols; earth_dir(lon / RAD, lat / RAD, d);
        if (!globe_ground(d, &g) || g.country >= COUNTRIES || g.shore < 9) continue; const float km = g.high * .04f;
        if (!pass) { const float need = 1.35f + 1.1f * r; float up[3], down[3]; Ground hi, lo; step(d, .02f, .012f, up); step(d, -.02f, -.012f, down); const int edge = !globe_ground(up, &hi) || !globe_ground(down, &lo) || fabsf(hi.high - lo.high) > 16; if (!edge && r < .72f) continue; if (km < need || !free_of_cities(d, .026f)) continue; const float s = .0065f + .0035f * fminf(km, 5) * (.7f + .6f * r); put(M_PEAK + (int)(q >> 5 & 1), d, &g, s, .72f + .45f * r, r * 40, km + fabsf(lat / RAD) * .05f > 4.3f + r ? 0xc0a48e : 0xc49468, km + fabsf(lat / RAD) * .055f + r * .8f > 4.6f ? 0xffffff : 0xb08a68, 1.9f); continue; }
        // Forests: what grows depends on the same colours the ground is painted with.
        const float w = (g.col[1] - g.col[0]), deg = fabsf(lat / RAD); if (deg > 68 || km > 2.6f || !free_of_cities(d, .017f) || g.shore < 9) continue; const int coast = g.shore < 26 && deg < 24 && w > -4; float many = ramp(6, 24, w) * .95f; int model; uint32_t a, b = 0; float size;
        if (coast && r > .45f) { model = M_PALM + (int)(q >> 6 & 1); a = 0x6fae34; size = .00088f; many = .55f; }
        else if (deg > 47 || km > 1.9f) { model = M_PINE + (int)(q >> 6 & 1); a = r > .5f ? 0x2f7350 : 0x3b8254; size = .00080f; }
        else if (w > 14) { model = M_TREE + (int)((q >> 6) % 3); a = r > .6f ? 0x3f9a38 : r > .3f ? 0x2f8437 : 0x54a83a; size = .00108f; }
        else if (deg < 26) { model = M_ACACIA + (int)(q >> 6 & 1); a = 0x86a23a; size = .00120f; many = w > -3 ? .16f : 0; }
        else { model = M_TREE + (int)((q >> 6) % 3); a = 0x5f9c3a; size = .00088f; many = fmaxf(many * .7f, w > 0 ? .12f : 0); }
        if (hash2(x, y, 900) % 1000 / 1000.f < many) put(model, d, &g, size * (.8f + .45f * r), 1, r * 40, a, b, 1.15f + .25f * r);
    } } }
    // What lies under the ground, for the minerals view: heaps of crystals, as big as the country's share.
    views = ON_ORE; float all[3] = {0}; for (int i = 0; i < COUNTRIES; i++) all[0] += COUNTRY[i].iron, all[1] += COUNTRY[i].copper, all[2] += COUNTRY[i].fuel;
    for (int i = 0; i < COUNTRIES; i++) { const float has[3] = {COUNTRY[i].iron / all[0], COUNTRY[i].copper / all[1], COUNTRY[i].fuel / all[2]}; static const uint32_t GLOW[3] = ORE_LIGHT; for (int o = 0; o < 3; o++) { const int heaps = has[o] < .002f ? 0 : (int)clampf(1 + has[o] * 40, 1, 7); int at = 0, tries = 0;
        while (at < heaps && tries++ < 400) { const uint32_t q = hash2(i * 16 + o, tries, 3100); const EarthFace *f = &E->face[(uint32_t)(((uint64_t)q * E->faces) >> 32)]; if (tries < 300) { int k = 0; uint32_t z = q; while (f->country != i && k++ < 4000) z = z * 1664525u + 1013904223u, f = &E->face[(uint32_t)(((uint64_t)z * E->faces) >> 32)]; } if (f->country != i) continue;
            float mid[3] = {0}, l = 0; for (int k = 0; k < 3; k++) for (int a = 0; a < 3; a++) mid[a] += E->point[f->p[k]].p[a]; for (int a = 0; a < 3; a++) l += mid[a] * mid[a]; for (int a = 0; a < 3; a++) d[a] = mid[a] / sqrtf(l); if (!globe_ground(d, &g) || g.shore < 9 || g.country != i) continue; int close = 0; for (int k = toys - 1; k >= 0 && toy[k].views == ON_ORE; k--) { const float *w = toy[k].t.p, x = w[0] - d[0], y = w[1] - d[1], zz = w[2] - d[2]; close |= x * x + y * y + zz * zz < .034f * .034f; } if (close && tries < 200) continue;
            put(M_CRYSTAL + (at & 1), d, &g, .014f + .055f * fminf(sqrtf(has[o]), .5f), 1, (float)(q % 63) / 10, GLOW[o], 0, 9); at++; } } }
    views = ON_EARTH; // Home is drawn five times its size, so it gets a wood of its own.
    for (int y = 0; y < 60; y++) for (int x = 0; x < 60; x++) { const uint32_t q = hash2(x, y, 1700); const float r = (q >> 20) / 4095.f; earth_dir(42.4f + (x - 30 + (q & 255) / 255.f * .8f) * .13f, -5.7f + (y - 30 + (q >> 8 & 255) / 255.f * .8f) * .13f, d); if (!globe_ground(d, &g) || g.country || g.shore < 8 || r > .62f || !free_of_cities(d, .0095f)) continue; put(q >> 16 & 3 ? M_PALM + (int)(q >> 6 & 1) : M_CLOVE + (int)(q >> 6 & 1), d, &g, .00042f * (.8f + .5f * r), 1, r * 70, q >> 16 & 3 ? 0x6fae34 : 0x3f9238, 0, .62f); }
    views = ON_EARTH | ON_NATIONS; // Clouds: they drift, so they are placed again for every picture.
    for (int i = 0; i < 34; i++) { const uint32_t q = hash2(i, 0, 2500); const float lat = asinf(((q & 1023) / 1023.f * 2 - 1) * .86f), lon = (q >> 10 & 1023) / 1023.f * 6.28319f; earth_dir(lon / RAD, lat / RAD, d); g = (Ground){.country = 255}; put(M_CLOUD + i % 3, d, &g, .020f + .022f * (q >> 20) / 4095.f, .75f, (float)i, 0xffffff, 0, 9); }
    static Toy sorted[TOYS]; int at = 0; for (int q = 0; q < MODELS; q++) { first[q] = at; LOD[q] = (uint8_t)light_lod(m, q, q >= M_CLOUD && q < M_ISLE ? 4000 : q >= M_HOUSE && q < M_HALL ? 220 : q == M_ACACIA || q == M_ACACIA + 1 ? 260 : 90); for (int i = 0; i < toys; i++) if (toy[i].model == q) sorted[at++] = toy[i]; } first[MODELS] = at; memcpy(toy, sorted, (size_t)at * sizeof *toy);
}
static const double WORTH_SHIP = 380; // about how many ships there are on all the seas
static uint32_t ships(const State *s, const View3 *v, float time, GlobeToy *out, uint32_t n) { // between two countries sail as many as they sell each other. What grows slowly becomes one more ship, slowly
    static float worth[COUNTRIES][COUNTRIES]; const Nations *w = &s->world.earth.n; if (!w->made || n + 400 > GLOBE_TOYS) return n; const GlobeLook *g = &s->globe.u; const float shown = (g->look < 1.5f ? 1 : 0) * (g->wave > 3.9f ? 1 : ramp(.3f, 1.5f, g->wave)); if (shown < .01f) return n;
    double all = 0, pay[GOODS]; int budget = 1; for (int k = 0; k < GOODS; k++) pay[k] = nations_price(k); for (int i = 1; i < COUNTRIES; i++) for (int j = 1; j < COUNTRIES; j++) { double x = 0; for (int k = 0; k < GOODS; k++) x += w->flow[i][j][k] * pay[k]; worth[i][j] = (float)x; all += x; }
    const float size = .043f / 20 * clampf(v->dist * .55f, .22f, 1.2f), half = tanf(v->fov / 2); float eye[3]; for (int a = 0; a < 3; a++) eye[a] = v->eye[a] / GLOBE_R;
    for (int i = 0; i < COUNTRIES; i++) for (int j = 0; j < COUNTRIES; j++) { const int you = !i && j == (int)s->world.earth.buyer && s->world.play.sold > 0; const float many = you ? 2.9f : i && j ? (float)(worth[i][j] / (all + 1e-9) * WORTH_SHIP) : 0; if (many < .35f) continue;
        int len; const float (*p)[3] = route(i, j, &len, &budget); if (len < 3) continue; const uint32_t q = hash2(i, j, 7100);
        for (int k = 0; k < 12; k++) { float grow = ramp(.35f, .8f, many - (float)k) * shown; if (grow < .01f) break; float t = (float)(q % 1000) / 1000 + k * .618034f + time * .85f / (float)(len + 6); t -= floorf(t); const float x = t * (float)(len - 1); grow *= ramp(0, 1.6f, x) * ramp(0, 1.6f, (float)(len - 1) - x); if (grow < .01f) continue;
            const float f = i < j ? x : (float)(len - 1) - x; const int c = (int)fminf(f, (float)(len - 2)); const float r = f - (float)c; const int b0 = c > 0 ? c - 1 : 0, b1 = c + 2 < len ? c + 2 : len - 1; float d[3], go[3]; for (int a = 0; a < 3; a++) d[a] = p[c][a] + (p[c + 1][a] - p[c][a]) * r, go[a] = mixf(p[c + 1][a] - p[b0][a], p[b1][a] - p[c][a], r) * (i < j ? 1 : -1); const float l = 1 / sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); for (int a = 0; a < 3; a++) d[a] *= l;
            const float h = hyp(d[0], d[2]) + 1e-6f, east = (go[0] * d[2] - go[2] * d[0]) / h, north = -go[0] * d[1] * d[0] / h + go[1] * h - go[2] * d[1] * d[2] / h; float at[3], e_[3], n_[3], u[3]; globe_bent(atan2f(d[0], d[2]), asinf(clampf(d[1], -1, 1)), v->bend, at, e_, n_, u);
            const float o[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]}, z = o[0] * v->fwd[0] + o[1] * v->fwd[1] + o[2] * v->fwd[2]; if (z < 0 || fabsf(o[0] * v->right[0] + o[1] * v->right[1] + o[2] * v->right[2]) > z * half * 1.75f + .05f || fabsf(o[0] * v->up[0] + o[1] * v->up[1] + o[2] * v->up[2]) > z * half + .05f || o[0] * u[0] + o[1] * u[1] + o[2] * u[2] > .05f * v->dist) continue;
            if (n < GLOBE_TOYS) out[n++] = (GlobeToy){.p = {d[0], d[1], d[2]}, .size = size * grow * (you ? 1.3f : 1), .tall = 1, .turn = atan2f(north, east), .a = g->tint[i], .country = 255}; } }
    return n;
}
uint32_t globe_see(const State *s, const Mesh *m, const View3 *v, float time, GlobeToy *out, GlobeDraw *draw, uint32_t *draws) { // what this picture shows, one group for each model
    uint32_t n = 0; *draws = 0; const float half = tanf(v->fov / 2), wide = half * 1.75f; float eye[3]; for (int a = 0; a < 3; a++) eye[a] = v->eye[a] / GLOBE_R; const GlobeLook *g = &s->globe.u;
    for (int q = 0; q < MODELS; q++) { const uint32_t from = n; const int cloud = q >= M_CLOUD && q < M_ISLE;
        for (int i = first[q]; i < first[q + 1] && n < GLOBE_TOYS; i++) { const Toy *o = &toy[i]; float grow = 1 - ramp(o->far * .86f, o->far, v->dist); if (grow <= 0) continue; GlobeToy t = o->t;
            float lon = o->lon, high = 1, u[3] = {t.p[0], t.p[1], t.p[2]}, at[3] = {t.p[0], t.p[1], t.p[2]}; if (cloud) { const float a = lon + time * .0035f * (1 + .3f * (i % 3)), cl = cosf(o->lat); lon = a; high = 1.055f; u[0] = cl * sinf(a); u[1] = sinf(o->lat); u[2] = cl * cosf(a); for (int k = 0; k < 3; k++) t.p[k] = at[k] = u[k] * high; }
            if (g->wave < 3.9f || (o->views >> (int)g->look & 1) == 0) { const float there = g->wave - acosf(clampf(u[0] * g->at[0] + u[1] * g->at[1] + u[2] * g->at[2], -1, 1)); grow *= mixf((float)(o->views >> (int)g->was & 1), (float)(o->views >> (int)g->look & 1), g->wave > 3.9f ? 1 : ramp(0, .22f, there)); if (grow <= .01f) continue; }
            if (v->bend < 1) { float e_[3], n_[3]; globe_bent(lon, o->lat, v->bend, at, e_, n_, u); for (int k = 0; k < 3; k++) at[k] += u[k] * (high - 1); }
            const float d[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]}, f = d[0] * v->fwd[0] + d[1] * v->fwd[1] + d[2] * v->fwd[2], r = d[0] * v->right[0] + d[1] * v->right[1] + d[2] * v->right[2], h = d[0] * v->up[0] + d[1] * v->up[1] + d[2] * v->up[2], room = .05f;
            if (f < -room || fabsf(r) > f * wide + room || fabsf(h) > f * half + room || d[0] * u[0] + d[1] * u[1] + d[2] * u[2] > .09f * v->dist) continue; // outside the picture, or behind the ball
            if (cloud) grow *= ramp(.30f, .75f, sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2])); if (grow <= .01f) continue; if (o->views == ON_ORE) grow *= clampf(v->dist * .8f, .35f, 2.4f); t.size *= grow; out[n++] = t; } // ore stays big enough to see from afar
        if (n > from) draw[(*draws)++] = (GlobeDraw){m->model[q].lod[LOD[q]], from, n - from, !cloud || v->dist > .9f}; }
    const uint32_t from = n; n = ships(s, v, time, out, n); if (n > from) draw[(*draws)++] = (GlobeDraw){m->model[M_FREIGHTER].lod[0], from, n - from, v->dist < 1.2f};
    return n;
}

// Everything that stands on the land: light and soil, plants, rocks, clouds and far islands. The town is in town.c.
#include "game.h"
#include "noise.h"
#include "models.h"
#include "world.h"
#include "home.h"
#include <dispatch/dispatch.h>
#include <stdlib.h>
#include <string.h>

const char *const LAND_NAME[LANDS] = {"Red coast", "Island chain", "Volcano", "Dry canyons", "Stone towers", "Pine fjords", "Zanzibar"};
const char *const LAND_SAYS[LANDS] = {"Red cliffs, wide bays and thick jungle", "Small islands close together", "One huge mountain and very little flat land", "Dry red gorges, with palms by the water", "Steep green rocks standing in the sea", "Cold water, deep bays and pine woods", "The real coast and villages, and nothing to mine"};
void land_name(uint32_t kind, uint32_t seed, char out[40]) { // a first and a second half, chosen by the seed
    if (kind == LAND_ZANZIBAR) { memcpy(out, "Zanzibar", 9); return; }
    static const char *const A[LANDS][12] = {{"Porto ", "Santa ", "Cabo ", "Punta ", "Villa ", "Costa "}, {"Lantern ", "Swallow ", "Compass ", "Pelican ", "Driftwood ", "Halcyon "}, {"Ember ", "Cinder ", "Ash ", "Smoke ", "Kindle ", "Black "}, {"Sundown ", "Copper ", "Lonely ", "Rattle ", "Dusty ", "Redwall "}, {"Needle ", "Jade ", "Heron ", "Tall ", "Thousand ", "Mist "}, {"Skar", "Grim", "Ulv", "Rav", "Frost", "Storm"}},
        *const B[LANDS][12] = {{"Amaro", "Serena", "Coral", "Belmar", "Solana", "Tamar", "Corvo", "Palma"}, {"Keys", "Cays", "Banks", "Shallows", "Sands", "Reach", "Isles", "Atolls"}, {"Bay", "Harbour", "Point", "Landing", "Haven", "Shore", "Rest", "Coast"}, {"Wells", "Crossing", "Mesa", "Creek", "Bluff", "Springs", "Gulch", "Ridge"}, {"Bay", "Pillars", "Water", "Harbour", "Landing", "Haven", "Sound", "Cove"}, {"vik", "havn", "fjell", "sund", "nes", "dal", "holm", "berg"}};
    uint32_t h = hash2((int)seed, (int)kind, 515); const char *a = A[kind % LANDS][h % 6], *b = B[kind % LANDS][h / 6 % 8]; int n = 0; for (; *a; a++) out[n++] = *a; for (; *b; b++) out[n++] = *b; out[n] = 0;
}

// Colours of each world, in the order of P_ in shared.h.
static const uint32_t PAL[LANDS][PALETTE] = {
    //                LUSH      DRY       FLOOR     SAND      WET       SOIL      ROCK1     ROCK2     ROCK3     BAND      ROAD      SHALLOW   MID       DEEP      ZENITH    HORIZON   TOP
    [LAND_RED]     = {0x86a82a, 0xb8b03a, 0x4a5f2a, 0xf5daa2, 0xcfa76c, 0xd27a42, 0xea6433, 0xcb4f2a, 0xf5803f, 0xffb070, 0x6b6870, 0x5fe0c4, 0x22b2b6, 0x1566b0, 0x2c78e4, 0xa9d6fb, 0xffffff},
    [LAND_CHAIN]   = {0x7dba3a, 0xb9c653, 0x52702f, 0xfbeccb, 0xe0c391, 0xd9b27c, 0xd8c4a0, 0xc2a982, 0xe9d9b8, 0xf3e7cc, 0x77747a, 0x7deed6, 0x35cfd0, 0x1678c4, 0x2a7ee8, 0xb4defc, 0xffffff},
    [LAND_VOLCANO] = {0x5f9a2c, 0x95a83a, 0x35502a, 0x4b4648, 0x2f2c30, 0x6b4a3c, 0x5a5156, 0x463f45, 0x6e6468, 0x8b5a48, 0x5d5a60, 0x4fcfc0, 0x1a94a8, 0x0f4f94, 0x2a70d8, 0xa6d0f6, 0xffffff},
    [LAND_CANYON]  = {0xa3ac46, 0xd2b455, 0x7a7a38, 0xf1cf94, 0xcfa267, 0xd08a4c, 0xd9693a, 0xc05230, 0xec8f55, 0xf6bd84, 0x77706e, 0x62dcc4, 0x25aab0, 0x155fa6, 0x2d7ade, 0xbcdaf4, 0xffffff},
    [LAND_TOWERS]  = {0x6faa35, 0x9fb545, 0x3c5a2c, 0xf0dcae, 0xcbb07c, 0xb08a58, 0xb9b3a4, 0x9b9688, 0xcfcabb, 0xddd3bd, 0x6b6870, 0x5cd8b6, 0x1ea08e, 0x12607e, 0x3a86dc, 0xb8def2, 0xffffff},
    [LAND_PINES]   = {0x6a9a45, 0x97a858, 0x465a35, 0xd9cdb0, 0xb0a485, 0x8f7a5c, 0x8d929b, 0x747a85, 0xa3a8b0, 0xb5b3ae, 0x66666e, 0x62c4c4, 0x24849c, 0x124a78, 0x2f74cc, 0xb4d4ec, 0xf6faff},
    [LAND_ZANZIBAR] = {0x7fb03a, 0xb9b45a, 0x46652e, 0xfdf3dc, 0xe3d0a8, 0xcfae86, 0xcfc4ae, 0xa89c88, 0xe4dac4, 0xf0e8d4, 0x7a7470, 0x86f0da, 0x33cbd0, 0x1470b8, 0x2c80e6, 0xb6def8, 0xffffff},
};
static const float SNOW[LANDS] = {[LAND_RED] = 1e6f, [LAND_CHAIN] = 1e6f, [LAND_VOLCANO] = 1e6f, [LAND_CANYON] = 1e6f, [LAND_TOWERS] = 1e6f, [LAND_PINES] = 84, [LAND_ZANZIBAR] = 1e6f};

uint32_t colour_of(uint32_t kind, int which) { return PAL[kind][which]; }
static float lin(uint32_t c) { float x = (c & 255) / 255.f; return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
void palette(uint32_t kind, float out[PALETTE][4]) {
    for (int i = 0; i < PALETTE; i++) { uint32_t c = PAL[kind][i]; out[i][0] = lin(c >> 16); out[i][1] = lin(c >> 8); out[i][2] = lin(c); out[i][3] = i == P_TOP ? SNOW[kind] : i == P_SOIL && kind == LAND_ZANZIBAR ? 2 : 1; }
}

// ---- placing copies ----
int put(Make *w, int model, float x, float y, float z, float turn, float wide, float tall, uint32_t a, uint32_t b) {
    if (w->n >= BUILT_0) return 0;
    w->inst[w->n] = (Inst){{x, y, z}, tall, cosf(turn) * wide, sinf(turn) * wide, a, b | (uint32_t)is_plant(model) << 31}; w->what[w->n++] = (uint16_t)model; return 1;
}
static uint32_t blend(uint32_t a, uint32_t b, float t) { // between two colours, a little brighter or darker is up to the caller
    uint32_t o = 0; for (int k = 16; k >= 0; k -= 8) o |= (uint32_t)clampf(mixf((float)(a >> k & 255), (float)(b >> k & 255), t), 0, 255) << k;
    return o;
}

static int at(float x) { int i = (int)lrintf((x + (ISLE - 1) / 2 * CELL) / CELL) + (GRID - ISLE) / 2; return i < 0 ? 0 : i >= GRID ? GRID - 1 : i; }

// Metres to the nearest sea: above 0 on land, below 0 in the water.
void shore_distance(const State *s, float *out, float level) {
    const int O = land_from(s->world.kind), E = GRID - O; if (O) for (int i = 0; i < GRID * GRID; i++) out[i] = -999;
    for (int j = O; j < E; j++) for (int i = O; i < E; i++) {
        float h = s->h[j][i] - level, g = 1e9f; for (int q = 0; q < 4; q++) { int a = i + (q == 0) - (q == 1), b = j + (q == 2) - (q == 3); if (a < O || b < O || a >= E || b >= E) continue; float k = s->h[b][a] - level; if ((h > 0) != (k > 0)) g = fminf(g, CELL * fabsf(h) / (fabsf(h) + fabsf(k) + 1e-6f)); }
        out[j * GRID + i] = g;
    }
    const float A = CELL, D = CELL * 1.41421f;
    #define TRY(u, v, k) if ((u) >= O && (v) >= O && (u) < E && (v) < E) o = fminf(o, out[(v) * GRID + (u)] + (k))
    for (int j = O; j < E; j++) for (int i = O; i < E; i++) { float o = out[j * GRID + i]; TRY(i - 1, j, A); TRY(i, j - 1, A); TRY(i - 1, j - 1, D); TRY(i + 1, j - 1, D); out[j * GRID + i] = o; }
    for (int j = E - 1; j >= O; j--) for (int i = E - 1; i >= O; i--) { float o = out[j * GRID + i]; TRY(i + 1, j, A); TRY(i, j + 1, A); TRY(i + 1, j + 1, D); TRY(i - 1, j + 1, D); out[j * GRID + i] = o; }
    #undef TRY
    for (int j = O; j < E; j++) for (int i = O; i < E; i++) if (s->h[j][i] <= level) out[j * GRID + i] *= -1;
}

// Slope, light from the sky, sand, bare soil and dryness, for every 2 m of land.
static void fields(State *s, Make *w) {
    const uint32_t kind = s->world.kind, sd = w->seed; const float *shore = w->shore;
    dispatch_apply(GRID, DISPATCH_APPLY_AUTO, ^(size_t jj) { const int j = (int)jj; for (int i = 0; i < GRID; i++) {
        float x = i * CELL - WORLD / 2, z = j * CELL - WORLD / 2, h = s->h[j][i], d = shore[j * GRID + i], open_sea = ramp(95, 45, w->sea[j * GRID + i]); if (h < -3) { s->land[j][i][0] = s->land[j][i][1] = 128; s->land[j][i][2] = 255; s->soil[j][i][0] = 255; continue; }
        int l = i ? i - 1 : 0, r = i < GRID - 1 ? i + 1 : i, u = j ? j - 1 : 0, v = j < GRID - 1 ? j + 1 : j; float gx = (s->h[j][l] - s->h[j][r]) / ((r - l) * CELL), gz = (s->h[u][i] - s->h[v][i]) / ((v - u) * CELL), k = 1 / sqrtf(gx * gx + gz * gz + 1);
        // How much sky each spot can see: look for the horizon in eight directions.
        float open = 0; static const int STEP[5] = {2, 5, 11, 24, 50}; static const int DIR[8][2] = {{5, 0}, {4, 4}, {0, 5}, {-4, 4}, {-5, 0}, {-4, -4}, {0, -5}, {4, -4}};
        for (int q = 0; q < 8; q++) { float up = 0; for (int e = 0; e < 5; e++) { int a = i + DIR[q][0] * STEP[e] / 5, b = j + DIR[q][1] * STEP[e] / 5; if (a < 0 || b < 0 || a >= GRID || b >= GRID) break; up = fmaxf(up, (s->h[b][a] - h) / (STEP[e] * CELL)); } open += 1 - up / sqrtf(1 + up * up); }
        float slope = 1 - k, n1 = fbm(x / 74, z / 74, sd + 201, 3), n2 = fbm(x / 21, z / 21, sd + 207, 2), dry = .5f + .9f * fbm(x / 190, z / 190, sd + 211, 3) + (kind == LAND_CANYON ? .28f : kind == LAND_RED ? .04f : kind == LAND_TOWERS || kind == LAND_VOLCANO ? -.16f : 0) + (h > 40 ? .1f : 0);
        float sand = open_sea * fmaxf(ramp(19 + 15 * n1, 11 + 13 * n1, d) * ramp(4.2f, 3.0f, h + 1.5f * n2) * ramp(.10f, .05f, slope), ramp(8, 5, d) * ramp(.24f, .14f, slope)), bare = ramp(.05f, .13f, slope + .05f * n2) * .75f + ramp(.30f, .55f, n1 + .4f * n2) * (kind == LAND_CANYON ? .8f : .45f); if (kind == LAND_VOLCANO) bare = fmaxf(bare, ramp(56, 88, h + 16 * n1)); if (kind == LAND_PINES) bare = fmaxf(bare, ramp(74, 100, h + 14 * n1) * .8f);
        const int home = kind == LAND_ZANZIBAR; float trees = 0, mud = 0, east = 0, in = 99; if (home) { trees = home_cover(x, z, TREES); mud = ramp(.10f, .30f, home_cover(x, z, MANGROVE)); east = home_east(x, z); in = home_town(x, z); mud *= ramp(10, 60, in); sand *= 1 - mud; dry += .34f * east - .12f; bare = fmaxf(bare * (1 - .5f * mud), ramp(.6f, .9f, w->built[j * GRID + i]) * ramp(14, 4, in)); }
        // Where plants like to grow.
        float wet = kind == LAND_CANYON ? -.42f : kind == LAND_CHAIN ? -.02f : kind == LAND_RED ? .10f : kind == LAND_PINES ? .16f : .22f, j0 = wet + 1.25f * fbm(x / 132, z / 132, sd + 221, 3) + .25f * n2 + (kind == LAND_RED || kind == LAND_CANYON ? .30f * ramp(90, 20, d) : .1f);
        if (kind == LAND_CANYON) j0 += .55f * ramp(8, 3, h) * ramp(14, 26, d); // green only along the water
        if (home) j0 = 1.5f * (trees - .42f) + .5f * fbm(x / 60, z / 60, sd + 221, 3);
        float grow = ramp(-.10f, .16f, j0) * ramp(.36f, .20f, slope) * ramp(mixf(1, 7, open_sea), mixf(6, 22, open_sea), d + 8 * n2) * (kind == LAND_PINES ? ramp(88, 62, h + 14 * n2) : kind == LAND_VOLCANO ? ramp(74, 48, h + 16 * n1) : 1) * (1 - sand); if (home) grow = fmaxf(grow, mud * ramp(-.25f, 0, h) * ramp(1.9f, 1.3f, h));
        float road = w->road[j * GRID + i], town = w->built[j * GRID + i]; grow *= ramp(3, 8, road) * (town > .9f ? 0 : 1); bare = fmaxf(bare * (1 - .75f * ramp(.2f, .45f, town) * ramp(.95f, .8f, town)), ramp(7, 2, road) * (town > .3f && town < .9f ? .15f : .55f)); sand *= ramp(1, 5, road);
        uint8_t *a = s->land[j][i], *b = s->soil[j][i]; a[0] = (uint8_t)lrintf(127.5f + 127 * gx * k); a[1] = (uint8_t)lrintf(127.5f + 127 * gz * k); a[2] = (uint8_t)(255 * clampf(open / 8 * (1 - .40f * ramp(.6f, 1, town)), 0, 1)); a[3] = (uint8_t)(255 * clampf(grow, 0, 1));
        b[0] = (uint8_t)(255 * clampf(sand, 0, 1)); b[1] = (uint8_t)(255 * clampf(bare, 0, 1)); b[2] = (uint8_t)(255 * clampf(dry, 0, 1)); b[3] = (uint8_t)(255 * clampf(road / 8, 0, 1));
    } });
}

static float slope_at(const State *s, float x, float z) { const uint8_t *a = s->land[at(z)][at(x)]; float u = (a[0] - 127.5f) / 127, v = (a[1] - 127.5f) / 127; return 1 - sqrtf(fmaxf(1 - u * u - v * v, 0)); }

typedef struct { uint32_t a, b; } Two;
static void plants(State *s, Make *w) {
    const uint32_t kind = s->world.kind, sd = w->seed; const float step = kind == LAND_PINES ? 4.7f : kind == LAND_CANYON ? 6.2f : kind == LAND_ZANZIBAR ? 6.4f : 5.3f; const float L = land_size(kind); const int n = (int)((L - 80) / step);
    static const Two LEAF[LANDS] = {{0x74922a, 0x35682e}, {0x6f9c2c, 0x3f7a30}, {0x4a8426, 0x27602a}, {0x7e9434, 0x596f30}, {0x4f8e2c, 0x2a6636}, {0x2f6a3c, 0x245438}, {0x5f9430, 0x3b7434}}, PALM[LANDS] = {{0x839f3e, 0x5f8c36}, {0x88a644, 0x66963c}, {0x6e9238, 0x4f7f36}, {0x84964a, 0x687f40}, {0x789d3e, 0x568a38}, {0x708c48, 0x567a40}, {0x6f8742, 0x50743a}};
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        #define R(k) rnd(i, j, sd + 700 + (k))
        float x = 40 - L / 2 + (i + .15f + .7f * R(0)) * step, z = 40 - L / 2 + (j + .15f + .7f * R(1)) * step; int a = at(x), b = at(z); float y = s->h[b][a]; if (y < .5f && !(kind == LAND_ZANZIBAR && y > -.3f && s->land[b][a][3] > 90)) continue;
        float grow = s->land[b][a][3] / 255.f, d = w->shore[b * GRID + a], sl = slope_at(s, x, z), road = w->road[b * GRID + a], town = w->built[b * GRID + a], pick = R(2), turn = R(3) * 6.2832f, big = .78f + .5f * R(4), tone = R(5); y = ground_at(s, x, z);
        uint32_t leaf = blend(LEAF[kind].a, LEAF[kind].b, clampf(.5f + 1.1f * fbm(x / 60, z / 60, sd + 731, 2) + .5f * (tone - .5f), 0, 1)), palm = blend(PALM[kind].a, PALM[kind].b, tone); // whole groves share a tone
        if (town > .9f || road < 3.6f || (town > .1f && R(13) > .30f)) continue; // gardens: a tree here and there
        const float cold = y + 16 * fbm(x / 74, z / 74, sd + 201, 3) - SNOW[kind]; if (cold > (kind == LAND_PINES ? 4 : -14)) continue; // nothing green above the snow line, only a few pines just under it
        if (cold > -14 && R(6) >= grow) continue;
        if (kind == LAND_ZANZIBAR && road > 4 && town < .1f) {
            if (y < 1.7f && home_cover(x, z, MANGROVE) > .12f) { if (R(6) < grow) put(w, M_MANGROVE + (pick > .6f), x, y - .25f, z, turn, big, big * (.8f + .4f * R(7)), blend(0x4c8a3c, 0x2f6c3a, tone), 0); continue; }
            const float X = 40 - L / 2 + (i + .5f) * step, Z = 40 - L / 2 + (j + .5f) * step; if (home_cloves(X, Z, sd) > .5f && sl < .2f) { if (i % 13 && j % 17) put(w, M_CLOVE + (pick > .7f), X, ground_at(s, X, Z) - .2f, Z, turn, .95f + .15f * tone, .9f + .25f * R(7), blend(0x3f7d34, 0x5a9438, R(8) * R(8)), 0); continue; } // clove trees stand in rows, with paths between the fields
        }
        if (R(6) < grow) { // inside the jungle
            if (kind == LAND_ZANZIBAR && R(9) < .72f * home_east(x, z)) { put(w, pick < .8f ? M_BUSH + (tone > .5f) : M_ACACIA + 1, x, y - .2f, z, turn, big * 1.15f, big * 1.1f, leaf, 0); continue; } // low thicket on the dry coral of the east
            if (kind == LAND_PINES) { put(w, M_PINE + (pick > .6f), x, y - .3f, z, turn, big, big * (.85f + .4f * R(7)), leaf, 0); continue; }
            if (kind == LAND_CANYON) { put(w, pick < .55f ? M_ACACIA + (tone > .5f) : pick < .8f ? M_BUSH + (tone > .5f) : M_PALM + (int)(tone * 2.99f), x, y - .3f, z, turn, big, big, pick < .8f ? leaf : palm, 0); continue; }
            float palms = kind == LAND_CHAIN ? .62f : kind == LAND_ZANZIBAR ? .42f : .20f + .35f * ramp(60, 18, d); 
            if (pick < palms) put(w, M_PALM + (int)(tone * 2.99f), x, y - .2f, z, turn, big * 1.05f, big * 1.15f, palm, 0);
            else put(w, M_TREE + (int)(R(7) * 2.99f), x, y - .4f, z, turn, big, big * (.8f + .35f * R(8)), leaf, 0);
            if (R(9) < .5f) { float u = x + (R(10) - .5f) * 6, v = z + (R(11) - .5f) * 6; put(w, R(12) < .4f ? M_FERN + (R(12) < .2f) : M_BUSH + (tone > .5f), u, ground_at(s, u, v) - .15f, v, turn * 1.7f, big * .95f, big * .9f, blend(leaf, palm, R(12) * .6f), 0); }
        } else { // open ground: scattered bushes, a few palms, boulders under the cliffs
            float edge = grow > .03f ? 1 : 0, beach = s->soil[b][a][0] / 255.f;
            if (kind != LAND_PINES && kind != LAND_CANYON && d > 5 && d < 34 && sl < .12f && pick < (kind == LAND_CHAIN || kind == LAND_ZANZIBAR ? .30f : .13f)) put(w, M_PALM + (int)(tone * 2.99f), x, y - .2f, z, turn, big * 1.05f, big * 1.1f, palm, 0);
            else if (sl < .25f && beach < .3f && pick < .05f + .30f * edge) put(w, R(7) < .3f ? M_FERN + 1 : M_BUSH + (tone > .5f), x, y - .12f, z, turn, big, big * .9f, leaf, 0);
            else if (kind == LAND_CANYON && sl < .1f && pick < .075f) put(w, M_ACACIA + (tone > .5f), x, y - .2f, z, turn, big, big, leaf, 0);
            else if (kind == LAND_PINES && sl < .3f && y < 78 && pick < .05f) put(w, M_PINE + 1, x, y - .3f, z, turn, big * .8f, big * .8f, leaf, 0);
        }
        #undef R
    }
    // Rocks: rubble at the foot of cliffs, boulders by the water, a few on open ground.
    const float rs = 7; const int rn = (int)((L - 80) / rs); const uint32_t r1 = PAL[kind][P_ROCK1], r3 = PAL[kind][P_ROCK3];
    for (int j = 0; j < rn; j++) for (int i = 0; i < rn; i++) {
        #define R(k) rnd(i, j, sd + 900 + (k))
        float x = 40 - L / 2 + (i + R(0)) * rs, z = 40 - L / 2 + (j + R(1)) * rs; int a = at(x), b = at(z); float y = s->h[b][a], d = w->shore[b * GRID + a]; if (y < -1.6f || w->built[b * GRID + a] > .1f || w->road[b * GRID + a] < 5) continue;
        float sl = slope_at(s, x, z), near = 0; for (int q = 0; q < 6; q++) near = fmaxf(near, slope_at(s, x + 11 * cosf(q * 1.05f), z + 11 * sinf(q * 1.05f)));
        float foot = sl < .22f ? ramp(.30f, .55f, near) * .55f : 0, wet = fabsf(d) < 7 && near > .06f ? .22f : 0, lone = .004f, p = R(2); if (p > foot + wet + lone) continue;
        float big = mixf(.55f, 1.5f, R(3) * R(3)) * (foot > .2f && R(4) < .25f ? 2.0f : 1); put(w, M_ROCK + (int)(R(5) * 4.99f), x, ground_at(s, x, z) - .25f * big, z, R(6) * 6.2832f, big, big * mixf(.75f, 1.2f, R(7)), blend(r1, r3, R(8)), 0);
        #undef R
    }
}

static void scenery(State *s, Make *w) { // clouds and islands far away
    const uint32_t sd = w->seed; const int home = s->world.kind == LAND_ZANZIBAR; const float out = home ? 1100 : 0;
    for (int i = 0; i < 46; i++) {
        float a = 6.2832f * (i + rnd(i, 1, sd + 50)) / 46, r = 2200 + out + 6200 * rnd(i, 2, sd + 50), big = (230 + 420 * rnd(i, 3, sd + 50)) * (.6f + r / 9000);
        put(w, M_CLOUD + i % 3, cosf(a) * r, 560 + 900 * rnd(i, 4, sd + 50) * (.35f + r / 8400), sinf(a) * r, rnd(i, 5, sd + 50) * 6.28f, big, big * (.55f + .4f * rnd(i, 6, sd + 50)), 0xffffff, 0);
    }
    if (home) for (int i = 0; i < 26; i++) put(w, M_ISLE + i % 3, -6200 - 900 * rnd(i, 1, sd + 60), -4, -8500 + 680 * (i + rnd(i, 2, sd + 60)), rnd(i, 4, sd + 60) * 6.28f, 1000 + 500 * rnd(i, 3, sd + 60), 60 + 110 * rnd(i, 5, sd + 60), 0x5c7a3c, 0x9a8a68); // Africa
    else for (int i = 0; i < 9; i++) {
        float a = 6.2832f * (i + .8f * rnd(i, 1, sd + 60)) / 9, r = 3600 + 4200 * rnd(i, 2, sd + 60), big = 500 + 900 * rnd(i, 3, sd + 60);
        put(w, M_ISLE + i % 3, cosf(a) * r, -2, sinf(a) * r, rnd(i, 4, sd + 60) * 6.28f, big, 110 + 240 * rnd(i, 5, sd + 60), PAL[s->world.kind][P_FLOOR], PAL[s->world.kind][P_ROCK1]);
    }
}

static int sandy(const State *s, float x, float z) { // open sand, with no jetty over it
    if (s->soil[at(z)][at(x)][0] < 140) return 0;
    for (int i = 0; i < s->ndecks; i++) { const Deck *d = &s->decks[i]; const float dx = d->x1 - d->x0, dz = d->z1 - d->z0, t = clampf(((x - d->x0) * dx + (z - d->z0) * dz) / (dx * dx + dz * dz), 0, 1); if (hyp(x - d->x0 - t * dx, z - d->z0 - t * dz) < d->hw + 2.2f) return 0; }
    return 1;
}
void world_make(State *s) {
    shape_land(s);
    Make *w = calloc(1, sizeof *w); w->seed = s->world.seed * 977 + s->world.kind * 31;
    put(w, M_TOWN, 0, 0, 0, 0, 1, 1, 0xc0905c, 0xf4efe2); // quays, jetties and bridges: already in world coordinates
    shore_distance(s, w->shore, 0); shore_distance(s, w->sea, s->world.kind == LAND_CHAIN ? -1.3f : -2.7f); town_make(s, w);
    fields(s, w);
    for (uint32_t n = 0; n < w->n; n++) if (w->what[n] == M_PARASOL && !sandy(s, w->inst[n].p[0], w->inst[n].p[2])) { w->inst[n] = w->inst[--w->n]; w->what[n] = w->what[w->n]; n--; } // only now it is known where the sand is
    plants(s, w);
    uint32_t near = w->n; scenery(s, w);
    // Sort the copies by the patch of land they stand on. The last group is always looked at.
    uint32_t count[NPATCH * NPATCH + 1] = {0}, *key = malloc(sizeof *key * MAX_INST);
    for (uint32_t i = 0; i < w->n; i++) { int a = (int)((w->inst[i].p[0] + WORLD / 2) / (PATCH * CELL)), b = (int)((w->inst[i].p[2] + WORLD / 2) / (PATCH * CELL)); key[i] = i >= near || w->what[i] == M_TOWN || a < 0 || b < 0 || a >= NPATCH || b >= NPATCH ? NPATCH * NPATCH : (uint32_t)(b * NPATCH + a); count[key[i]]++; }
    s->cell[0] = 0; for (int i = 0; i <= NPATCH * NPATCH; i++) s->cell[i + 1] = s->cell[i] + count[i];
    uint32_t next[NPATCH * NPATCH + 1]; memcpy(next, s->cell, sizeof next);
    for (uint32_t i = 0; i < w->n; i++) { uint32_t q = next[key[i]]++; s->inst[q] = w->inst[i]; s->what[q] = w->what[i]; }
    s->ninst = w->n; free(key); free(w); scene_ready(s); ore_make(s);
}

// Noise that repeats at the edges, so one small picture can cover the whole world.
static float tile(float x, float z, int period, uint32_t s) {
    float fx = floorf(x), fz = floorf(z), u = x - fx, v = z - fz, c[4]; int i = (int)fx, j = (int)fz;
    for (int q = 0; q < 4; q++) { uint32_t h = hash2((i + (q & 1)) % period, (j + (q >> 1)) % period, s); c[q] = (((int)(h & 0xffff) - 32768) * (u - (q & 1)) + ((int)(h >> 16) - 32768) * (v - (q >> 1))) * (1 / 21000.f); }
    u = u * u * u * (u * (u * 6 - 15) + 10); v = v * v * v * (v * (v * 6 - 15) + 10); return mixf(mixf(c[0], c[1], u), mixf(c[2], c[3], u), v);
}
void noise_build(uint8_t out[NOISE][NOISE][4]) {
    for (int j = 0; j < NOISE; j++) for (int i = 0; i < NOISE; i++) {
        float x = (i + .5f) / NOISE, z = (j + .5f) / NOISE, a = 0, b = 0, c = 0, near = 9, next = 9;
        for (int o = 0; o < 5; o++) { int p = 4 << o; a += tile(x * p, z * p, p, 11 + (uint32_t)o) * powf(.5f, o + 1); }
        for (int o = 0; o < 4; o++) { int p = 9 << o; b += tile(x * p, z * p, p, 31 + (uint32_t)o) * powf(.5f, o + 1); }
        for (int o = 0; o < 3; o++) { int p = 24 << o; c += tile(x * p, z * p, p, 51 + (uint32_t)o) * powf(.5f, o + 1); }
        for (int q = 0; q < 9; q++) { int u = (int)floorf(x * 12) + q % 3 - 1, v = (int)floorf(z * 12) + q / 3 - 1, m = (u + 12) % 12, k = (v + 12) % 12; float dx = u + .1f + .8f * rnd(m, k, 71) - x * 12, dz = v + .1f + .8f * rnd(m, k, 72) - z * 12, d = sqrtf(dx * dx + dz * dz); if (d < near) { next = near; near = d; } else if (d < next) next = d; }
        out[j][i][0] = (uint8_t)clampf(127.5f + 190 * a, 0, 255); out[j][i][1] = (uint8_t)clampf(127.5f + 190 * b, 0, 255); out[j][i][2] = (uint8_t)clampf(127.5f + 190 * c, 0, 255); out[j][i][3] = (uint8_t)clampf(255 * (next - near) * 1.3f, 0, 255); // the last one: a web of cells
    }
}

// Painted detail, also repeating. Red: overlapping leaves. Green: patches of stone. Blue: grain. Alpha: planks and panels.
void detail_build(uint8_t out[NOISE][NOISE][4]) {
    enum { N = NOISE }; static float top[N][N]; for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) top[j][i] = .16f;
    const int LEAVES = 1500;
    for (int k = 0; k < LEAVES; k++) { // later leaves lie on top and catch more light
        float t = (float)k / LEAVES, cx = rnd(k, 1, 301) * N, cy = rnd(k, 2, 301) * N, a = rnd(k, 3, 301) * 6.2832f, len = mixf(8, 13, rnd(k, 4, 301)), wide = len * mixf(.36f, .50f, rnd(k, 5, 301)), light = mixf(.26f, 1.0f, t) * mixf(.82f, 1.10f, rnd(k, 6, 301)), c = cosf(a), s = sinf(a);
        for (int y = (int)(cy - len) - 1; y <= (int)(cy + len) + 1; y++) for (int x = (int)(cx - len) - 1; x <= (int)(cx + len) + 1; x++) {
            float u = ((x - cx) * c + (y - cy) * s) / len, v = (-(x - cx) * s + (y - cy) * c) / wide, edge = (1 - u * u) * (1 - .25f * u) - fabsf(v); if (fabsf(u) > 1 || edge < 0) continue;
            float w = light * (v > 0 ? 1.06f : .84f) * (.80f + .28f * (u * .5f + .5f)), *q = &top[(y + N * 2) % N][(x + N * 2) % N]; *q = mixf(*q, w, clampf(edge * wide, 0, 1)); }
    }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        float x = (i + .5f) / N, z = (j + .5f) / N, wx = x + .012f * tile(x * 9, z * 9, 9, 311), wz = z + .010f * tile(x * 11, z * 11, 11, 312), stone = 0, amp = .62f;
        for (int o = 0; o < 2; o++) { int rows = o ? 23 : 11, r = (int)floorf(wz * rows + 64) , cols = (o ? 13 : 6) + (int)(hash2((r % rows + rows) % rows, 5, 313 + (uint32_t)o) % 3); float u = wx * cols + rnd((r % rows + rows) % rows, 7, 314 + (uint32_t)o); int q = ((int)floorf(u + 64) % cols + cols) % cols; stone += amp * rnd((r % rows + rows) % rows, q, 315 + (uint32_t)o); amp = .38f; }
        float grain = .5f + .30f * tile(x * 64, z * 64, 64, 321) + .22f * tile(x * 128, z * 128, 128, 322) + .20f * tile(x * 12, z * 12, 12, 323), row = z * 16, plank = .5f + .5f * (rnd((int)row, 3, 331) - .5f) - .45f * (1 - ramp(0, .10f, fminf(row - floorf(row), 1 - row + floorf(row))));
        out[j][i][0] = (uint8_t)(255 * clampf(top[j][i], 0, 1)); out[j][i][1] = (uint8_t)(255 * clampf(stone, 0, 1)); out[j][i][2] = (uint8_t)(255 * clampf(grain, 0, 1)); out[j][i][3] = (uint8_t)(255 * clampf(plank, 0, 1));
    }
}

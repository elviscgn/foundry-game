// What lies underground: deposits, grown from the world's seed like everything else.
#include "game.h"
#include "noise.h"
#include <string.h>

const char *const MAT_NAME[NMAT] = {"Earth", "Stone", "Iron", "Copper", "Coal"};
const uint8_t RICH[LANDS][3] = { // how many deposits of iron, copper and coal each kind of world has. What is missing has to be bought
    [LAND_RED] = {5, 2, 2}, [LAND_CHAIN] = {2, 3, 2}, [LAND_VOLCANO] = {2, 5, 0}, [LAND_CANYON] = {3, 4, 1}, [LAND_TOWERS] = {1, 2, 5}, [LAND_PINES] = {4, 0, 4}};
static const float DENSE[NMAT] = {[IRON] = 3.4f, [COPPER] = 2.7f, [COAL] = 1.35f}; // tonnes in a cubic metre

float vein_at(const Vein *v, float x, float z) { // above 0 over the deposit, about 1 in the middle
    float dx = x - v->x, dz = z - v->z; if (dx * dx + dz * dz > v->r * v->r * 3) return -1;
    return 1 - hyp(dx * v->c + dz * v->s, (dz * v->c - dx * v->s) * v->k) / v->r + .62f * fbm(x / v->r * 1.3f, z / v->r * 1.3f, v->salt, 4);
}
int ore_at(const State *s, float x, float y, float z) { // 0: no ore here
    for (int i = 0; i < s->nveins; i++) { const Vein *v = &s->veins[i]; float f = vein_at(v, x, z); if (f > 0 && fabsf(y - v->y - v->dip * (x - v->x)) < v->thick / 2 * sqrtf(fminf(f, 1))) return v->mat; }
    return 0;
}

static float dry_around(const State *s, float x, float z, float r) { // the lowest land around a place
    float low = 1e9f; for (int q = 0; q < 12; q++) low = fminf(low, ground_at(s, x + cosf(q * .5236f) * r, z + sinf(q * .5236f) * r)); return low;
}
void ore_make(State *s) {
    const uint32_t sd = s->world.seed * 7919 + s->world.kind * 101 + 9; const uint8_t *rich = RICH[s->world.kind]; const Yard *m = &s->town.mine; uint32_t n = 0; const float L = land_size(s->world.kind); int left[3] = {rich[0], rich[1], rich[2]}, most = rich[1] > rich[0], first = m->half > 0; if (rich[2] > rich[most]) most = 2;
    #define R rnd((int)n++, 5, sd)
    s->nveins = 0; memset(s->ore, 0, sizeof s->ore);
    for (int total = rich[0] + rich[1] + rich[2], k = 0; k < total && s->nveins < VEINS; k++) {
        int a = most; if (!first) while (!left[a = (int)(R * 2.999f)]) ; // the mine already stands on what this world has most of
        left[a]--;
        Vein v = {.mat = (uint8_t)(IRON + a), .salt = sd + 40 + (uint32_t)s->nveins}; v.k = 1.1f + .7f * R; v.r = 34 + 34 * R; v.thick = 6 + 8 * R; v.dip = (R - .5f) * .12f; float turn = R * 3.14f, down = R, best = -1e9f, deep = 2 + 26 * down * down; v.c = cosf(turn); v.s = sinf(turn);
        if (first) { v.x = m->x - m->ox * (m->deep + 34); v.z = m->z - m->oz * (m->deep + 34); v.r = 58; v.thick = 12; v.y = m->y + 3; best = 1; }
        for (int q = 0, good = 0; q < 700 && good < 40 && !first; q++) { // the spot farthest from the others, on dry land
            float x = (R - .5f) * L * .86f, z = (R - .5f) * L * .86f, h = ground_at(s, x, z), gap = 700; if (h < 4 || dry_around(s, x, z, v.r * .8f) < .8f) continue; good++;
            for (int i = 0; i < s->nveins; i++) gap = fminf(gap, hyp(x - s->veins[i].x, z - s->veins[i].z) - s->veins[i].r); gap *= .7f + .3f * R; if (gap > best) { best = gap; v.x = x; v.z = z; v.y = fmaxf(h - deep - v.thick / 2, DIG_Y0 + 5 + v.thick / 2); } }
        first = 0; if (best < -1e8f) continue; // no room for it
        // Draw it on the map of ore, and weigh it on the way.
        const float cell = WORLD / OMAP; float sum = 0; int i0 = (int)((v.x - v.r * 1.75f + WORLD / 2) / cell), j0 = (int)((v.z - v.r * 1.75f + WORLD / 2) / cell), w = (int)(v.r * 3.5f / cell) + 1;
        for (int j = j0 < 0 ? 0 : j0; j <= j0 + w && j < OMAP; j++) for (int i = i0 < 0 ? 0 : i0; i <= i0 + w && i < OMAP; i++) { float x = (i + .5f) * cell - WORLD / 2, z = (j + .5f) * cell - WORLD / 2, f = vein_at(&v, x, z); if (f <= -1) continue; uint8_t *o = &s->ore[j][i][a], t = (uint8_t)(127.5f + 127.5f * clampf(f, -1, 1)); if (t > *o) *o = t; if (f > 0) sum += v.thick * sqrtf(fminf(f, 1)) * cell * cell; }
        float t = sum * DENSE[v.mat], unit = t > 1e5f ? 1e4f : 1e3f; v.tons = fmaxf(roundf(t / unit), 1) * unit; v.top = fmaxf(ground_at(s, v.x, v.z) - v.y - v.thick / 2, 0); s->veins[s->nveins++] = v;
    }
    #undef R
}

// A pretend country for the simulation tests: 4 km across, about 1,000 crossings, everything busy at once.
#pragma once
#include "sim.h"
#include <stdlib.h>
#include <string.h>
static uint32_t pdice; static uint32_t proll(uint32_t n) { pdice ^= pdice << 13; pdice ^= pdice >> 17; pdice ^= pdice << 5; return (uint32_t)(((uint64_t)pdice * n) >> 32); }
static uint32_t boss(uint32_t *b, uint32_t i) { while (b[i] != i) i = b[i] = b[b[i]]; return i; }
static uint32_t root2(uint32_t v) { uint32_t r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
static void pretend(Sim *s, uint32_t seed) {
    enum { SIDE = 32 }; memset(s, 0, sizeof *s); pdice = seed * 2654435761u | 1; s->nnode = SIDE * SIDE;
    // Crossings that are close together get close numbers, so that a group of destinations is a neighbourhood: X and Z are woven together bit by bit.
    #define WEAVE(x, z) ({ uint32_t w_ = 0; for (int b_ = 0; b_ < 5; b_++) w_ |= ((x) >> b_ & 1) << (2 * b_) | ((z) >> b_ & 1) << (2 * b_ + 1); w_; })
    static uint8_t gx[SIDE * SIDE], gz[SIDE * SIDE]; for (uint32_t z = 0; z < SIDE; z++) for (uint32_t x = 0; x < SIDE; x++) { const uint32_t n = WEAVE(x, z); gx[n] = (uint8_t)x; gz[n] = (uint8_t)z; s->nx[n] = (int16_t)((int)x * 128 - 1984 + (int)proll(60) - 30); s->nz[n] = (int16_t)((int)z * 128 - 1984 + (int)proll(60) - 30); }
    // Roads: first enough to reach every crossing, then most of the others.
    static struct { uint32_t a, b; } e[SIDE * SIDE * 2]; static uint8_t keep[SIDE * SIDE * 2]; uint32_t ne = 0, b[SIDE * SIDE]; memset(keep, 0, sizeof keep); for (uint32_t n = 0; n < s->nnode; n++) { b[n] = n; const uint32_t x = gx[n], z = gz[n]; if (x + 1 < SIDE) e[ne].a = n, e[ne++].b = WEAVE(x + 1, z); if (z + 1 < SIDE) e[ne].a = n, e[ne++].b = WEAVE(x, z + 1); }
    for (uint32_t i = ne; i-- > 1;) { const uint32_t j = proll(i + 1); typeof(e[0]) t = e[i]; e[i] = e[j]; e[j] = t; }
    for (uint32_t i = 0; i < ne; i++) { const uint32_t p = boss(b, e[i].a), q = boss(b, e[i].b); keep[i] = p != q || proll(100) < 70; b[p] = q; }
    for (uint32_t n = 0; n < s->nnode; n++) { s->first[n] = (uint16_t)s->nlink; for (uint32_t i = 0; i < ne; i++) if (keep[i] && (e[i].a == n || e[i].b == n)) { const uint32_t o = e[i].a == n ? e[i].b : e[i].a, l = s->nlink++; const int dx = s->nx[n] - s->nx[o], dz = s->nz[n] - s->nz[o];
        s->from[l] = (uint16_t)n; s->to[l] = (uint16_t)o; s->len[l] = (uint16_t)(root2((uint32_t)(dx * dx + dz * dz)) * UNIT); const int big = (gx[n] % 8 == 4 && gx[o] % 8 == 4) || (gz[n] % 8 == 4 && gz[o] % 8 == 4); s->limit[l] = (big ? 25 : 13) * FINE / STEP_HZ; } }
    s->first[s->nnode] = (uint16_t)s->nlink;
    static const struct { uint32_t kind, n; } WHAT[6] = {{P_PORT, 8}, {P_MILL, 100}, {P_FARM, 800}, {P_CLOVES, 800}, {P_SHOP, 1200}, {P_HOME, 8000}}; static uint16_t seat[PEOPLE + 65536]; uint32_t seats = 0; static const uint32_t SEATS[6] = {0, 10, 40, 40, 200, 800};
    for (uint32_t k = 0; k < 6; k++) for (uint32_t i = 0; i < WHAT[k].n; i++) { const uint32_t p = s->nplace++, l = WHAT[k].kind == P_PORT ? s->first[i * 4] : proll(s->nlink); s->kind[p] = (uint8_t)WHAT[k].kind; s->plink[p] = (uint16_t)l; s->at[p] = (uint16_t)(UNIT + proll(s->len[l] - 2 * UNIT)); s->till[p] = k ? 6000 : 100000;
        if (WHAT[k].kind == P_FARM) { s->seller[G_FOOD][s->nseller[G_FOOD]++] = (uint16_t)p; s->stock[p][G_FOOD] = 200; } if (WHAT[k].kind == P_CLOVES) s->seller[G_CLOVES][s->nseller[G_CLOVES]++] = (uint16_t)p; if (WHAT[k].kind == P_MILL) s->seller[G_STEEL][s->nseller[G_STEEL]++] = (uint16_t)p, s->stock[p][G_ORE] = 300, s->stock[p][G_COAL] = 200;
        if (WHAT[k].kind == P_PORT) s->seller[G_ORE][s->nseller[G_ORE]++] = (uint16_t)p, s->seller[G_COAL][s->nseller[G_COAL]++] = (uint16_t)p, s->stock[p][G_ORE] = 2000, s->stock[p][G_COAL] = 2000; if (WHAT[k].kind == P_SHOP) s->stock[p][G_FOOD] = 200;
        for (uint32_t j = 0; j < SEATS[WHAT[k].kind] * (PEOPLE / 102400u) && seats < sizeof seat / sizeof *seat; j++) seat[seats++] = (uint16_t)p; }
    for (uint32_t p = 0; p < s->nplace; p++) { const uint32_t n = s->from[s->plink[p]]; int best = 1 << 30; for (uint32_t q = 0; q < s->nplace; q++) if (s->kind[q] == P_SHOP) { const uint32_t m = s->from[s->plink[q]]; const int d = abs(s->nx[n] - s->nx[m]) + abs(s->nz[n] - s->nz[m]); if (d < best) best = d, s->shop[p] = (uint16_t)q; } }
    const uint32_t home0 = s->nplace - 8000; for (uint32_t i = 0; i < PEOPLE; i++) { s->job[i] = i < seats ? seat[i] : NONE; s->food[i] = (uint8_t)(100 + proll(150)); s->mood[i] = 128; s->paid[i] = 80; s->purse[i] = 60;
        // Those without a car live near their work.
        uint32_t h = home0 + proll(8000); if (i >= DRIVERS && s->job[i] != NONE) { int best = 1 << 30; const uint32_t n = s->from[s->plink[s->job[i]]]; for (int t = 0; t < 40; t++) { const uint32_t q = home0 + proll(8000), m = s->from[s->plink[q]]; const int d = abs(s->nx[n] - s->nx[m]) + abs(s->nz[n] - s->nz[m]); if (d < best) best = d, h = q; } } s->home[i] = (uint16_t)h; }
    for (uint32_t i = 0; i < DRIVERS && i < seats; i++) { const uint32_t j = proll(seats < PEOPLE ? seats : PEOPLE); const uint16_t t = s->job[i]; s->job[i] = s->job[j]; s->job[j] = t; }
    s->treasury = 20000000;
}

// One step of the country, 60 a second. The hot loops only find out who got somewhere; what happens then is decided here, for a handful of people at a time.
#include "sim.h"
#include <string.h>

#define PRICE_FOOD 10
#define WAGE 24
static const int32_t PRICE[GOODS] = {9, 7, 3, 3, 20}; // what a buyer pays the seller
static uint32_t mix(uint32_t a, uint64_t b) { a = (a ^ (uint32_t)b) * 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ a >> 13; }

// ---- people ----
static uint32_t route(const Sim *s, uint32_t node, uint32_t dest) { const uint32_t w = s->next[node][dest]; return w == 255 ? NONE : s->first[node] + w; }
static void waits(Sim *s, uint32_t i, uint32_t doing, uint32_t ticks) { s->doing[i] = (uint8_t)doing; s->along[i] = 0; s->pace[i] = 1; s->stop[i] = (uint16_t)ticks; }
static void walks(Sim *s, uint32_t i, uint32_t link, uint32_t along) { // to the goal if it is further down this link, else to the corner
    const uint32_t g = s->goal[i]; s->doing[i] = D_WALK; s->link[i] = (uint16_t)link; s->along[i] = (uint16_t)along; s->pace[i] = (uint8_t)(14 + (mix(i, 7) & 7)); s->stop[i] = s->plink[g] == link && s->at[g] > along ? s->at[g] : s->len[link];
}
static void car_wait(Sim *s, uint32_t c, int32_t steps) { s->pos[c] = 0; s->speed[c] = 0; s->top[c] = 1; s->end[c] = steps; s->clink[c] = NONE; }
static void car_go(Sim *s, uint32_t c, uint32_t doing, uint32_t place) { s->cdoing[c] = (uint8_t)doing; s->cdest[c] = s->from[s->plink[place]]; s->cnext[c] = NONE; s->waited[c] = 0; car_wait(s, c, 1); } // pulls out as soon as there is room
static void heads(Sim *s, uint32_t i, uint32_t place) { // out of the door
    const uint32_t old = s->goal[i], l = s->plink[old]; s->goal[i] = (uint16_t)place; s->trips++;
    if (i < DRIVERS && s->plink[place] != l && s->cdoing[i] == C_PARKED) { s->doing[i] = D_RIDE; s->pace[i] = 0; s->along[i] = 0; s->stop[i] = NONE; s->cnode[i] = s->to[l]; car_go(s, i, C_DRIVE, place); return; }
    walks(s, i, l, s->at[old]);
}
static void corner(Sim *s, uint32_t i, uint32_t node) { const uint32_t g = s->plink[s->goal[i]]; if (node == s->from[g]) { walks(s, i, g, 0); return; } const uint32_t l = route(s, node, s->from[g]); if (l == NONE) waits(s, i, D_STUCK, 75); else walks(s, i, l, 0); }
static void eats(Sim *s, uint32_t i, uint32_t p) {
    if (s->stock[p][G_FOOD] > s->promised[p][G_FOOD] && s->purse[i] >= PRICE_FOOD) { s->stock[p][G_FOOD]--; s->used[G_FOOD]++; s->purse[i] -= PRICE_FOOD; s->till[p] += PRICE_FOOD; s->food[i] = (uint8_t)(s->food[i] > 128 ? 255 : s->food[i] + 127); s->meals++; } else s->hungry++;
}
static void onward(Sim *s, uint32_t i) { // done with this place, what next?
    const uint32_t p = s->goal[i], now = s->doing[i];
    if (now == D_WORK) { s->here[p]--; s->shifts++; const int ok = s->till[p] >= WAGE; if (ok) s->till[p] -= WAGE, s->purse[i] += WAGE; else s->unpaid++; s->paid[i] = ok ? 80 : 0; s->due[i] = 0; }
    if (now == D_HOME) s->due[i] = s->job[i] != NONE;
    if (now != D_SHOP && s->food[i] < 128 && s->purse[i] >= PRICE_FOOD) { heads(s, i, s->shop[p]); return; }
    heads(s, i, s->due[i] ? s->job[i] : s->home[i]);
}
static void someone(Sim *s, uint32_t i) {
    const uint32_t r = mix(i, s->step), p = s->goal[i];
    switch (s->doing[i]) {
    case D_WALK: if (s->link[i] != s->plink[p] || s->stop[i] != s->at[p]) { corner(s, i, s->to[s->link[i]]); return; }
        if (p == s->home[i]) waits(s, i, D_HOME, 2400 + r % 1200); else if (p == s->job[i] && s->due[i]) { s->here[p]++; waits(s, i, D_WORK, 2700 + r % 600); } else { eats(s, i, p); waits(s, i, D_SHOP, 60 + r % 120); } return;
    case D_STUCK: corner(s, i, s->to[s->link[i]]); return;
    case D_RIDE: return;
    default: onward(s, i); }
}

// ---- vehicles ----
static void car_leave(Sim *s, uint32_t c) { const uint32_t l = s->clink[c]; if (l == NONE) return; const int32_t b = s->behind[c]; if (b >= 0) s->ahead[b] = -1; if (s->last[l] == (int32_t)c) s->last[l] = -1; s->count[l]--; s->clink[c] = NONE; s->ahead[c] = s->behind[c] = -1; }
static void car_enter(Sim *s, uint32_t c, uint32_t l) {
    const int32_t a = s->last[l]; s->ahead[c] = a; s->behind[c] = -1; if (a >= 0) s->behind[a] = (int32_t)c; s->last[l] = (int32_t)c; s->count[l]++; s->clink[c] = (uint16_t)l; s->cnode[c] = s->to[l]; s->pos[c] = 0; s->end[c] = s->len[l] * (FINE / UNIT); s->top[c] = s->limit[l]; s->waited[c] = 0;
    s->cnext[c] = s->to[l] == s->cdest[c] ? NONE : (uint16_t)route(s, s->to[l], s->cdest[c]);
}
static void arrived(Sim *s, uint32_t c) {
    const uint32_t a = s->cfrom[c], b = s->cto[c], g = s->good[c]; const int32_t n = s->order[c];
    if (s->cdoing[c] == C_DRIVE) { s->cdoing[c] = C_PARKED; car_wait(s, c, INT32_MAX); s->top[c] = 0; walks(s, c, s->plink[s->goal[c]], 0); return; } // the last few metres on foot
    if (s->cdoing[c] == C_FETCH) { s->cdoing[c] = C_LOAD; car_wait(s, c, 240); return; }
    if (s->cdoing[c] == C_LOAD) { s->stock[a][g] -= n; s->promised[a][g] -= n; s->cargo[c] = n; car_go(s, c, C_BRING, b); return; }
    if (s->cdoing[c] == C_BRING) { s->cdoing[c] = C_UNLOAD; car_wait(s, c, 240); return; }
    s->stock[b][g] += n; s->coming[b][g] -= n; s->cargo[c] = 0; const int32_t bill = n * PRICE[g], pay = s->till[b] < bill ? s->till[b] : bill; s->till[b] -= pay; s->till[a] += pay; s->loads++;
    s->cdoing[c] = C_PARKED; car_wait(s, c, INT32_MAX); s->top[c] = 0; s->idle[s->nidle++] = c;
}
static void some_car(Sim *s, uint32_t c) { // at a crossing, or done waiting
    const uint32_t node = s->cnode[c]; if (s->cdoing[c] == C_LOAD || s->cdoing[c] == C_UNLOAD) { arrived(s, c); return; }
    if (node == s->cdest[c]) { car_leave(s, c); arrived(s, c); return; }
    uint32_t n = s->cnext[c]; if (n == NONE || s->shut[n] || s->waited[c]) n = route(s, node, s->cdest[c]);
    const int32_t l = n == NONE ? -1 : s->last[n]; s->cnext[c] = (uint16_t)n;
    if (n == NONE || (l >= 0 && s->pos[l] < CAR_LEN && s->waited[c] < PATIENCE)) { s->pos[c] = s->end[c]; s->speed[c] = 0; if (s->waited[c] < NONE) s->waited[c]++; return; }
    car_leave(s, c); car_enter(s, c, n);
}
static void gaps(Sim *s) { // how far everyone can go before hitting something, from where they all are now
    for (uint32_t c = 0; c < CARS; c++) { int32_t g = 100 * FINE; if (s->clink[c] != NONE) { const int32_t a = s->ahead[c]; if (a >= 0) g = s->pos[a] - s->pos[c] - CAR_LEN; else if (s->cnext[c] != NONE) { const int32_t l = s->last[s->cnext[c]]; if (l >= 0) g = s->end[c] - s->pos[c] + s->pos[l] + FINE; } } s->gap[c] = g; } // the first one creeps up to the crossing
}

// ---- places ----
static void order(Sim *s, uint32_t p, uint32_t g, int32_t full) { // asks for a load when there is room for one
    if (!s->nidle || !s->nseller[g] || s->stock[p][g] + s->coming[p][g] + LOAD > full || s->till[p] < LOAD * PRICE[g]) return;
    const uint32_t me = s->from[s->plink[p]]; int64_t best = INT64_MIN; uint32_t from = NONE; int32_t load = 0;
    for (uint32_t k = 0; k < 8; k++) { const uint32_t q = s->seller[g][s->turn[g]++ % s->nseller[g]], n = s->from[s->plink[q]]; int32_t have = s->stock[q][g] - s->promised[q][g]; if (have > LOAD) have = LOAD; if (have < LOAD / 2 || q == p) continue; // never crumbs
        const int64_t dx = s->nx[n] - s->nx[me], dz = s->nz[n] - s->nz[me], score = have * 20 - (dx < 0 ? -dx : dx) - (dz < 0 ? -dz : dz); if (score > best) best = score, from = q, load = have; }
    if (from == NONE) return;
    const uint32_t c = s->idle[--s->nidle]; s->promised[from][g] += load; s->coming[p][g] += load; s->order[c] = load; s->good[c] = (uint8_t)g; s->cfrom[c] = (uint16_t)from; s->cto[c] = (uint16_t)p; car_go(s, c, C_FETCH, from);
}
static int32_t labour(Sim *s, uint32_t p, int32_t rate) { s->work[p] += s->here[p] * rate; const int32_t n = s->work[p] >> 8; s->work[p] &= 255; return n; }
static void grow(Sim *s, uint32_t p, uint32_t g, int32_t n, int32_t full) { if (n > full - s->stock[p][g]) n = full - s->stock[p][g]; if (n > 0) s->stock[p][g] += n, s->made[g] += n; }
static void some_place(Sim *s, uint32_t p) {
    switch (s->kind[p]) {
    case P_HOME: return;
    case P_SHOP: order(s, p, G_FOOD, 400); break;
    case P_CLOVES: grow(s, p, G_CLOVES, labour(s, p, 3), 400); break;
    case P_FARM: grow(s, p, G_FOOD, labour(s, p, 8), 400); break;
    case P_MILL: { int32_t n = labour(s, p, 2); if (n > s->stock[p][G_ORE] / 2) n = s->stock[p][G_ORE] / 2; if (n > s->stock[p][G_COAL]) n = s->stock[p][G_COAL]; if (n > 600 - s->stock[p][G_STEEL]) n = 600 - s->stock[p][G_STEEL]; if (n > 0) { s->stock[p][G_ORE] -= 2 * n; s->stock[p][G_COAL] -= n; s->used[G_ORE] += 2 * n; s->used[G_COAL] += n; s->stock[p][G_STEEL] += n; s->made[G_STEEL] += n; }
        order(s, p, G_ORE, 600); order(s, p, G_COAL, 400); } break;
    case P_PORT: for (uint32_t k = 0; k < 4; k++) order(s, p, k & 1 ? G_STEEL : G_CLOVES, 4000);
        for (uint32_t g = 0; g < GOODS; g++) { int32_t n = s->stock[p][g]; if (g == G_CLOVES || g == G_STEEL) { if (n > 60) n = 60; s->stock[p][g] -= n; s->used[g] += n; s->abroad -= n * (PRICE[g] + 2); s->till[p] += n * (PRICE[g] + 2); } // sold to a ship
            else if (g != G_FOOD && n < 3000 && s->till[p] >= 60 * (PRICE[g] - 1)) { s->stock[p][g] += 60; s->made[g] += 60; s->till[p] -= 60 * (PRICE[g] - 1); s->abroad += 60 * (PRICE[g] - 1); } } break; }
    // The pretend country has no real taxes yet: the treasury takes from the rich and keeps the poor going, so that everything stays busy.
    const int32_t t = s->till[p], big = s->kind[p] == P_PORT ? 200000 : 12000; if (t > big) s->till[p] -= (t - big) / 4, s->treasury += (t - big) / 4; else if (t < big / 4 && s->treasury > big / 4) s->till[p] += big / 4, s->treasury -= big / 4;
}

// ---- finding the way ----
void sim_costs(Sim *s) { for (uint32_t l = 0; l < s->nlink; l++) { const uint32_t c = (uint32_t)(((int64_t)s->len[l] * (FINE / UNIT) * 4 / s->limit[l]) >> 5) + 2 + (uint32_t)s->count[l] * 2; s->cost[l] = s->shut[l] ? FAR_OFF : (uint16_t)c; } } // eighths of a second, and a little more for every car in the way
void sim_plan(Sim *s, const Hot *h, uint32_t lane) {
    _Alignas(64) uint16_t dist[NODES][LANES]; uint16_t *order = s->outward[lane / LANES]; const uint32_t n = s->nnode; memset(dist, 255, n * sizeof *dist); for (uint32_t k = 0; k < LANES && lane + k < n; k++) dist[lane + k][k] = 0;
    uint32_t rounds = 1; while (h->sweep(dist, order, s->first, s->to, s->cost, n)) rounds++;
    h->pick(&s->next[0][lane], (const uint16_t (*)[LANES])dist, s->first, s->to, s->cost, n); for (uint32_t k = 0; k < LANES && lane + k < n; k++) s->next[lane + k][lane + k] = 255; // already there
    s->rounds += rounds; s->plans++;
    if (rounds > 4) { // the order has gone stale: sort the crossings again by how far they are now. In two passes, one byte at a time
        uint16_t half[NODES], far[NODES]; for (uint32_t i = 0; i < n; i++) { uint16_t m = 0; for (uint32_t k = 0; k < LANES; k++) if (dist[i][k] > m) m = dist[i][k]; far[i] = m; }
        for (int shift = 0; shift < 16; shift += 8) { uint16_t *a = shift ? half : order, *b = shift ? order : half; uint32_t at[257] = {0}; for (uint32_t i = 0; i < n; i++) at[(far[i] >> shift & 255) + 1]++; for (int i = 0; i < 256; i++) at[i + 1] += at[i]; for (uint32_t i = 0; i < n; i++) b[at[far[a[i]] >> shift & 255]++] = a[i]; } }
}

// ---- the step ----
void sim_step(Sim *s, const Hot *h, uint64_t (*clock)(void), uint64_t spent[TIMES]) {
    uint32_t out[PEOPLE / MOVE_PARTS > CARS ? PEOPLE / MOVE_PARTS : CARS]; uint64_t t = clock ? clock() : 0;
    #define LAP(k) if (clock) { const uint64_t now = clock(); spent[k] += now - t; t = now; }
    { const uint32_t n = PEOPLE / MOVE_PARTS, o = (uint32_t)(s->step % MOVE_PARTS) * n, k = h->move(s->along + o, s->stop + o, s->pace + o, n, out); LAP(T_MOVE) for (uint32_t i = 0; i < k; i++) someone(s, o + out[i]); LAP(T_PEOPLE) }
    { const uint32_t n = PEOPLE / FEEL_PARTS, o = (uint32_t)(s->step % FEEL_PARTS) * n; h->feel(s->food + o, s->mood + o, s->paid + o, n); LAP(T_FEEL) }
    gaps(s); LAP(T_GAPS)
    { const uint32_t k = h->drive(s->pos, s->speed, s->top, s->gap, s->end, CARS, out); LAP(T_DRIVE) for (uint32_t i = 0; i < k; i++) some_car(s, out[i]); LAP(T_CARS) }
    for (uint32_t p = (uint32_t)(s->step % PLACE_PARTS); p < s->nplace; p += PLACE_PARTS) some_place(s, p);
    LAP(T_PLACES)
    { const uint32_t b = (uint32_t)(s->step % (NODES / LANES)); if (!b) sim_costs(s); if (b * LANES < s->nnode) sim_plan(s, h, b * LANES); LAP(T_PLAN) }
    s->step++;
}
void sim_begin(Sim *s, const Hot *h) {
    for (uint32_t l = 0; l < s->nlink; l++) s->last[l] = -1, s->count[l] = 0;
    for (uint32_t c = 0; c < CARS; c++) { s->ahead[c] = s->behind[c] = -1; s->cdoing[c] = C_PARKED; car_wait(s, c, INT32_MAX); s->top[c] = 0; if (c >= DRIVERS) s->idle[s->nidle++] = c, s->cnode[c] = s->from[s->plink[mix(c, 11) % s->nplace]]; } // trucks start all over the country, not in one endless queue
    for (uint32_t i = 0; i < PEOPLE; i++) { s->goal[i] = s->home[i]; s->link[i] = s->plink[s->home[i]]; waits(s, i, D_HOME, 1 + mix(i, 3) % 7500); } // they don't all get up at once
    for (uint32_t b = 0; b < NODES / LANES; b++) for (uint32_t n = 0; n < s->nnode; n++) s->outward[b][n] = (uint16_t)n;
    sim_costs(s); for (uint32_t b = 0; b < s->nnode; b += LANES) sim_plan(s, h, b);
}
void sim_siren(Sim *s) {
    for (uint32_t i = 0; i < PEOPLE; i++) { s->due[i] = 0; s->food[i] = 255; if (s->doing[i] == D_WALK) { if (s->goal[i] != s->home[i]) { s->goal[i] = s->home[i]; walks(s, i, s->link[i], s->along[i]); } } else if (s->doing[i] == D_WORK || s->doing[i] == D_SHOP) s->stop[i] = s->along[i]; }
}

// ---- the books ----
int64_t sim_money(const Sim *s) { int64_t m = s->treasury + s->abroad; for (uint32_t i = 0; i < PEOPLE; i++) m += s->purse[i]; for (uint32_t p = 0; p < s->nplace; p++) m += s->till[p]; return m; }
int64_t sim_goods(const Sim *s, int g) { int64_t n = 0; for (uint32_t p = 0; p < s->nplace; p++) n += s->stock[p][g]; for (uint32_t c = DRIVERS; c < CARS; c++) if (s->good[c] == g) n += s->cargo[c]; return n; }

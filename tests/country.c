// Checks the simulation: every version of the hot loops gives the same answer, nothing is created or lost, routes are right, traffic never locks up. One part per run: loops, routes, books, siren, bombs, same.
#include "pretend.h"
#include <stdarg.h>
#include <stdio.h>
static Sim *s, *r; static int fails; static const char *part;
static void check(int ok, const char *how, ...) __attribute__((format(printf, 2, 3)));
static void check(int ok, const char *how, ...) { if (ok || ++fails > 25) return; printf("FAIL country %s: ", part); va_list v; va_start(v, how); vprintf(how, v); va_end(v); printf("\n"); }
enum { ALLS = 4 }; static const Hot *const ALL[ALLS] = {&HOT_TUNED, &HOT_NEON, &HOT_ASM, &HOT_BEST};
static void begin(uint32_t seed) { pretend(s, seed); sim_begin(s, &HOT_BEST); }

static void loops(void) { // random numbers, with the nasty ones in between
    enum { N = 6400 }; static uint16_t a[N], b[N], st[N]; static uint8_t p[N], f[N], f2[N], m[N], m2[N], pd[N]; static int32_t po[N], p2[N], sp[N], s2[N], tp[N], gp[N], en[N]; static uint32_t o1[N], o2[N]; pdice = 77;
    for (int t = 0; t < 60; t++) for (int h = 0; h < ALLS; h++) { const uint32_t often = t % 4 == 0 ? 1 : t % 4 == 1 ? 1000 : 60;
        for (uint32_t i = 0; i < N; i++) { p[i] = (uint8_t)proll(256); st[i] = (uint16_t)proll(65001); a[i] = b[i] = proll(often) ? (uint16_t)proll(st[i] + 1u) : (uint16_t)(st[i] - (st[i] > p[i] ? p[i] : 0)); if (proll(9) == 0) p[i] = 0, st[i] = 65535, a[i] = b[i] = (uint16_t)proll(65536); f[i] = f2[i] = (uint8_t)proll(4) * 85; m[i] = m2[i] = (uint8_t)proll(256); pd[i] = proll(2) ? 80 : 0;
            sp[i] = s2[i] = (int32_t)proll(30000); tp[i] = (int32_t)proll(30000); gp[i] = (int32_t)proll(1 << 22) - (1 << 20); en[i] = proll(5) ? (int32_t)proll(1 << 26) : INT32_MAX; po[i] = p2[i] = proll(often) ? (int32_t)proll((en[i] >> 1) + 1u) : (en[i] < INT32_MAX ? en[i] : 0); }
        uint32_t x = HOT_C.move(a, st, p, N, o1), y = ALL[h]->move(b, st, p, N, o2); check(x == y && !memcmp(a, b, sizeof a) && !memcmp(o1, o2, x * 4), "move, %s: %u and %u got there", ALL[h]->name, x, y);
        HOT_C.feel(f, m, pd, N); ALL[h]->feel(f2, m2, pd, N); check(!memcmp(f, f2, N) && !memcmp(m, m2, N), "feel, %s", ALL[h]->name);
        x = HOT_C.drive(po, sp, tp, gp, en, N, o1); y = ALL[h]->drive(p2, s2, tp, gp, en, N, o2); check(x == y && !memcmp(po, p2, sizeof po) && !memcmp(sp, s2, sizeof sp) && !memcmp(o1, o2, x * 4), "drive, %s: %u and %u got there", ALL[h]->name, x, y); }
    static uint8_t F[65536], G[65536], A[65536], B[65536], P[65536]; for (int h = 0; h < ALLS; h++) for (int pay = 0; pay <= 80; pay++) { for (uint32_t i = 0; i < 65536; i++) F[i] = G[i] = (uint8_t)i, A[i] = B[i] = (uint8_t)(i >> 8), P[i] = (uint8_t)pay; HOT_C.feel(F, A, P, 65536); ALL[h]->feel(G, B, P, 65536); check(!memcmp(F, G, 65536) && !memcmp(A, B, 65536), "feel, %s: every hunger and mood there is, paid %d", ALL[h]->name, pay); }
    // Road maps with 0 to 7 roads at a crossing, ties, bombed roads, places nobody can reach, and distances up to the very limit
    enum { M = 300 }; static _Alignas(64) uint16_t d1[NODES][LANES], d2[NODES][LANES]; static uint16_t order[NODES], first[NODES + 1], to[LINKS + 4], cost[LINKS + 4]; static uint8_t n1[NODES * NODES], n2[NODES * NODES];
    for (int t = 0; t < 40; t++) { const uint32_t dear = t % 3 == 0 ? 3 : t % 3 == 1 ? 900 : 30000, most = t % 2 ? 5 : 8; uint32_t l = 0; for (uint32_t n = 0; n < M; n++) { first[n] = (uint16_t)l; order[n] = (uint16_t)n; for (uint32_t k = proll(most); k--; l++) to[l] = (uint16_t)proll(M), cost[l] = proll(12) ? (uint16_t)(1 + proll(dear)) : FAR_OFF; } first[M] = (uint16_t)l; for (uint32_t k = l; k < l + 4; k++) to[k] = 0, cost[k] = 0;
        for (uint32_t i = M; i-- > 1;) { const uint32_t j = proll(i + 1); const uint16_t x = order[i]; order[i] = order[j]; order[j] = x; }
        for (int h = 0; h < ALLS; h++) { memset(d1, 255, sizeof d1); for (uint32_t k = 0; k < LANES; k++) d1[100 + k][k] = 0; memcpy(d2, d1, sizeof d2); uint32_t more = 1, pass = 0; while (more) { more = HOT_C.sweep(d1, order, first, to, cost, M); const uint32_t also = ALL[h]->sweep(d2, order, first, to, cost, M); pass++; check(!more == !also && !memcmp(d1, d2, sizeof d1), "sweep, %s: another answer in pass %u", ALL[h]->name, pass); }
            memset(n1, 7, sizeof n1); memset(n2, 7, sizeof n2); HOT_C.pick(n1, (const uint16_t (*)[LANES])d1, first, to, cost, M); ALL[h]->pick(n2, (const uint16_t (*)[LANES])d1, first, to, cost, M); for (uint32_t k = 0; k < LANES; k++) n1[(100 + k) * NODES + k] = n2[(100 + k) * NODES + k] = 255; check(!memcmp(n1, n2, sizeof n1), "pick, %s", ALL[h]->name); } }
}

// The textbook way to find the shortest way, one destination at a time.
static void textbook(uint32_t dest, uint32_t d[NODES]) {
    static uint8_t done[NODES]; memset(done, 0, sizeof done); for (uint32_t n = 0; n < s->nnode; n++) d[n] = FAR_OFF; d[dest] = 0; static uint16_t in[NODES + 1], by[LINKS]; memset(in, 0, sizeof in); // roads by where they end
    for (uint32_t l = 0; l < s->nlink; l++) in[s->to[l] + 1]++; for (uint32_t n = 0; n < s->nnode; n++) in[n + 1] += in[n]; uint16_t at[NODES]; memcpy(at, in, sizeof at); for (uint32_t l = 0; l < s->nlink; l++) by[at[s->to[l]]++] = (uint16_t)l;
    for (;;) { uint32_t b = NONE, w = FAR_OFF; for (uint32_t n = 0; n < s->nnode; n++) if (!done[n] && d[n] < w) w = d[n], b = n; if (b == NONE) return; done[b] = 1; for (uint32_t k = in[b]; k < in[b + 1]; k++) { const uint32_t l = by[k], c = w + s->cost[l]; if (s->cost[l] != FAR_OFF && c < d[s->from[l]]) d[s->from[l]] = c; } }
}
static void routes_right(const char *when) {
    uint32_t none = 0; for (uint32_t dest = 0; dest < s->nnode; dest += 7) { uint32_t d[NODES]; textbook(dest, d); for (uint32_t n = 0; n < s->nnode; n++) { if (n == dest) continue; const uint32_t w = s->next[n][dest]; if (d[n] == FAR_OFF) { none++; check(w == 255, "%s: a way from %u to %u, but there is none", when, n, dest); continue; }
            const uint32_t l = s->first[n] + w; check(w != 255 && l < s->first[n + 1] && s->cost[l] != FAR_OFF && d[s->to[l]] + s->cost[l] == d[n], "%s: the way from %u to %u is not the shortest", when, n, dest); } }
    printf("routes %s: right, %u pairs without a way\n", when, none);
}
static void routes(void) {
    for (int h = 0; h <= ALLS; h++) for (uint32_t seed = 1; seed < 3; seed++) { pretend(s, seed); sim_begin(s, h ? ALL[h - 1] : &HOT_C); if (h == 0 && seed == 1) memcpy(r, s, sizeof *r); if (seed == 1) check(!memcmp(r->next, s->next, sizeof s->next), "%s plans other routes than C", h ? ALL[h - 1]->name : "C"); }
    begin(1); routes_right("on a quiet day"); for (int i = 0; i < 3000; i++) sim_step(s, &HOT_BEST, 0, 0); sim_costs(s); for (uint32_t b = 0; b < s->nnode; b += LANES) sim_plan(s, &HOT_BEST, b); routes_right("in traffic");
    pdice = 9; for (int i = 0; i < 1400; i++) s->shut[proll(s->nlink)] = 1; sim_costs(s); for (uint32_t b = 0; b < s->nnode; b += LANES) sim_plan(s, &HOT_BEST, b); routes_right("with a third of the roads gone");
    for (int i = 0; i < 1500; i++) sim_step(s, &HOT_BEST, 0, 0); // people without a way wait, nobody falls off the map
}

static void whole(const char *when, int64_t money, const int64_t *goods) { // is everything where it should be?
    check(sim_money(s) == money, "%s: %lld in money appeared", when, (long long)(sim_money(s) - money)); for (int g = 0; g < GOODS; g++) check(sim_goods(s, g) == goods[g] + s->made[g] - s->used[g], "%s: %lld of good %d appeared", when, (long long)(sim_goods(s, g) - goods[g] - s->made[g] + s->used[g]), g);
    static int32_t here[PLACES], coming[PLACES][GOODS], promised[PLACES][GOODS]; memset(here, 0, sizeof here); memset(coming, 0, sizeof coming); memset(promised, 0, sizeof promised);
    for (uint32_t i = 0; i < PEOPLE; i++) { here[s->goal[i]] += s->doing[i] == D_WORK; check(s->purse[i] >= 0, "%s: somebody owes %d", when, s->purse[i]); check(s->along[i] <= s->stop[i] && (s->doing[i] != D_WALK || s->stop[i] <= s->len[s->link[i]]), "%s: somebody walked past the corner", when); check((s->doing[i] == D_RIDE) == (i < DRIVERS && s->cdoing[i] == C_DRIVE), "%s: a car without its driver", when); }
    uint32_t idle = 0; for (uint32_t c = 0; c < CARS; c++) { const int busy = c >= DRIVERS && s->cdoing[c] != C_PARKED; idle += c >= DRIVERS && !busy; if (busy) { coming[s->cto[c]][s->good[c]] += s->order[c]; if (s->cdoing[c] <= C_LOAD) promised[s->cfrom[c]][s->good[c]] += s->order[c]; }
        const int32_t a = s->ahead[c]; if (a >= 0) check(s->behind[a] == (int32_t)c && s->clink[a] == s->clink[c] && s->pos[a] >= s->pos[c], "%s: a queue is out of order", when); if (a >= 0 && s->pos[c] > 0) check(s->pos[a] - s->pos[c] >= CAR_LEN, "%s: two cars in one place, %.1f m apart", when, (double)(s->pos[a] - s->pos[c]) / FINE); }
    check(idle == s->nidle, "%s: %u trucks idle, %u on the list", when, idle, s->nidle);
    for (uint32_t p = 0; p < s->nplace; p++) { check(here[p] == s->here[p], "%s: %d at work, %d counted", when, here[p], s->here[p]); check(s->till[p] >= 0, "%s: a place owes %d", when, s->till[p]); for (int g = 0; g < GOODS; g++) { check(s->stock[p][g] >= s->promised[p][g] && s->promised[p][g] >= 0, "%s: more promised than there is", when); check(coming[p][g] == s->coming[p][g] && promised[p][g] == s->promised[p][g], "%s: the order book is wrong", when); } }
}
static void books(void) { // one hour
    begin(3); int64_t goods[GOODS]; for (int g = 0; g < GOODS; g++) goods[g] = sim_goods(s, g); const int64_t money = sim_money(s); int64_t loads = 0, trips = 0;
    for (int k = 0; k < 6; k++) { for (int i = 0; i < 12000; i++) { sim_step(s, &HOT_BEST, 0, 0); if (i % 3000 == 1234) whole("on the way", money, goods); } uint32_t stuck = 0; for (uint32_t c = 0; c < CARS; c++) stuck += s->waited[c] > PATIENCE; uint64_t mood = 0, food = 0; for (uint32_t i = 0; i < PEOPLE; i++) mood += s->mood[i], food += s->food[i];
        printf("minute %2d: %lld trips, %lld loads, %lld meals, %lld times nothing to eat, %lld shifts (%lld unpaid), %u trucks idle, %u cars waiting long, food %llu, mood %llu, steel %lld, exports %lld\n", (k + 1) * 200 / 60, (long long)(s->trips - trips), (long long)(s->loads - loads), (long long)s->meals, (long long)s->hungry, (long long)s->shifts, (long long)s->unpaid, s->nidle, stuck, (unsigned long long)(food / PEOPLE), (unsigned long long)(mood / PEOPLE), (long long)s->made[G_STEEL], (long long)(s->used[G_CLOVES] + s->used[G_STEEL]));
        check(s->trips - trips > 20000, "people stopped going anywhere"); check(s->loads - loads > 100, "the trucks stopped"); trips = s->trips; loads = s->loads; }
}
static void sirens(void) { begin(2); for (int i = 0; i < 9000; i++) sim_step(s, &HOT_BEST, 0, 0); sim_siren(s); for (uint32_t i = 0; i < PEOPLE; i++) s->job[i] = NONE; int t = 0; uint32_t out = 1; for (; t < 90000 && out; t++) { sim_step(s, &HOT_BEST, 0, 0); if (t % 600 == 0) { out = 0; for (uint32_t i = 0; i < PEOPLE; i++) out += s->doing[i] != D_HOME && s->food[i] >= 128; if (out < PEOPLE / 200) break; } } printf("siren: after %d seconds %u are still out\n", t / STEP_HZ, out); check(out < PEOPLE / 200, "%u people never got home", out); }
static void bombs(void) {
    begin(4); for (int i = 0; i < 6000; i++) sim_step(s, &HOT_BEST, 0, 0); for (uint32_t l = 0; l < s->nlink; l++) if (l % 9 == 0) s->shut[l] = 1; for (int i = 0; i < 70; i++) sim_step(s, &HOT_BEST, 0, 0); // a little over a second later everyone knows
    static uint16_t was[CARS]; int64_t loads = s->loads, trips = s->trips; for (int i = 0; i < 9000; i++) { memcpy(was, s->clink, sizeof was); sim_step(s, &HOT_BEST, 0, 0); for (uint32_t c = 0; c < CARS; c++) if (s->clink[c] != was[c] && s->clink[c] != NONE) check(!s->shut[s->clink[c]], "a car drove onto a bombed road"); }
    printf("bombs: %lld loads and %lld trips in the 150 seconds after\n", (long long)(s->loads - loads), (long long)(s->trips - trips)); check(s->loads - loads > 200 && s->trips - trips > 5000, "the country stopped");
}
static void same(int steps) { // the whole country, twice: every single number must be equal
    for (int h = 0; h < ALLS; h++) { begin(5); memcpy(r, s, sizeof *r); if (h == 1) sim_siren(s), sim_siren(r); for (int i = 0; i < steps; i++) { sim_step(r, &HOT_C, 0, 0); sim_step(s, ALL[h], 0, 0); if (i % 100 == 99 && memcmp(s, r, sizeof *s)) { check(0, "%s and C differ after %d steps", ALL[h]->name, i + 1); break; } } }
    printf("same: simple C, tuned C, NEON and assembly agree on every number after %d steps\n", steps);
}
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0); part = argc > 1 ? argv[1] : ""; s = malloc(sizeof *s); r = malloc(sizeof *r);
    if (!strcmp(part, "loops")) loops(); else if (!strcmp(part, "routes")) routes(); else if (!strcmp(part, "books")) books(); else if (!strcmp(part, "siren")) sirens(); else if (!strcmp(part, "bombs")) bombs(); else if (!strcmp(part, "same")) same(argc > 2 ? atoi(argv[2]) : 3000); else { printf("which part?\n"); return 2; }
    printf("country %s: %d checks failed\n", part, fails); return fails != 0;
}

// A pretend world for judging the 15 items and the price rules before they go into the game. Not game code: it uses doubles and one market per country.
// Ten countries (or more) make, eat, wear out, trade and fight for 30 years; country 0 is Zanzibar: poor, no iron, copper or oil, little farmland, a rich sea.
//   clang -O2 -o build/world tools/world.c -lm && ./build/world          100 random worlds and a report on every item
//   ./build/world 40 9000                                                40 other worlds, starting at number 9000
//   OLD=1 StateCraft's price rule    PEACE=1 no wars    WARS=2 two wars at once    NOTRADE=1    DUMP=1 four months of everything appears in year 12
//   CUT=4 LOSS=.4 the world loses 40% of item 4 (fuel) in year 14 (LOSS=1, the default: all of it)    PATH1=1 one world's prices in Zanzibar, year by year
// The rules can be switched off one by one to see what each is for: RESTOCK=0 price from old costs, FIND=0 no prospecting, RIVALS=0 nobody undercuts,
// QUEUE=0 a full order book does not raise prices, FIRST=0 fresh food gets no workers first, BACK=1.02 slow recovery from a shortage of workers.
// About the world: SPREAD=0 raw materials may sit in two countries, EVEN=0 a start out of balance, MIG=0 nobody moves for work. More countries: clang -DN=20 (and WARS=2).
// The game's own 48 countries (src/countries.h): clang -O2 -DREAL, then WARS=4. FLAT=.5 softens the real gaps in what is in the ground (1: exactly real). EACH=1 a line for each country.
// TOP=99 means no ceiling on a shortage price (e to the 99th); the report's "bad" is the worst 1 in 20.
#include <dispatch/dispatch.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { FISH, CAN, WHEAT, BREAD, FUEL, CEMENT, COTTON, CLOTHES, ORE, COPPER, STEEL, MACH, AMMO, CARS, ELEC, G, YEARS = 30, DAYS = YEARS * 365, FROM = 8 * 365, LAG = 20, PIPE = 420 };
#ifdef REAL // the 48 countries of the game, instead of random ones
#include "../src/countries.h"
#define N COUNTRIES
#endif
#ifndef N
#define N 10 // countries: -DN=20 for more
#endif
enum { PEOPLE, FACTORY, BUILD, STATE, ABROAD, B };
static const char *NAME[G] = {"raw fish", "canned fish", "wheat", "bread", "fuel", "cement", "cotton", "clothes", "iron ore", "copper", "steel", "machines", "ammunition", "cars", "electronics"};
static const char *BUYER[B] = {"people", "factory", "build", "state", "abroad"};
static const double RECIPE[G][G] = {[FISH][FUEL] = .1, [CAN][FISH] = 1.2, [WHEAT][FUEL] = .05, [BREAD][WHEAT] = 1, [CEMENT][FUEL] = .3, [COTTON][FUEL] = .05, [CLOTHES][COTTON] = 1, [ORE][FUEL] = .1, [COPPER][FUEL] = .1,
    [STEEL][ORE] = 2, [STEEL][FUEL] = 1, [MACH][STEEL] = 2, [MACH][COPPER] = 1, [AMMO][STEEL] = .5, [AMMO][COPPER] = .5, [CARS][STEEL] = 2, [CARS][MACH] = 1, [ELEC][COPPER] = 2};
static const double WORK[G] = {1, .4, .8, .4, .5, .6, 1, 3, .4, .8, 1, 4, 1.5, 5, 8};              // days of work in one unit
static const double SKILL[G] = {[STEEL] = .3, [MACH] = .5, [AMMO] = .3, [CARS] = .7, [ELEC] = 1};  // how much a poor country struggles with it
static const double SHELF[G] = {8, 60, 60, 6, 45, 45, 60, 60, 45, 45, 45, 45, 60, 45, 45};         // days of sales an owner likes to have
static const double KEEP[G] = {3, .3, .5, 5, .4, .5, .4, .4, .35, .3, .3, .35, .35, .4, .5};       // what keeping it for a year costs, as a share of its price
static const double ROT[G] = {[FISH] = .15, [BREAD] = .25, [WHEAT] = .0004};                       // lost each day, of what lies there too long (wheat: of all)
static const double FREIGHT[G] = {-1, .08, .1, -1, .1, .3, .08, .06, .15, .07, .08, .04, .05, .05, .02}; // -1: cannot be shipped
static const int DAYS_TO_BUILD[G] = {60, 90, 60, 60, 240, 150, 60, 120, 240, 240, 270, 240, 180, 270, 270};
static const double KIT[G] = {[CEMENT] = .3, [STEEL] = .3, [MACH] = .4}; // what a factory is built from, by value
static const double ARMY[G] = {[CAN] = .08, [CLOTHES] = .07, [FUEL] = .15, [AMMO] = .2, [STEEL] = .15, [MACH] = .1, [CARS] = .1, [ELEC] = .15}, WORKS[G] = {[CEMENT] = .45, [STEEL] = .3, [MACH] = .1, [FUEL] = .1, [ELEC] = .05};
static const double WEAR = .08 / 365, MARGIN = 1.15, TAX = .2;
static double TIGHT = .002, BOOK = 1, CUTS = 0, BOMB = .12, SEA = 2, ARMS = .55, FALL = .01, GROW = .05, SPARE = .75, TOP = 99, DEAL = 180, PICK = 3, EAGER = .1, HURRY = 26, SITE = 90, REFILL = .25, YEARLY = 1, RESTOCK = 1, BACK = 1.2, YIELD = .015, FIND = .04, RIVALS = 1, LOSS = 1, SPREAD = .5, EVEN = 1, MIG = .05, QUEUE = 1, FIRST = 1, FLAT = .5; static int WARS = 1; static int OLD, PEACE, NOTRADE, DUMP, CUT = -1, PATH, EACH;

typedef struct { double infl, worst[G], turns[G], idle[G], empty[G], who[G][B], traded[G], makers[G], unmet[G], hungry, hungry0, jobs, jobs0, grow, grow0, rank0, rank1, coin, crate, peak[G], after[G], exp0[G], imp0[G]; } Out;
static double cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static double rnd(uint64_t *s) { *s ^= *s << 13; *s ^= *s >> 7; *s ^= *s << 17; return (double)(*s >> 11) / 9007199254740992.0; }

typedef struct {
    double pop, prod, grow, w, H, F, V, inc, es, army, cpi, land, vinc; // V is the state's purse
    double p[G], ref[G], c[G], home[G], K[G], max[G], S[G], avg[G], lng[G], out[G], pavg[G], land_p[G], press[G], noise[G], avgh[G], buys[G], want[G], tight[G], mine[G], theirs[G], most[G], none[G], able[G], wait[G], pipe[G][PIPE], sea[G][LAG], onway[G], q[G];
} Land;

// what a country's people want to buy with this much money
static void shopping(const Land *a, const double *b, double spend, double *hd) {
    const double y = spend / a->pop / a->cpi; double t[3], sum = 0, pf = 0; const int food[3] = {FISH, CAN, BREAD}; const double taste[3] = {.35, .15, .5};
    memset(hd, 0, sizeof(double) * G); for (int k = 0; k < 3; k++) { t[k] = taste[k] * pow(a->p[food[k]] / b[food[k]], -2); sum += t[k]; } for (int k = 0; k < 3; k++) { t[k] /= sum; pf += t[k] * a->p[food[k]]; } // the cheaper food sells more
    const double eat = fmin(.08 * a->pop * (1 + .25 * cl(y - .3, 0, 1)), .65 * spend / pf); for (int k = 0; k < 3; k++) hd[food[k]] = eat * t[k];
    const double rest = spend - eat * pf, r = fmin(y, 5), v[G] = {[CLOTHES] = .3, [FUEL] = .25, [CEMENT] = .1, [STEEL] = .02, [CARS] = .15 * pow(r, .7), [ELEC] = .15 * pow(r, .8)}; double all = 0;
    for (int g = 0; g < G; g++) all += v[g]; for (int g = 0; g < G; g++) if (v[g] > 0) hd[g] = rest * v[g] / all / a->p[g];
}

static void run(uint64_t seed, Out *o) {
    uint64_t rs = seed * 0x9E3779B97F4A7C15ull + 1; for (int i = 0; i < 9; i++) rnd(&rs);
    #define R(lo, hi) ((lo) + ((hi) - (lo)) * rnd(&rs))
    memset(o, 0, sizeof *o); Land *L = calloc(N, sizeof *L); float (*hist)[N][G] = malloc(sizeof(float) * DAYS * N * G), *cpis = malloc(sizeof(float) * DAYS);
    // recipes for this world: near the plan, and everything also needs a little fuel and truck to move
    double a[G][G], b[G], kit[G][G]; for (int g = 0; g < G; g++) { b[g] = 1; for (int i = 0; i < G; i++) a[g][i] = RECIPE[g][i] * R(.85, 1.15); } double work[G]; for (int g = 0; g < G; g++) work[g] = WORK[g] * R(.8, 1.2);
    for (int k = 0; k < 60; k++) for (int g = 0; g < G; g++) { double x = work[g] + .02 * b[g] + .004 * b[g]; for (int i = 0; i < G; i++) x += a[g][i] * b[i]; b[g] = (x + b[g] * .8 * .08 / .85) * MARGIN; }
    for (int g = 0; g < G; g++) { a[g][FUEL] += .02 * b[g] / b[FUEL]; a[g][CARS] += .004 * b[g] / b[CARS]; } for (int g = 0; g < G; g++) for (int i = 0; i < G; i++) kit[g][i] = KIT[i] > 0 ? .8 * 365 * b[g] * KIT[i] / b[i] : 0;
    double freight[N][N]; for (int i = 0; i < N; i++) for (int j = 0; j < i; j++) freight[i][j] = freight[j][i] = R(.6, 1.8);
#ifdef REAL
    for (int i = 0; i < N; i++) for (int j = 0; j < i; j++) { const Country *p = COUNTRY + i, *q = COUNTRY + j; const double k = M_PI / 180, c = sin(p->lat * k) * sin(q->lat * k) + cos(p->lat * k) * cos(q->lat * k) * cos((p->lon - q->lon) * k); freight[i][j] = freight[j][i] = .6 + 1.2 * acos(cl(c, -1, 1)) / M_PI; } // the farther, the dearer
#endif
    // a first guess at who makes what; the first eight years sort out the rest and are not counted
    double need[N][G], world[G] = {0};
    for (int n = 0; n < N; n++) { Land *x = L + n; x->pop = n ? R(500, 3000) : 400; x->prod = n ? exp(R(log(.3), log(1.6))) : .3; x->grow = R(.01, .035) + .015 * (x->prod < .6); 
#ifdef REAL
        if (n) { x->pop = 500 + 2500 * sqrt(COUNTRY[n].people / 1650.0); x->prod = .3 * pow(1.6 / .3, (COUNTRY[n].skill - 1) / 4.0) * R(.95, 1.05); x->grow = R(.01, .035) + .015 * (x->prod < .6); }
#endif
        x->w = x->prod; x->cpi = 1; x->army = .03; for (int g = 0; g < G; g++) x->able[g] = 1; memcpy(x->p, b, sizeof b);
        x->inc = x->pop * x->w * .93 * 1.1; double hd[G], q[G]; shopping(x, b, x->inc * (1 - TAX), hd); for (int g = 0; g < G; g++) need[n][g] = hd[g] + x->inc * (.7 * .03 * ARMY[g] + .1 * WORKS[g]) / b[g];
        memcpy(q, need[n], sizeof q); for (int k = 0; k < 80; k++) for (int i = 0; i < G; i++) { double y = need[n][i]; for (int g = 0; g < G; g++) y += (a[g][i] + kit[g][i] * WEAR / .85) * q[g]; q[i] = y; } double l = 0; for (int g = 0; g < G; g++) l += work[g] / x->prod * q[g];
        const double sc = x->pop * .85 / l; for (int g = 0; g < G; g++) { need[n][g] = q[g] * sc; world[g] += need[n][g]; } }
    const int raw[6] = {FISH, WHEAT, COTTON, FUEL, ORE, COPPER}; for (int k = 0; k < 6; k++) { const int g = raw[k]; double v[N], sum = 0; for (int n = 0; n < N; n++) { v[n] = g == FISH ? need[n][g] * R(1, 4) : L[n].pop * (rnd(&rs) < (g == WHEAT || g == COTTON ? .8 : .45) ? R(.3, 1.7) : 0); if (!n && g != FISH) v[n] = 0; }
        if (g >= FUEL && g != COTTON) for (int t = 0; t < 3; t++) v[1 + (int)(rnd(&rs) * (N - 1))] += L[1].pop * .6; if (g >= FUEL && g != COTTON) for (int has = 0; SPREAD;) { has = 0; for (int n = 0; n < N; n++) has += v[n] > 0; if (has >= (int)(SPREAD * N)) break; const int n = 1 + (int)(rnd(&rs) * (N - 1)); if (v[n] <= 0) v[n] = L[n].pop * R(.3, 1.7); } // no raw material sits in only two or three countries
#ifdef REAL
        for (int n = 1; n < N; n++) { const Country *c = COUNTRY + n; if (g != FISH) v[n] = g == WHEAT ? L[n].pop * c->wheat : g == COTTON ? L[n].pop * c->cotton : pow(g == FUEL ? c->fuel : g == ORE ? c->iron : c->copper, FLAT); }
#endif
        for (int n = 0; n < N; n++) sum += v[n];
        for (int n = 0; n < N; n++) L[n].max[g] = g == FISH ? v[n] * 2 : v[n] / sum * world[g] * 4; }
    L[0].max[FISH] = need[0][FISH] * 6; L[0].land = need[0][WHEAT] * .6; for (int n = 1; n < N; n++) L[n].land = (L[n].max[WHEAT] + L[n].max[COTTON]) * .7; L[0].max[WHEAT] = L[0].max[COTTON] = L[0].land;
    for (int n = 0; n < N; n++) for (int g = 0; g < G; g++) { Land *x = L + n; const int israw = g == FISH || g == WHEAT || g == COTTON || g == FUEL || g == ORE || g == COPPER; if (!israw) x->max[g] = 1e18;
        double cap = need[n][g]; if (israw && g != FISH) { double s = 0; for (int m = 0; m < N; m++) s += L[m].max[g]; cap = world[g] * x->max[g] / s; } x->out[g] = cap; x->K[g] = fmin(cap / (EVEN ? SPARE / (1 + GROW * (DAYS_TO_BUILD[g] + 365) / 365) : .85), x->max[g]);
        x->avg[g] = x->lng[g] = x->avgh[g] = need[n][g]; x->S[g] = 1.5 * SHELF[g] * need[n][g]; x->pavg[g] = x->land_p[g] = x->ref[g] = b[g]; x->home[g] = b[g]; x->c[g] = b[g] / MARGIN; for (int t = 0; t < DAYS_TO_BUILD[g]; t++) x->pipe[g][t] = .03 / 365 * x->K[g]; }
    double money = 0; for (int n = 0; n < N; n++) { L[n].H = 40 * L[n].inc; L[n].F = 90 * L[n].inc; L[n].V = 20 * L[n].inc; L[n].es = .93; L[n].vinc = TAX * L[n].inc; money += L[n].H + L[n].F + L[n].V; }
    double crates[G]; for (int g = 0; g < G; g++) { crates[g] = 0; for (int n = 0; n < N; n++) crates[g] += L[n].S[g]; }
    struct { int x, y; double until; } war[8]; for (int k = 0; k < 8; k++) war[k].x = war[k].y = -1, war[k].until = 0; double target = 1, wcpi = 1, days[N] = {0}, hungry[N] = {0}, eaten[N] = {0}, cap[G] = {0}, made[G] = {0}, wants[G] = {0}, gets[G] = {0}, y8[N], y30[N], sh[N] = {0};
    static const int ORDER[G] = {FISH, CAN, WHEAT, BREAD, FUEL, CEMENT, COTTON, CLOTHES, ORE, COPPER, STEEL, MACH, AMMO, CARS, ELEC}; (void)ORDER;

    for (int d = 0; d < DAYS; d++) { const double year = d / 365.0; const int count = d >= FROM;
        int fights[N] = {0}; if (!PEACE && !(EVEN && year < 4)) for (int k = 0; k < WARS; k++) { if (year >= war[k].until) { if (war[k].x >= 0) { war[k].x = -1; war[k].until = year + R(.2, 1.5); } else { war[k].x = (int)R(0, N); do war[k].y = (int)R(0, N); while (war[k].y == war[k].x); war[k].until = year + R(.7, 3); } } if (war[k].x >= 0) fights[war[k].x]++, fights[war[k].y]++; }
        static __thread double deal[N][N][G], ord[N][N][G]; memset(ord, 0, sizeof ord); double D[N][G], hd[N][G], fd[N][G], bd[N][G], gd[N][G], plan[N][G], ex[N][G], mend[N][G]; memset(fd, 0, sizeof fd); memset(bd, 0, sizeof bd); memset(ex, 0, sizeof ex);

        for (int n = 0; n < N; n++) { Land *x = L + n; x->pop *= 1 + .01 / 365; x->prod *= 1 + x->grow / 365;
            if (fights[n]) for (int g = 0; g < G; g++) { const double hit = BOMB / 365; x->K[g] *= 1 - hit; } // bombs
            for (int g = 0; g < G; g++) if (x->max[g] > 0 && x->max[g] < 1e17) x->max[g] *= 1 + (g == FISH ? 0 : YIELD + FIND * cl(x->p[g] / (x->c[g] * MARGIN) - 1, 0, 2)) / 365; // people look for more when it pays; the sea has only so many fish
            x->land *= 1 + (YIELD + FIND * cl(fmax(x->p[WHEAT] / x->c[WHEAT], x->p[COTTON] / x->c[COTTON]) / MARGIN - 1, 0, 2)) / 365;
            for (int g = 0; g < G; g++) { // costs
                const double full = x->K[g] / fmax(x->max[g], 1e-9), hard = x->max[g] < 1e17 ? 1 + full * full * full : 1; double y = work[g] * hard * x->w / pow(x->prod, 1 + .6 * SKILL[g]); if (x->prod > 1) y = work[g] * hard * x->w / x->prod; for (int i = 0; i < G; i++) y += (a[g][i] + kit[g][i] * WEAR / .85) * (RESTOCK ? x->p[i] : x->pavg[i]); x->c[g] = y; x->noise[g] = x->noise[g] * .9 + .1 * (2 * rnd(&rs) - 1); }
            const double spend = cl(x->inc + (x->H - 40 * x->inc) / 90, 0, fmax(0, x->H) * .2); shopping(x, b, spend, hd[n]); for (int g = 0; g < G; g++) hd[n][g] *= 1 + x->noise[g];
            const double purse = cl(x->vinc + (x->V - 20 * x->vinc) / 60, 0, fmax(0, x->V) * .2), arm = purse * (fights[n] ? ARMS : .2), pub = purse * (fights[n] ? .7 - ARMS : .45); for (int g = 0; g < G; g++) gd[n][g] = (arm * .7 * ARMY[g] + pub * .8 * WORKS[g]) / x->p[g]; // the rest of the purse is wages
        }
        // orders abroad. A country buys abroad only for itself, never to sell on, and a maker who is sold out says so, so an order counts once
        for (int g = 0; g < G; g++) { double left[N], ask[N], at[N][N], lure[N][N]; const int ships = FREIGHT[g] >= 0 && !NOTRADE;
            for (int j = 0; j < N; j++) { Land *x = L + j; const double T = SHELF[g], full = x->S[g] / (T * x->lng[g] + 1e-9), refill = REFILL + (1 - REFILL) * fmax(cl((.5 - full) / .3, 0, 1), RIVALS * cl(x->p[g] / x->home[g] - 1.3, 0, 1)), X = fmax(0, x->avgh[g] + refill * (YEARLY ? x->lng[g] : fmin(x->avg[g], 1.3 * x->lng[g])) - (x->S[g] + fmax(0, x->onway[g] - LAG * x->buys[g])) / T * refill); double sum = 0, cost = 0;
                for (int i = 0; i < N; i++) { at[i][j] = L[i].c[g] * MARGIN * L[i].p[g] / L[i].home[g] * (1 + fmax(0, FREIGHT[g]) * freight[i][j] * (fights[i] || fights[j] ? SEA : 1)); deal[i][j][g] = d ? deal[i][j][g] + (at[i][j] - deal[i][j][g]) / DEAL : at[i][j]; lure[i][j] = ships && i != j ? pow(deal[i][j][g] / b[g], -PICK) : 0; if (ships && i != j && L[i].K[g] > 0) { const double v = L[i].K[g] * lure[i][j]; sum += v; cost += v * at[i][j]; } }
                double own = 1; if (sum > 0) { cost /= sum; x->land_p[g] += (cost - x->land_p[g]) / 30; if (x->max[g] > 0) { x->mine[g] = d ? x->mine[g] + (x->c[g] * MARGIN - x->mine[g]) / DEAL : x->c[g] * MARGIN; const double k = 1.5 * pow(x->mine[g], -PICK), dl = cl(1. / DEAL * 30, 0, 1); x->theirs[g] = d ? x->theirs[g] + (x->land_p[g] - x->theirs[g]) * dl / 30 : cost; own = k / (k + pow(x->theirs[g], -PICK)); } else own = 0; }
                const double can = x->K[g] * x->able[g], self = fmin(X * own, can); plan[j][g] = self; left[j] = can - self; ask[j] = sum > 0 ? fmin(X - self, fmax(0, x->F) * .03 / cost) : 0; x->buys[g] += (0 - x->buys[g]) / 30; x->want[g] = X * own;
                const double mix = X > 0 ? self / fmax(X, 1e-9) : own; x->home[g] += ((mix * x->c[g] * MARGIN + (1 - mix) * x->land_p[g] * 1.08) - x->home[g]) / (RESTOCK ? 15 : 60); }
            for (int turn = 0; turn < 5; turn++) { double v[N][N], total[N] = {0}; for (int j = 0; j < N; j++) { double sum = 0; for (int i = 0; i < N; i++) { v[i][j] = ships && i != j && left[i] > 1e-9 ? (turn ? left[i] : L[i].K[g]) * lure[i][j] : 0; sum += v[i][j]; } for (int i = 0; i < N; i++) { v[i][j] = sum > 0 ? ask[j] * v[i][j] / sum : 0; total[i] += v[i][j]; } }
                for (int i = 0; i < N; i++) { if (!turn) L[i].want[g] += total[i]; const double f = total[i] > left[i] ? left[i] / total[i] : 1; for (int j = 0; j < N; j++) { const double y = v[i][j] * f; ord[i][j][g] += y; ex[i][g] += y; ask[j] -= y; L[j].buys[g] += y / 30; } left[i] = fmax(0, left[i] - total[i] * f); } }
            for (int j = 0; j < N; j++) { const double y = fmin(left[j], fmax(0, ask[j])), none = cl((fmax(0, ask[j]) - y) / fmax(L[j].lng[g], 1e-9), 0, 1); plan[j][g] += y; L[j].none[g] += (none - L[j].none[g]) / 30; } // sold out everywhere: make it at home if you can
            for (int n = 0; n < N; n++) L[n].out[g] += (L[n].want[g] - L[n].out[g]) / 365; }
        for (int n = 0; n < N; n++) { Land *x = L + n; 
            for (int g = 0; g < G; g++) { const double lost = CUT == g && year > 14 && year < 15 ? LOSS : 0; if (lost >= 1) { plan[n][g] = 0; continue; } plan[n][g] = fmin(x->K[g] * (1 - lost), plan[n][g] + ex[n][g]); double mat = 0; for (int i = 0; i < G; i++) mat += a[g][i] * x->p[i]; if (x->p[g] < mat) plan[n][g] = 0; else if (x->p[g] < x->c[g]) plan[n][g] *= (x->p[g] - mat) / (x->c[g] - mat + 1e-9); }
            double lw = 0, st = x->V > 0 ? x->vinc * (fights[n] ? ARMS * .3 + (.7 - ARMS) * .2 + .3 : .2 * .3 + .45 * .2 + .35) / x->w : 0; for (int g = 0; g < G; g++) lw += work[g] / x->prod * plan[n][g]; const double men = fmax(.2 * x->pop, x->pop * .98 - st); double here = 0; for (int g = 0; g < G; g++) if (FREIGHT[g] < 0) here += work[g] / x->prod * plan[n][g]; if (!FIRST) here = 0; // short of workers: first what can't come by ship, then the rest
            const double lf1 = here > men ? men / here : 1, lf2 = fmin(1, fmax(0, men - here) / fmax(lw - here, 1e-9)); for (int g = 0; g < G; g++) { const double lf = FIRST && FREIGHT[g] < 0 ? lf1 : lf2; plan[n][g] *= lf; x->able[g] += ((lf < 1 ? fmax(.02, lf * x->able[g]) : fmin(1, x->able[g] * BACK)) - x->able[g]) / 10; } // and what they can't make is bought abroad
            for (int g = 0; g < G; g++) for (int i = 0; i < G; i++) fd[n][i] += a[g][i] * plan[n][g];
            for (int g = 0; g < G; g++) { mend[n][g] = x->K[g] * .8 < x->out[g] || x->K[g] < 1.2 * plan[n][g] ? WEAR * x->K[g] : 0; for (int i = 0; i < G; i++) if (KIT[i] > 0) fd[n][i] += kit[g][i] * mend[n][g]; } // repairs come first, except for factories nobody needs
            // new factories, once a week: what sells in a year, less what is already being built
            double room = 1; for (int i = 0; i < G; i++) if (KIT[i] > 0) room = fmin(room, cl((x->S[i] / (SHELF[i] * x->lng[i] + 1e-9) - .3) / .4, 0, 1));
            if (d % 7 == 0 && x->F > 0) for (int g = 0; g < G; g++) if (x->max[g] > 0) { double full = 0; for (int i = 0; i < G; i++) full += kit[g][i] * x->p[i]; double onway = x->wait[g]; for (int t = 0; t < PIPE; t++) onway += x->pipe[g][t];
                double want = x->out[g] * (1 + GROW * (DAYS_TO_BUILD[g] + 365) / 365) / SPARE, most = x->max[g]; if (g == WHEAT || g == COTTON) most = fmin(most, fmax(0, x->land - x->K[g == WHEAT ? COTTON : WHEAT])); want = fmin(want, most);
                double add = (want - x->K[g] - onway) / HURRY; const double gain = fmax(x->pavg[g], x->home[g]) - x->c[g]; add = cl(add, 0, fmax(x->K[g] * .01, want * .003)) * cl((gain * 365 / full - .03) / EAGER, 0, 1); // the better it pays, the more they build; no sudden yes or no
                const int brief = x->S[g] < .7 * SHELF[g] * x->lng[g]; add = fmin(add, x->F * .02 / full) * (brief ? fmax(room, .5) : room); x->wait[g] += add; }
            for (int g = 0; g < G; g++) for (int i = 0; i < G; i++) bd[n][i] += x->wait[g] / SITE * kit[g][i]; }
        // hand out what is on the shelves: running factories, then people, then everyone else together
        for (int n = 0; n < N; n++) { Land *x = L + n; double rf[G], rh[G], ro[G]; for (int g = 0; g < G; g++) { D[n][g] = fd[n][g] + hd[n][g] + bd[n][g] + gd[n][g] + ex[n][g]; double left = x->S[g]; rf[g] = fd[n][g] > left ? left / fd[n][g] : 1; left = fmax(0, left - fd[n][g] * rf[g]); rh[g] = hd[n][g] > left ? left / hd[n][g] : 1; left = fmax(0, left - hd[n][g] * rh[g]); const double y = bd[n][g] + gd[n][g] + ex[n][g]; ro[g] = y > left ? left / y : 1; }
            const double site = fmin(ro[CEMENT], fmin(ro[STEEL], ro[MACH])); double sold[G], pay = 0, cons = 0, gov = 0;
            for (int g = 0; g < G; g++) { sold[g] = hd[n][g] * rh[g] + bd[n][g] * site + gd[n][g] * ro[g]; cons += hd[n][g] * rh[g] * x->p[g]; gov += gd[n][g] * ro[g] * x->p[g]; if (count) { o->who[g][PEOPLE] += hd[n][g] * rh[g]; o->who[g][BUILD] += bd[n][g] * site; o->who[g][STATE] += gd[n][g] * ro[g]; wants[g] += hd[n][g] + gd[n][g]; gets[g] += hd[n][g] * rh[g] + gd[n][g] * ro[g]; } }
            double used[G] = {0}, jobs = 0; for (int g = 0; g < G; g++) { double f = 1; for (int i = 0; i < G; i++) if (a[g][i] > 0) f = fmin(f, i == CARS && g != CARS ? .5 + .5 * rf[i] : rf[i]); x->q[g] = plan[n][g] * f; pay += x->q[g] * work[g] / x->prod * x->w; jobs += x->q[g] * work[g] / x->prod; for (int i = 0; i < G; i++) { const double u = fmin(a[g][i] * x->q[g], a[g][i] * plan[n][g] * rf[i]); used[i] += u; if (count) o->who[i][FACTORY] += u; } if (count) { cap[g] += x->K[g] * b[g]; made[g] += x->q[g] * b[g]; } }
            const double fixed = fmin(rf[CEMENT], fmin(rf[STEEL], rf[MACH])); for (int g = 0; g < G; g++) { x->K[g] -= WEAR * x->K[g] - mend[n][g] * fixed; for (int i = 0; i < G; i++) if (KIT[i] > 0) { const double u = kit[g][i] * mend[n][g] * fixed; used[i] += u; if (count) o->who[i][BUILD] += u; } }
            // ships leave, and are paid for when they do
            double exv = 0; for (int g = 0; g < G; g++) for (int j = 0; j < N; j++) if (ord[n][j][g] > 0) { const double go = ord[n][j][g] * ro[g], f = 1 + FREIGHT[g] * freight[n][j] * (fights[n] || fights[j] ? SEA : 1), v = go * x->c[g] * MARGIN * x->p[g] / x->home[g] * f; L[j].F -= v; exv += v; sold[g] += go; L[j].sea[g][d % LAG] += go; L[j].onway[g] += go; if (count) { o->who[g][ABROAD] += go; if (!n) o->exp0[g] += v; if (!j) o->imp0[g] += v; } }
            x->H -= cons; x->V -= gov; x->F += cons + gov + exv; pay = fmin(pay, fmax(x->F, 0)); x->F -= pay; const double div = fmax(0, x->F - 80 * pay) / 60; x->F -= div; const double wagebill = fmin(fmax(0, x->V) * .1, x->vinc * (fights[n] ? ARMS * .3 + (.7 - ARMS) * .2 + .3 : .2 * .3 + .45 * .2 + .35)); x->V -= wagebill; const double tax = TAX * (pay + div + wagebill); x->H += pay + div + wagebill - tax; x->V += tax;
            x->vinc += (tax - x->vinc) / 60; x->inc += (pay + div + wagebill - tax - x->inc) / 30; jobs += wagebill / x->w; jobs /= x->pop; x->es += (jobs - x->es) / 60; x->w *= 1 + fmax(-CUTS, .025 + x->grow + .6 * (x->es - .93)) / 365; // nobody takes a pay cut
            double eat = 0, wish = .08 * x->pop; const int food[3] = {FISH, CAN, BREAD}; for (int k = 0; k < 3; k++) eat += hd[n][food[k]] * rh[food[k]]; if (count) { days[n]++; eaten[n] += eat / wish; hungry[n] += eat < .85 * wish; o->jobs += jobs; if (!n) o->jobs0 += jobs; }
            double cpi = 0; const double cw[G] = {[FISH] = .08, [CAN] = .04, [BREAD] = .16, [CLOTHES] = .2, [FUEL] = .15, [CEMENT] = .07, [CARS] = .15, [ELEC] = .15};
            for (int g = 0; g < G; g++) { const double T = SHELF[g] * (YEARLY ? x->lng[g] : x->avg[g]);
                sold[g] += used[g]; x->S[g] -= sold[g]; if (x->S[g] < 0) { crates[g] -= x->S[g]; x->S[g] = 0; } x->S[g] += x->q[g]; crates[g] += x->q[g] - sold[g]; const int arr = (d + 1) % LAG; x->S[g] += x->sea[g][arr]; crates[g] += x->sea[g][arr]; x->onway[g] -= x->sea[g][arr]; x->sea[g][arr] = 0;
                double rot = g == WHEAT ? ROT[g] * x->S[g] : ROT[g] * fmax(0, x->S[g] - SHELF[g] * x->avg[g]); x->S[g] -= rot; crates[g] -= rot; if (DUMP && d == 12 * 365) { x->S[g] += 120 * x->avg[g]; crates[g] += 120 * x->avg[g]; }
                x->avg[g] += (D[n][g] - x->avg[g]) / 60; x->avgh[g] += (D[n][g] - ex[n][g] - x->avgh[g]) / 60; x->lng[g] += (fmin(D[n][g], 1.5 * x->lng[g] + 1e-6) - x->lng[g]) / 365;
                if (OLD) { const double offer = fmax(0, x->S[g] - T), bid = D[n][g] + fmax(0, T - x->S[g]), y = (bid - offer) / (bid + offer + 1e-9); x->press[g] = (x->press[g] * 7 + y) / 8; if (fabs(y) > .05 && x->press[g] * y > 0) x->p[g] += fmax(x->p[g], b[g]) * x->press[g] / 33; x->p[g] = cl(x->p[g], b[g] / 4, b[g] * 10); }
                else { x->most[g] = fmax(D[n][g], x->most[g] * (1 - .2 / 365)); const double cover = x->S[g] / (T + 1e-9), extra = fmax(0, x->S[g] / fmax(fmax(x->avg[g], x->lng[g]), 1e-9) - SHELF[g]), aim = x->home[g] * exp(x->tight[g] = cl(x->tight[g] + TIGHT * cl(D[n][g] / (.4 * x->most[g] + 1e-9), 0, 1) * (fmax(cl(1 - cover / .3, 0, 1) * (RIVALS ? cl(x->none[g] * 5, 0, 1) : 1), BOOK * cl(x->want[g] / fmax(x->K[g] * x->able[g], 1e-9) - 1, 0, 1) * (x->K[g] > 0)) ) - FALL * (QUEUE && x->K[g] > 0 ? 1 - cl(5 * (x->want[g] / fmax(x->K[g] * x->able[g], 1e-9) - 1), 0, 1) : 1) * fmax(cl((cover - .4) / .6, 0, 1), fmax(1 - cl(D[n][g] / (.2 * x->most[g] + 1e-9), 0, 1), RIVALS * (1 - cl(5 * fmax(x->none[g], x->K[g] > 0 ? x->want[g] / fmax(x->K[g] * x->able[g], 1e-9) - 1 : 0), 0, 1)))), 0, TOP)) * (cover > 1 ? exp(-KEEP[g] * extra / 365) : 1 + .147 * (1 - cover) + .51 * cl((.4 - cover) / .4, 0, 1)); x->p[g] += (aim - x->p[g]) / 45; }
                x->pavg[g] += (x->p[g] - x->pavg[g]) / 90; const int t = d % PIPE; x->K[g] += x->pipe[g][t]; x->pipe[g][t] = 0; const double go = x->wait[g] / SITE * site; x->wait[g] -= go; x->pipe[g][(t + DAYS_TO_BUILD[g]) % PIPE] += go;
                hist[d][n][g] = (float)x->p[g]; cpi += cw[g] * x->p[g] / b[g]; if (count) o->empty[g] += x->S[g] < .1 * T; }
            x->cpi = cpi; if (d == FROM) y8[n] = x->inc / x->pop / cpi; if (d == DAYS - 1) y30[n] = x->inc / x->pop / cpi; }
        // people without work move to where there is some
        if (MIG > 0) { double out = 0, room = 0, in[N]; for (int n = 0; n < N; n++) { const double go = L[n].pop * MIG * cl(.9 - L[n].es, 0, 1) / 365; in[n] = L[n].pop * cl(L[n].es - .93, 0, 1) * L[n].inc / L[n].pop / L[n].cpi; room += in[n]; if (d > 365) out += go; } if (room > 0 && out > 0) for (int n = 0; n < N; n++) L[n].pop += out * in[n] / room - L[n].pop * MIG * cl(.9 - L[n].es, 0, 1) / 365; }
#ifdef REAL
        if (EACH && d % 730 == 365) { printf("y%-2d", d / 365); for (int g = 0; g < G; g++) printf(" %.1f", L[0].p[g] / b[g] / wcpi); printf(" | rich %.2f jobs %.0f pay %.2f fights %d hungry so far %.0f\n", L[0].inc / L[0].pop / L[0].cpi, 100 * L[0].es, L[0].w / L[0].cpi, fights[0], hungry[0]); }
#endif
        // one world bank: money grows with what is made, plus a little, shared out by income
        double Y = 0, M = 0, c = 0; for (int n = 0; n < N; n++) { Y += L[n].inc; M += L[n].H + L[n].F + L[n].V; c += L[n].cpi * L[n].inc; } c /= Y; o->coin = fmax(o->coin, fabs(M - money) / M); wcpi = c; cpis[d] = (float)c; if (d == FROM / 2) target = c; target *= 1 + .025 / 365;
        const double issue = M * fmax(0, .05 + (d > FROM / 2 ? .5 * log(target / wcpi) : 0)) / 365; for (int n = 0; n < N; n++) L[n].H += issue * L[n].inc / Y; money = M + issue; if (!isfinite(M)) break;
        for (int g = 0; g < G; g++) { double s = 0; for (int n = 0; n < N; n++) s += L[n].S[g]; o->crate = fmax(o->crate, fabs(s - crates[g]) / fmax(s, 1)); } }

    const double span = DAYS - FROM; for (int g = 0; g < G; g++) { double all = 0; for (int k = 0; k < B; k++) all += o->who[g][k]; for (int k = 0; k < B; k++) o->who[g][k] /= all; o->empty[g] /= span * N; o->idle[g] = 1 - made[g] / cap[g]; o->unmet[g] = wants[g] > 0 ? 1 - gets[g] / wants[g] : 0; for (int n = 0; n < N; n++) o->makers[g] += L[n].K[g] > .02 * world[g];
        for (int n = 0; n < N; n++) { double hi = hist[FROM][n][g], lo = hi, worst = 0; int dir = 0; for (int d = FROM; d < DAYS; d++) { const double x = hist[d][n][g]; worst = fmax(worst, fabs(x / hist[d - 30][n][g] - 1)); if (dir >= 0) { hi = fmax(hi, x); if (x < hi / 1.25) { o->turns[g]++; dir = -1; lo = x; } } if (dir <= 0) { lo = fmin(lo, x); if (x > lo * 1.25) { if (dir) o->turns[g]++; dir = 1; hi = x; } } } o->worst[g] += worst / N; }
        o->turns[g] /= N * (YEARS - 8) / 10.0; if (CUT >= 0) { double k = 0, m = 0, e = 0; for (int n = 0; n < N; n++) { k += hist[14 * 365 - 1][n][g] / cpis[14 * 365 - 1] / N; e += hist[17 * 365][n][g] / cpis[17 * 365] / N; } for (int d = 14 * 365; d < 15 * 365 + 200; d++) { double y = 0; for (int n = 0; n < N; n++) y += hist[d][n][g] / cpis[d] / N; m = fmax(m, y); } o->peak[g] = m / k; o->after[g] = e / k; } }
    o->infl = pow(cpis[DAYS - 1] / cpis[FROM], 1.0 / (YEARS - 8)) - 1; o->jobs /= span * N; o->jobs0 /= span; for (int n = 0; n < N; n++) { o->hungry += hungry[n] / span / N; o->grow += (pow(y30[n] / y8[n], 1.0 / (YEARS - 8)) - 1) / N; o->rank0 += y8[n] > y8[0]; o->rank1 += y30[n] > y30[0]; } o->rank0++; o->rank1++; o->hungry0 = hungry[0] / span; o->grow0 = pow(y30[0] / y8[0], 1.0 / (YEARS - 8)) - 1;
#ifdef REAL
    if (EACH) for (int n = 0; n < N; n++) printf("%-12s hungry %4.1f%%  jobs %3.0f%%  a head, year 8 %.2f, year 30 %.2f  people x%.2f\n", COUNTRY[n].name, 100 * hungry[n] / span, 100 * L[n].es, y8[n], y30[n], L[n].pop / (n ? 500 + 2500 * sqrt(COUNTRY[n].people / 1650.0) : 400));
#endif
    (void)eaten; (void)sh;
    if (PATH) for (int d = 0; d < DAYS; d += 365) { printf("%2d", d / 365); for (int g = 0; g < G; g++) printf(" %5.2f", hist[d][0][g] / b[g] / cpis[d]); printf(" | cpi %.2f\n", cpis[d]); }
    free(L); free(hist); free(cpis);
}
static int cmp(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static double mid(const Out *o, int n, size_t at, double q) { double *v = malloc(sizeof *v * (size_t)n); for (int i = 0; i < n; i++) v[i] = *(const double *)((const char *)(o + i) + at); qsort(v, (size_t)n, sizeof *v, cmp); const double r = v[(int)(q * (n - 1) + .5)]; free(v); return r; }
#define M(f) mid(o, n, offsetof(Out, f), .5)
#define BAD(f) mid(o, n, offsetof(Out, f), .95)
int main(int argc, char **argv) {
    if (getenv("FALL")) FALL = atof(getenv("FALL")); if (getenv("GROW")) GROW = atof(getenv("GROW")); if (getenv("SPARE")) SPARE = atof(getenv("SPARE")); if (getenv("TOP")) TOP = atof(getenv("TOP")); if (getenv("DEAL")) DEAL = atof(getenv("DEAL")); if (getenv("PICK")) PICK = atof(getenv("PICK")); if (getenv("EAGER")) EAGER = atof(getenv("EAGER")); if (getenv("HURRY")) HURRY = atof(getenv("HURRY")); if (getenv("SITE")) SITE = atof(getenv("SITE")); if (getenv("REFILL")) REFILL = atof(getenv("REFILL")); if (getenv("YEARLY")) YEARLY = atof(getenv("YEARLY")); if (getenv("RESTOCK")) RESTOCK = atof(getenv("RESTOCK")); if (getenv("BACK")) BACK = atof(getenv("BACK")); if (getenv("YIELD")) YIELD = atof(getenv("YIELD")); if (getenv("FIND")) FIND = atof(getenv("FIND")); if (getenv("RIVALS")) RIVALS = atof(getenv("RIVALS")); if (getenv("LOSS")) LOSS = atof(getenv("LOSS")); EACH = !!getenv("EACH"); if (getenv("FLAT")) FLAT = atof(getenv("FLAT")); if (getenv("SPREAD")) SPREAD = atof(getenv("SPREAD")); if (getenv("EVEN")) EVEN = atof(getenv("EVEN")); if (getenv("MIG")) MIG = atof(getenv("MIG")); if (getenv("QUEUE")) QUEUE = atof(getenv("QUEUE")); if (getenv("FIRST")) FIRST = atof(getenv("FIRST")); if (getenv("BOMB")) BOMB = atof(getenv("BOMB")); if (getenv("SEA")) SEA = atof(getenv("SEA")); if (getenv("ARMS")) ARMS = atof(getenv("ARMS")); if (getenv("WARS")) WARS = atoi(getenv("WARS")); if (getenv("BOOK")) BOOK = atof(getenv("BOOK")); if (getenv("CUTS")) CUTS = atof(getenv("CUTS")); if (getenv("TIGHT")) TIGHT = atof(getenv("TIGHT")); OLD = !!getenv("OLD"); PEACE = !!getenv("PEACE"); NOTRADE = !!getenv("NOTRADE"); DUMP = !!getenv("DUMP"); PATH = !!getenv("PATH1"); if (getenv("CUT")) CUT = atoi(getenv("CUT"));
    const int n = PATH ? 1 : argc > 1 ? atoi(argv[1]) : 100, from = argc > 2 ? atoi(argv[2]) : 1; Out *o = calloc((size_t)n, sizeof *o); dispatch_apply((size_t)n, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(size_t i) { run((uint64_t)from + i, o + i); });
    printf("%d worlds, median (bad = 1 in 20 is worse)\nprices per year %+.1f%%   jobs %.0f%% (bad %.0f%%)   hungry days %.1f%% (bad %.1f%%, worst %.1f%%)   growth per head %.1f%%   lost or invented: coins %.0e crates %.0e\n", n, 100 * M(infl), 100 * M(jobs), 100 * mid(o, n, offsetof(Out, jobs), .05), 100 * M(hungry), 100 * BAD(hungry), 100 * mid(o, n, offsetof(Out, hungry), 1), 100 * M(grow), mid(o, n, offsetof(Out, coin), 1), mid(o, n, offsetof(Out, crate), 1));
    printf("Zanzibar: jobs %.0f%%   hungry days %.1f%%   growth %.1f%% a year   place among %d: %.0f -> %.0f\n\n%-12s %6s %6s %6s %6s %6s %6s %6s |", 100 * M(jobs0), 100 * M(hungry0), 100 * M(grow0), N, M(rank0), M(rank1), "item", "worst", "bad", "turns", "idle", "empty", "unmet", "makers"); for (int k = 0; k < B; k++) printf(" %7s", BUYER[k]); puts(" | Zanzibar sells / buys");
    double es = 0, is = 0; for (int g = 0; g < G; g++) es += M(exp0[g]), is += M(imp0[g]);
    for (int g = 0; g < G; g++) { printf("%-12s %5.0f%% %5.0f%% %6.1f %5.0f%% %5.1f%% %5.1f%% %6.0f |", NAME[g], 100 * M(worst[g]), 100 * BAD(worst[g]), M(turns[g]), 100 * M(idle[g]), 100 * M(empty[g]), 100 * M(unmet[g]), M(makers[g])); for (int k = 0; k < B; k++) printf(" %6.0f%%", 100 * M(who[g][k])); printf(" | %3.0f%% %3.0f%%", 100 * M(exp0[g]) / es, 100 * M(imp0[g]) / is); if (CUT >= 0) printf(" | peak %.2f, later %.2f", M(peak[g]), M(after[g])); puts(""); }
    free(o); return 0;
}

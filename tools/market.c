// A pretend economy for trying out price rules before they go into the game. Not game code: it uses doubles and one market per good.
// 300 random worlds, 20 years, seven goods, with bombed fuel, a bad fishing year and a war. Takes 3 seconds:
//   clang -O2 -o build/market tools/market.c -lm && ./build/market          every rule, and the new ones with one old rule put back
//   ./build/market path 5001 0                                              one world's prices, twice a year (1 = with StateCraft's price rule)
// StateCraft's price rule is copied from its pricing.rs of 11 November 2026 (3% a day, a quarter to ten times normal). The rest of that game is only imitated.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static double EASE = .147, SCARE = .51, LAG = 45, SPREAD = 40, ROOMY = .83, SHELF = 45, CLOSE = 4; static int SEED; // found by trying 330 settings on 50 worlds static int SEED = 0;
enum { FISH, CEMENT, FUEL, ORE, COAL, STEEL, MACH, G, YEARS = 20, DAYS = YEARS * 365 };
static const char *NAME[G] = {"fish", "cement", "fuel", "iron ore", "coal", "steel", "machines"};
typedef struct { int price, invest, money, make; } Rules; // 0 = StateCraft as played, 1 = new, 2 = StateCraft's last version
typedef struct { double infl, worstmonth, swings, pinned, idle, unmet, out, employ, spread, peak[G], back[G]; double broke, sg[G]; } Res;
static uint64_t rs; static double rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (double)(rs >> 11) / 9007199254740992.0; }
static double vary(double by) { return 1 + by * (2 * rnd() - 1); }
static double cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static float hist[DAYS][G], cpih[DAYS];
static Res run(Rules R, uint64_t seed, int shocks, double wild) {
    rs = seed * 0x9E3779B97F4A7C15ull + 1; for (int i = 0; i < 9; i++) rnd();
    double lab[G] = {1, .5, .4, .3, .3, .6, 2}, a[G][G] = {{0}}, build[G] = {60, 120, 200, 200, 200, 270, 300};
    a[FISH][FUEL] = .12; a[CEMENT][FUEL] = .2; a[ORE][FUEL] = .06; a[COAL][FUEL] = .06; a[STEEL][ORE] = 1.5; a[STEEL][COAL] = .8; a[MACH][STEEL] = 1; a[FUEL][MACH] = .02;
    double kit[G] = {0, 1, 0, 0, 0, .6, .5}; // goods that one unit of new capacity (a unit a day) eats, times 60
    for (int g = 0; g < G; g++) { lab[g] *= vary(wild); build[g] *= vary(wild); kit[g] *= vary(wild); for (int i = 0; i < G; i++) a[g][i] *= vary(wild); }
    double share[G] = {.45, .12, .2, 0, 0, .05, .18}; for (int g = 0; g < G; g++) share[g] *= vary(wild); double sh = 0; for (int g = 0; g < G; g++) sh += share[g]; for (int g = 0; g < G; g++) share[g] /= sh;
    double w = 1, p[G], base[G], c[G], K[G], S[G], avg[G], pavg[G], press[G] = {0}, noise[G], pipe[G][400]; memset(pipe, 0, sizeof pipe);
    for (int g = 0; g < G; g++) p[g] = lab[g]; for (int k = 0; k < 60; k++) for (int g = 0; g < G; g++) { double x = lab[g]; for (int i = 0; i < G; i++) x += a[g][i] * p[i]; p[g] = x * 1.15; }
    const double wear = .08 / 365; double pop = 1000, prod = 1, need[G]; // demand to start with, so that the start is in balance
    double km[G]; { double b = 0; for (int i = 0; i < G; i++) b += kit[i] * p[i]; for (int g = 0; g < G; g++) km[g] = .8 * 365 * p[g] / b; } double inc = pop * .93 * w * 1.12; for (int g = 0; g < G; g++) need[g] = share[g] * inc / p[g]; double q[G]; memcpy(q, need, sizeof q);
    for (int k = 0; k < 80; k++) for (int i = 0; i < G; i++) { double x = need[i]; for (int g = 0; g < G; g++) x += a[g][i] * q[g] + kit[i] * km[g] * wear * q[g] / .85; q[i] = x; }
    double L = 0; for (int g = 0; g < G; g++) L += lab[g] * q[g]; double sc = pop * .93 / L; for (int g = 0; g < G; g++) q[g] *= sc;
    inc *= sc; double out00 = 0; for (int g = 0; g < G; g++) out00 += q[g] * p[g];
    for (int g = 0; g < G; g++) { base[g] = p[g]; K[g] = q[g] / .85; avg[g] = q[g]; S[g] = (R.make == 1 ? SHELF : 20) * q[g]; pavg[g] = p[g]; c[g] = p[g] / 1.15; noise[g] = 0; }
    double wait[G] = {0}, lng[G]; memcpy(lng, q, sizeof lng); for (int g = 0; g < G; g++) for (int t = 0; t < (int)build[g]; t++) pipe[g][t] = wear * K[g]; double H = 40 * inc, F = 60 * inc, incs = inc, cpi0 = 0, target = 1, outs = 0, unmet = 0, want = 0, idle = 0, emp = 0, pin = 0; for (int g = 0; g < G; g++) cpi0 += share[g];
    int bt = 0; Res r = {0}; double outsum = 0, broke = 0;
    for (int d = 0; d < DAYS; d++) {
        pop *= 1 + .015 / 365; prod *= 1 + .015 / 365; const double year = d / 365.0;
        double cost[G]; for (int g = 0; g < G; g++) { cost[g] = lab[g] / prod * w; for (int i = 0; i < G; i++) cost[g] += a[g][i] * (R.price == 1 ? pavg[i] : p[i]); c[g] = cost[g]; }
        for (int g = 0; g < G; g++) noise[g] = noise[g] * .9 + .1 * (2 * rnd() - 1);
        // what everybody wants today
        double spend = incs + (H - 40 * incs) / 90; spend = cl(spend, 0, H * .2); double hd[G], D[G], plan[G], inv[G] = {0};
        for (int g = 0; g < G; g++) { hd[g] = share[g] * spend / p[g] * (1 + noise[g]); D[g] = hd[g]; }
        double warK = shocks && year > 14 && year < 15 ? .5 : 0; // a war: half as much steel again
        double war = warK * avg[STEEL]; if (war > F * .02 / p[STEEL]) war = F * .02 / p[STEEL]; D[STEEL] += war;
        double Ke[G]; for (int g = 0; g < G; g++) Ke[g] = K[g] * (shocks && g == FUEL && year > 6 && year < 6.5 ? .6 : 1) * (shocks && g == FISH && year > 10 && year < 10.4 ? .7 : 1); // bombed fuel, bad fishing
        for (int g = 0; g < G; g++) { const double T = (R.make == 1 ? SHELF : 20) * avg[g];
            if (R.make == 1) plan[g] = cl(avg[g] + (T - S[g]) / SHELF, 0, Ke[g]);                          // follow what sells, close the gap to a full shelf slowly
            else plan[g] = S[g] < T ? fmin(Ke[g], (T - S[g]) + avg[g] * .5) : 0;                   // fill the shelf as fast as you can, then stop
            double mat = 0; for (int i = 0; i < G; i++) mat += a[g][i] * p[i]; if (p[g] < mat) plan[g] = 0; else if (p[g] < c[g]) plan[g] *= (p[g] - mat) / (c[g] - mat + 1e-9); }
        double Lw = 0; for (int g = 0; g < G; g++) Lw += lab[g] / prod * plan[g]; double lf = fmin(1, pop / fmax(Lw, 1e-9)); for (int g = 0; g < G; g++) plan[g] *= lf;
        for (int g = 0; g < G; g++) for (int i = 0; i < G; i++) D[i] += a[g][i] * plan[g];
        double room = 1; { const int m3[3] = {CEMENT, STEEL, MACH}; for (int j = 0; j < 3; j++) room = fmin(room, cl((S[m3[j]] / ((R.make == 1 ? SHELF : 20) * lng[m3[j]]) - .3) / .4, 0, 1)); } // no new building sites while their materials are short
        // new factories: once a week
        if (d % 7 == 0 && F > 0) for (int g = 0; g < G; g++) { double full = 0; for (int i = 0; i < G; i++) full += kit[i] * km[g] * p[i]; double add = 0, onway = wait[g]; for (int t = 0; t < 400; t++) onway += pipe[g][t];
            if (R.invest == 1) { const double m = pavg[g] - c[g]; double wantK = lng[g] * (1 + .03 * (build[g] + 365) / 365) / ROOMY; add = (wantK * (1 + wear * (build[g] + SPREAD)) - K[g] - onway) / CLOSE; add += wear * 7 * K[g] * (onway + K[g] < wantK * 1.15); add = m * 365 * 6 > full ? cl(add, 0, K[g] * .02) : 0; } // what sells, less what is already being built
            else { const double see = R.invest == 2 ? fmin(p[g], pavg[g]) : p[g], pay = (see - c[g]) * 365; add = wear * 7 * K[g] + K[g] * cl(.05 * (pay / full - .25), 0, .03); }                                                                      // today's price is high, so build
            add = fmin(add, F * .03 / full) * room; inv[g] = add; }
        double kd[G] = {0}; for (int g = 0; g < G; g++) { wait[g] += inv[g]; for (int i = 0; i < G; i++) kd[i] += wait[g] / (R.invest == 1 ? SPREAD : 14) * kit[i] * km[g]; }
        double id[G]; for (int i = 0; i < G; i++) { id[i] = D[i] - hd[i] - (i == STEEL ? war : 0); D[i] += kd[i]; }
        double rr[G], rk[G], rh[G]; for (int g = 0; g < G; g++) { double left = fmax(0, S[g]); rr[g] = id[g] > left ? left / id[g] : 1; left = fmax(0, left - id[g] * rr[g]); const double h = hd[g] + (g == STEEL ? war : 0); rh[g] = h > left ? left / h : 1; left = fmax(0, left - h * rh[g]); rk[g] = kd[g] > left ? left / kd[g] : 1; } // running factories first, then people, then building sites
        double site = fmin(rk[CEMENT], fmin(rk[STEEL], rk[MACH]));
        // buy, make, pay
        double sold[G]; for (int g = 0; g < G; g++) { sold[g] = hd[g] * rh[g] + kd[g] * site; if (g == STEEL) sold[g] += war * rh[g]; }
        double pay = 0; for (int g = 0; g < G; g++) { double f = 1; for (int i = 0; i < G; i++) if (a[g][i] > 0) f = fmin(f, rr[i]); q[g] = plan[g] * f; pay += q[g] * lab[g] / prod * w; for (int i = 0; i < G; i++) sold[i] += a[g][i] * q[g]; }
        double cons = 0; for (int g = 0; g < G; g++) { cons += hd[g] * rh[g] * p[g]; unmet += hd[g] * (1 - rh[g]) * base[g]; want += hd[g] * base[g]; }
        H -= cons; F += cons; pay = fmin(pay, fmax(F, 0)); F -= pay; H += pay; double div = fmax(0, F - 60 * pay) / 60; F -= div; H += div;
        const double M = H + F; double cpi = 0, Q = 0; for (int g = 0; g < G; g++) cpi += share[g] * p[g] / base[g]; cpi /= cpi0; for (int g = 0; g < G; g++) Q += q[g] * base[g]; if (!d) outs = Q; outs += (Q - outs) / 365;
        target *= 1 + .025 / 365; double issue = R.money ? M * (R.money == 1 ? cl(.055 + .5 * log(target / cpi), 0, .15) : cl(.03 + .25 * (1 - cpi), 0, .06)) / 365 : 0; H += issue;                          // new money: growth, plus a little inflation
        incs += (pay + div + issue - incs) / 30; double emps = 0; for (int g = 0; g < G; g++) emps += q[g] * lab[g] / prod; emps /= pop;
        static double es; if (!d) es = .93; es += (emps - es) / 60; w *= 1 + ((R.money == 1 ? .025 + .015 : 0) + cl(.6 * (es - .93), -.04 - (R.money == 1 ? 0 : .06), .12)) / 365;
        for (int g = 0; g < G; g++) { const double bids = D[g], T = (R.make == 1 ? SHELF : 20) * avg[g];
            S[g] = fmax(0, S[g] - sold[g]) + q[g];
            if (R.price == 1) { avg[g] += (D[g] - avg[g]) / 60; const double full = c[g] * 1.15, cover = S[g] / (SHELF * avg[g] + 1e-9), aim = full * (1 + cl(EASE * (1 - cover), -.1, .1) + SCARE * cl((.4 - cover) / .4, 0, 1)); p[g] *= 1 + cl((aim / p[g] - 1) / LAG, -.003, cover < .4 ? .008 : .003); } // a resting place: cost plus a margin, pushed by how full the shelf is
            else { avg[g] += (D[g] - avg[g]) / 30; const double offer = fmax(0, S[g] - T), bid = bids + fmax(0, T - S[g]); double x = (bid - offer) / (bid + offer + 1e-9); press[g] = (press[g] * 7 + x) / 8; if (R.price == 2 && fabs(x) <= .05 && fabs(press[g]) <= .05) p[g] += (c[g] * 1.1 - p[g]) / 30; else if (fabs(x) > .05 && press[g] * x > 0) p[g] += fmax(p[g], base[g]) * press[g] / 33; p[g] = cl(p[g], base[g] / 4, base[g] * (R.price == 2 ? 4 : 10)); }
            lng[g] += (fmin(D[g], 1.5 * lng[g]) - lng[g]) / 365; pavg[g] += (p[g] - pavg[g]) / (R.price == 1 ? 90 : 180);
            K[g] += pipe[g][bt] - wear * K[g]; pipe[g][bt] = 0; { const double go = wait[g] / (R.invest == 1 ? SPREAD : 14) * site; wait[g] -= go; pipe[g][(bt + (int)build[g]) % 400] += go; }
            hist[d][g] = (float)p[g]; if (d > 365 && (p[g] <= base[g] / 4 * 1.001 || (R.price != 1 && p[g] >= base[g] * (R.price == 2 ? 3.99 : 9.99)))) pin++; if (d > 365) idle += 1 - q[g] / K[g]; }
        bt = (bt + 1) % 400; cpih[d] = (float)cpi; emp += emps / DAYS; outsum += Q; if (F < 0) broke = 1; if (!isfinite(cpi)) { r.broke = 1; return r; }
    }
    // how it felt: worst month, and how often a price turned round after moving a quarter or more
    for (int g = 0; g < G; g++) { double hi = hist[365][g], lo = hi; int dir = 0; for (int d = 365; d < DAYS; d++) { double x = hist[d][g]; if (d > 395) r.worstmonth = fmax(r.worstmonth, fabs(x / hist[d - 30][g] - 1));
            if (dir >= 0) { hi = fmax(hi, x); if (x < hi / 1.25) { r.swings++; r.sg[g]++; dir = -1; lo = x; } } if (dir <= 0) { lo = fmin(lo, x); if (x > lo * 1.25) { if (dir) r.swings++, r.sg[g]++; dir = 1; hi = x; } } }
        const int s = g == FUEL ? 6 * 365 : g == FISH ? 10 * 365 : 14 * 365; double b = hist[s - 1][g] / cpih[s - 1], m = 0; for (int d = s; d < s + 540; d++) m = fmax(m, hist[d][g] / cpih[d] / b); r.peak[g] = m; r.back[g] = hist[s + 730][g] / cpih[s + 730] / b; }
    r.swings /= G * (YEARS - 1) / 10.0; r.infl = pow(cpih[DAYS - 1] / cpih[365], 1.0 / (YEARS - 1)) - 1; r.pinned = pin / (G * (DAYS - 366)); r.idle = idle / (G * (DAYS - 366)); r.unmet = unmet / want; r.employ = emp; r.out = outsum / DAYS / out00; r.broke = broke; return r;
}
static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
int main(int n, char **v) {
    const char *nm[] = {"ALL NEW", "... with old prices", "... with old building", "... with fixed money", "... with old making"}; const Rules set[] = {{1,1,1,1},{0,1,1,1},{1,0,1,1},{1,1,0,1},{1,1,1,0}};
    if (n > 1 && !strcmp(v[1], "path")) { run(set[atoi(v[3])], (uint64_t)atoi(v[2]), 1, .4); for (int d = 0; d < DAYS; d += 182) { printf("%5.1f", d / 365.0); for (int g = 0; g < G; g++) printf(" %8.3f", hist[d][g] / hist[0][g]); printf("  cpi %.3f\n", cpih[d]); } return 0; }
    if (n > 1) { EASE = atof(v[1]); SCARE = atof(v[2]); LAG = atof(v[3]); SPREAD = atof(v[4]); ROOMY = atof(v[5]); SHELF = atof(v[6]); CLOSE = atof(v[7]); } if (getenv("SEED")) SEED = atoi(getenv("SEED")); if (getenv("FULL")) n = 8;
    const int only = n > 8 ? 1 : 5; if (only > 1) printf("%-24s %7s %7s %7s %7s %7s %7s %7s %7s | %s\n", "300 random worlds", "infl/yr", "worstmo", "swings", "pinned", "idle", "unmet", "output", "jobs", "calm swings | 95th: swings, worst month | broken | peak and 2 years later: fuel fish steel");
    for (int k = 0; k < only; k++) { enum { WW = 300 }; const int W = only > 1 ? WW : 50; static double x[16][WW]; double bad = 0, sg[G] = {0}; for (int i = 0; i < W; i++) { Res r = run(set[k], (uint64_t)i + 1 + SEED, 1, .4), q = run(set[k], (uint64_t)i + 1 + SEED, 0, .4); double y[15] = {r.infl, r.worstmonth, r.swings, r.pinned, r.idle, r.unmet, r.out, r.employ, q.swings, r.peak[FUEL], r.back[FUEL], r.peak[FISH], r.back[FISH], r.peak[STEEL], r.back[STEEL]}; for (int j = 0; j < 15; j++) x[j][i] = y[j]; bad += r.broke; for (int g = 0; g < G; g++) sg[g] += q.sg[g] / W / 1.9; }
        printf("%-24s", nm[k]); for (int j = 0; j < 15; j++) { qsort(x[j], W, 8, cmp); double m = x[j][W / 2]; if (j == 8) printf(" | %.2f | %.2f %.0f%% | %g |", m, x[2][W * 95 / 100], x[1][W * 95 / 100] * 100, bad); else if (j > 8) printf(" %.2f", m); else if (j == 2 || j == 6) printf(" %7.2f", m); else printf(" %6.1f%%", m * 100); } printf(" | calm, by good:"); for (int g = 0; g < G; g++) printf(" %.4s %.1f", NAME[g], sg[g]); puts(""); }
}

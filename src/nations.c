// One day in the life of 47 countries. Everything here was tried out in tools/world.c first; DESIGN.md says why each rule is there.
#include <math.h>
#include <string.h>
#include "nations.h"
#include "countries.h"
_Static_assert(COUNTRIES == NATIONS, "one list of countries");
#define N NATIONS
#define G GOODS
#define EACH_N(n) for (int n = 1; n < N; n++)
#define EACH_G(g) for (int g = 0; g < G; g++)
const char *const GOOD_NAME[G] = {"raw fish", "canned fish", "wheat", "bread", "fuel", "cement", "cotton", "clothes", "iron ore", "copper", "steel", "machines", "ammunition", "cars", "electronics"};
static const double RECIPE[G][G] = {[G_FISH][G_FUEL] = .1, [G_CAN][G_FISH] = 1.2, [G_WHEAT][G_FUEL] = .05, [G_BREAD][G_WHEAT] = 1, [G_CEMENT][G_FUEL] = .3, [G_COTTON][G_FUEL] = .05, [G_CLOTHES][G_COTTON] = 1, [G_ORE][G_FUEL] = .1, [G_COPPER][G_FUEL] = .1,
    [G_STEEL][G_ORE] = 2, [G_STEEL][G_FUEL] = 1, [G_MACH][G_STEEL] = 2, [G_MACH][G_COPPER] = 1, [G_AMMO][G_STEEL] = .5, [G_AMMO][G_COPPER] = .5, [G_CARS][G_STEEL] = 2, [G_CARS][G_MACH] = 1, [G_ELEC][G_COPPER] = 2};
static const double WORK[G] = {1, .4, .8, .4, .5, .6, 1, 3, .4, .8, 1, 4, 1.5, 5, 8};              // days of work in one
static const double HARD[G] = {[G_STEEL] = .3, [G_MACH] = .5, [G_AMMO] = .3, [G_CARS] = .7, [G_ELEC] = 1}; // how much a poor country struggles with it
static const double SHELF[G] = {8, 60, 60, 6, 45, 45, 60, 60, 45, 45, 45, 45, 60, 45, 45};         // days of sales an owner likes to have
static const double KEEP[G] = {3, .3, .5, 5, .4, .5, .4, .4, .35, .3, .3, .35, .35, .4, .5};       // what keeping it for a year costs, as a share of its price
static const double ROT[G] = {[G_FISH] = .15, [G_BREAD] = .25, [G_WHEAT] = .0004};                 // lost each day, of what lies there too long (wheat: of all)
static const double FREIGHT[G] = {-1, .08, .1, -1, .1, .3, .08, .06, .15, .07, .08, .04, .05, .05, .02}; // below 0: cannot be shipped
static const int DAYS_TO_BUILD[G] = {60, 90, 60, 60, 240, 150, 60, 120, 240, 240, 270, 240, 180, 270, 270};
static const double KIT[G] = {[G_CEMENT] = .3, [G_STEEL] = .3, [G_MACH] = .4};                     // what a factory is built from, by value
static const double ARMY[G] = {[G_CAN] = .08, [G_CLOTHES] = .07, [G_FUEL] = .15, [G_AMMO] = .2, [G_STEEL] = .15, [G_MACH] = .1, [G_CARS] = .1, [G_ELEC] = .15}, PUBLIC[G] = {[G_CEMENT] = .45, [G_STEEL] = .3, [G_MACH] = .1, [G_FUEL] = .1, [G_ELEC] = .05};
static const double BASKET[G] = {[G_CAN] = .12, [G_BREAD] = .16, [G_CLOTHES] = .2, [G_FUEL] = .15, [G_CEMENT] = .07, [G_CARS] = .15, [G_ELEC] = .15};
static const int FOOD[2] = {G_CAN, G_BREAD}; // nobody eats raw fish: it goes into cans
static const double FRONT[G] = {[G_CAN] = .13, [G_BREAD] = .1, [G_CLOTHES] = .07, [G_FUEL] = .2, [G_AMMO] = .2, [G_STEEL] = .12, [G_MACH] = .08, [G_CARS] = .07, [G_ELEC] = .03}; // what an army that fights uses up: more food and fuel
#define WEAR (.08 / 365)
#define MARGIN 1.15
#define TAX .2
#define DEAL 180.    // days to change supplier
#define SPARE .75    // how full a factory likes to be
#define GROW .05     // how much more a year they plan for
#define SITE 90.     // days to start what was decided
#define REFILL .25
#define YIELD .015   // mines and farms give more each year, and more again when it pays
#define FIND .04
#define BOMB .12     // of all factories, in a year of war
#define AT_SEA 2.    // freight is this much dearer to a country at war
#define ARMS .55     // of what the state spends in a war
#define EAT .08      // what one of them eats in a day
#define RATION .25   // an army of the usual size eats this much on top, as a share of what its people eat. Twice the army, twice as much
#define STARVE .004  // of its strength an army loses in a day without any food
#define BOND .5      // of what the country earns in a day, borrowed from its people for the war
#define SHIFT .12    // more hours are worked in a war
#define CALM 50      // days until the next war, at most, after the first 20
#define MOVE .05     // of those without work, in a year
static double cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static double rnd(Nations *w) { uint64_t s = w->dice; s ^= s << 13; s ^= s >> 7; s ^= s << 17; w->dice = s; return (double)(s >> 11) / 9007199254740992.0; }
static double pick3(double x) { return 1 / (x * x * x); } // twice as dear: an eighth of the orders

// The same for every world, so worked out once: what goes into one of everything, the price of it when all is calm, a factory's parts, and how far apart the countries are.
static double need[G][G], base[G], kit[G][G], far_[N][N]; static int ready;
static void tables(void) {
    if (ready) return; ready = 1; EACH_G(g) { base[g] = 1; EACH_G(i) need[g][i] = RECIPE[g][i]; }
    for (int k = 0; k < 60; k++) EACH_G(g) { double x = WORK[g] + .024 * base[g]; EACH_G(i) x += need[g][i] * base[i]; base[g] = (x + base[g] * .8 * .08 / .85) * MARGIN; }
    EACH_G(g) { need[g][G_FUEL] += .02 * base[g] / base[G_FUEL]; need[g][G_CARS] += .004 * base[g] / base[G_CARS]; } EACH_G(g) EACH_G(i) kit[g][i] = KIT[i] > 0 ? .8 * 365 * base[g] * KIT[i] / base[i] : 0; // everything also needs a little fuel and truck to move
    for (int i = 0; i < N; i++) for (int j = 0; j < i; j++) { const Country *p = COUNTRY + i, *q = COUNTRY + j; const double k = M_PI / 180, c = sin(p->lat * k) * sin(q->lat * k) + cos(p->lat * k) * cos(q->lat * k) * cos((p->lon - q->lon) * k); far_[i][j] = far_[j][i] = .6 + 1.2 * acos(cl(c, -1, 1)) / M_PI; }
}
static int from_the_ground(int g) { return g == G_FISH || g == G_WHEAT || g == G_COTTON || g == G_FUEL || g == G_ORE || g == G_COPPER; }

static void shopping(const Nation *a, double spend, double *hd) { // what the people want to buy with this much money
    const double y = spend / a->people / a->cost; double t[2], sum = 0, pf = 0; static const double TASTE[2] = {.4, .6};
    memset(hd, 0, sizeof(double) * G); for (int k = 0; k < 2; k++) { const double r = base[FOOD[k]] / a->p[FOOD[k]]; t[k] = TASTE[k] * r * r; sum += t[k]; } for (int k = 0; k < 2; k++) { t[k] /= sum; pf += t[k] * a->p[FOOD[k]]; } // the cheaper food sells more
    const double eat = fmin(EAT * a->people * (1 + .25 * cl(y - .3, 0, 1)), .65 * spend / pf); for (int k = 0; k < 2; k++) hd[FOOD[k]] = eat * t[k];
    const double rest = spend - eat * pf, r = fmin(y, 5), v[G] = {[G_CLOTHES] = .3, [G_FUEL] = .25, [G_CEMENT] = .1, [G_STEEL] = .02, [G_CARS] = .15 * pow(r, .7), [G_ELEC] = .15 * pow(r, .8)}; double all = 0;
    EACH_G(g) all += v[g]; EACH_G(g) if (v[g] > 0) hd[g] = rest * v[g] / all / a->p[g];
}

// ---- the start ----
static void begin(Nations *w) { // a first guess at who makes what. Their own history sorts out the rest
    static double wants[N][G]; double world[G] = {0}, all = 0;
    EACH_N(n) { Nation *x = &w->of[n]; const Country *c = &COUNTRY[n]; x->people = 500 + 2500 * sqrt(c->people / 1650.0); x->skill = .3 * pow(1.6 / .3, (c->skill - 1) / 4.0) * (.95 + .1 * rnd(w)); x->grows = .01 + .025 * rnd(w) + .015 * (x->skill < .6); x->wage = x->skill; x->cost = 1; EACH_G(g) x->able[g] = 1; memcpy(x->p, base, sizeof base);
        x->income = x->people * x->wage * .93 * 1.1; double hd[G], q[G]; shopping(x, x->income * (1 - TAX), hd); EACH_G(g) q[g] = wants[n][g] = hd[g] + x->income * (.7 * .03 * ARMY[g] + .1 * PUBLIC[g]) / base[g];
        for (int k = 0; k < 80; k++) EACH_G(i) { double y = wants[n][i]; EACH_G(g) y += (need[g][i] + kit[g][i] * WEAR / .85) * q[g]; q[i] = y; } double l = 0; EACH_G(g) l += WORK[g] / x->skill * q[g]; const double sc = x->people * .85 / l; EACH_G(g) { wants[n][g] = q[g] * sc; world[g] += wants[n][g]; } }
    EACH_G(g) if (from_the_ground(g)) { double v[N], sum = 0; EACH_N(n) { const Country *c = &COUNTRY[n]; v[n] = g == G_FISH ? wants[n][g] * (1 + 3 * rnd(w)) : g == G_WHEAT ? w->of[n].people * c->wheat : g == G_COTTON ? w->of[n].people * c->cotton : sqrt(g == G_FUEL ? c->fuel : g == G_ORE ? c->iron : c->copper); sum += v[n]; } EACH_N(n) w->of[n].max[g] = g == G_FISH ? v[n] * 2 : v[n] / sum * world[g] * 4; }
    EACH_N(n) { Nation *x = &w->of[n]; x->land = (x->max[G_WHEAT] + x->max[G_COTTON]) * .7; EACH_G(g) { const int raw = from_the_ground(g); if (!raw) x->max[g] = 1e18; double can = wants[n][g]; if (raw && g != G_FISH) { double s = 0; EACH_N(m) s += w->of[m].max[g]; can = world[g] * x->max[g] / s; }
        x->out[g] = can; x->K[g] = fmin(can / (SPARE / (1 + GROW * (DAYS_TO_BUILD[g] + 365) / 365)), x->max[g]); x->avg[g] = x->lng[g] = x->avgh[g] = wants[n][g]; x->S[g] = 1.5 * SHELF[g] * wants[n][g]; x->pavg[g] = x->land_p[g] = x->home[g] = base[g]; x->c[g] = base[g] / MARGIN; for (int t = 0; t < DAYS_TO_BUILD[g] / 7; t++) x->pipe[g][t] = .03 / 365 * 7 * x->K[g]; }
        x->homes = 40 * x->income; x->firms = 90 * x->income; x->state = 20 * x->income; x->work = .93; x->taxes = TAX * x->income; x->guns = x->income * 60 * (.5 + rnd(w)); all += x->homes + x->firms + x->state; }
    w->money = all; w->target = 1;
}

// ---- wars ----
static void tell(Nations *w, int what, int a, int b, int why) { memmove(w->tale + 1, w->tale, sizeof(Tale) * (TALES - 1)); w->tale[0] = (Tale){(uint8_t)what, (uint8_t)a, (uint8_t)b, (uint8_t)why, w->day}; w->ntale++; }
static int short_of(const Nations *w, int a, int b) { // what a buys abroad and b has a lot of
    static const int ORE_[4] = {G_FUEL, G_ORE, G_COPPER, G_WHEAT}; int best = -1; double most = .25; for (int k = 0; k < 4; k++) { const int g = ORE_[k]; const Nation *x = &w->of[a], *y = &w->of[b]; const double lack = x->buys[g] / fmax(x->avg[g], 1e-9), rich = cl(y->K[g] / fmax(y->avgh[g], 1e-9) - 1, 0, 1), v = lack * rich; if (v > most) most = v, best = k; } return best;
}
static void start_war(Nations *w, War *e) { // the likeliest pair: close, uneven, with something to win or an old grudge
    double sum = 0; int a = 0, b = 0, why = 0; static const double WORTH[WHYS] = {3, 2, 2, 1.5, 3, .5}; uint8_t busy[N] = {0}; for (int k = 0; k < WARS; k++) if (w->war[k].on) busy[w->war[k].by] = busy[w->war[k].at] = 1;
    EACH_N(i) EACH_N(j) if (i != j && !busy[i] && !busy[j]) { const double near = pow(cl(1.15 - (far_[i][j] - .6) / .5, 0, 1), 3), edge = w->of[i].guns / fmax(w->of[j].guns, 1e-9); if (near <= 0 || edge < .8) continue; int r = short_of(w, i, j); if (r < 0) r = w->grudge[i][j] ? WHY_GRUDGE : WHY_WEAK; if (r == WHY_WEAK && edge < 2) continue;
        const double v = near * WORTH[r] * fmin(edge, 3); sum += v; if (rnd(w) * sum < v) a = i, b = j, why = r; }
    if (!a) { e->until = w->day + 60; return; } *e = (War){1, (uint8_t)a, (uint8_t)b, (uint8_t)why, w->day, w->day + (int)(365 * (.5 + 1.8 * rnd(w))), {0, 0}}; tell(w, TALE_WAR, a, b, why);
}
static void end_war(Nations *w, War *e) { // the one with more left wins, and the loser pays
    Nation *a = &w->of[e->by], *b = &w->of[e->at]; const double edge = a->guns / fmax(b->guns, 1e-9); const int won = edge > 1.3 ? e->by : edge < 1 / 1.3 ? e->at : 0, lost = won == e->by ? e->at : e->by;
    if (won) { double *from = &w->of[lost].state, pay = fmax(0, *from) * .5; *from -= pay; w->of[won].state += pay; tell(w, TALE_WON, won, lost, e->why); } else tell(w, TALE_TRUCE, e->by, e->at, e->why);
    if (won) w->grudge[lost][won] = 1; e->on = 0; e->until = w->day + 20 + (int)(CALM * rnd(w));
}
static void wars(Nations *w, int *fights) {
    memset(fights, 0, sizeof(int) * N); if (w->day < 4 * 365) return;
    for (int k = 0; k < WARS; k++) { War *e = &w->war[k]; if (e->on) { Nation *a = &w->of[e->by], *b = &w->of[e->at]; const double la = fmin(a->guns, .0022 * b->guns), lb = fmin(b->guns, .0022 * a->guns); a->guns -= la; b->guns -= lb; e->lost[0] += (float)la; e->lost[1] += (float)lb; // each side shoots with what it has
            if (w->day >= e->until || a->guns < .25 * b->guns || b->guns < .25 * a->guns) end_war(w, e); } else if (w->day >= e->until) start_war(w, e);
        if (e->on) fights[e->by]++, fights[e->at]++; }
}

// ---- one day ----
typedef struct { double all[N][G], people[N][G], works[N][G], sites[N][G], state[N][G], arms[N][G], abroad[N][G], plan[N][G], mend[N][G]; float order[N][N][G]; } Today; // who wants what
static void trade(Nations *w, Today *t, const int *fights, int g) { // Orders abroad. A country buys only for itself, never to sell on, and a maker who is sold out says so, so an order counts once
    const int ships = FREIGHT[g] >= 0, first = !w->day; double left[N] = {0}, ask[N] = {0}; static double at[N][N], lure[N][N], v[N][N];
    EACH_N(i) { const double price = w->of[i].c[g] * MARGIN * w->of[i].p[g] / w->of[i].home[g]; EACH_N(j) at[i][j] = price * (1 + fmax(0, FREIGHT[g]) * far_[i][j] * (fights[i] || fights[j] ? AT_SEA : 1)); }
    EACH_N(i) { float *deal = &w->deal[i][0][g]; const double K = w->of[i].K[g]; EACH_N(j) { float *q = deal + j * G; *q = first ? (float)at[i][j] : *q + (float)((at[i][j] - *q) / DEAL); lure[i][j] = ships && i != j && K > 0 ? pick3(*q / base[g]) : 0; } }
    EACH_N(j) { Nation *x = &w->of[j]; const double T = SHELF[g], full = x->S[g] / (T * x->lng[g] + 1e-9), refill = REFILL + (1 - REFILL) * fmax(cl((.5 - full) / .3, 0, 1), cl(x->p[g] / x->home[g] - 1.3, 0, 1)), X = fmax(0, x->avgh[g] + refill * x->lng[g] - (x->S[g] + fmax(0, x->onway[g] - SEA_DAYS * x->buys[g])) / T * refill); double sum = 0, cost = 0, own = 1;
        EACH_N(i) { const double k = w->of[i].K[g] * lure[i][j]; sum += k; cost += k * at[i][j]; }
        if (sum > 0) { cost /= sum; x->land_p[g] += (cost - x->land_p[g]) / 30; if (x->max[g] > 0) { x->mine[g] = first ? x->c[g] * MARGIN : x->mine[g] + (x->c[g] * MARGIN - x->mine[g]) / DEAL; x->theirs[g] = first ? cost : x->theirs[g] + (x->land_p[g] - x->theirs[g]) / DEAL; const double k = 1.5 * pick3(x->mine[g]); own = k / (k + pick3(x->theirs[g])); } else own = 0; }
        const double can = x->K[g] * x->able[g], self = fmin(X * own, can), mix = X > 0 ? self / fmax(X, 1e-9) : own; t->plan[j][g] = self; left[j] = can - self; ask[j] = sum > 0 ? fmin(X - self, fmax(0, x->firms) * .03 / cost) : 0; x->buys[g] -= x->buys[g] / 30; x->want[g] = X * own;
        x->home[g] += ((mix * x->c[g] * MARGIN + (1 - mix) * x->land_p[g] * 1.08) - x->home[g]) / 15; }
    if (ships) for (int turn = 0; turn < 5; turn++) { double sum[N] = {0}, some = 0; EACH_N(i) { const double k = left[i] > 1e-9 ? turn ? left[i] : w->of[i].K[g] : 0; EACH_N(j) { v[i][j] = k * lure[i][j]; sum[j] += v[i][j]; } } EACH_N(j) { sum[j] = sum[j] > 0 ? ask[j] / sum[j] : 0; some += ask[j]; } if (some < 1e-9) break;
        EACH_N(i) { double total = 0; EACH_N(j) { v[i][j] *= sum[j]; total += v[i][j]; } if (!turn) w->of[i].want[g] += total; if (total <= 0) continue; const double f = total > left[i] ? left[i] / total : 1; EACH_N(j) { const double y = v[i][j] * f; t->order[i][j][g] += (float)y; ask[j] -= y; } left[i] = fmax(0, left[i] - total * f); } }
    EACH_N(i) EACH_N(j) { const double y = t->order[i][j][g]; t->abroad[i][g] += y; w->of[j].buys[g] += y / 30; }
    EACH_N(j) { Nation *x = &w->of[j]; const double y = fmin(left[j], fmax(0, ask[j])), none = cl((fmax(0, ask[j]) - y) / fmax(x->lng[g], 1e-9), 0, 1); t->plan[j][g] += y; x->none[g] += (none - x->none[g]) / 30; x->out[g] += (x->want[g] - x->out[g]) / 365; } // sold out everywhere: make it at home if you can
}
static void feed(const Nation *x, double *arms, double most) { // an army at war eats first: by how many people there are and how big it is, and at most half its money. The rest of the money buys the rest
    const double eats = EAT * x->people * RATION * cl(x->guns / fmax(x->income * 60, 1e-9), .3, 3); double more = 0, other = 0; for (int k = 0; k < 2; k++) { const int g = FOOD[k]; const double want = fmin(eats / 2, most / 4 / x->p[g]); if (want > arms[g]) more += (want - arms[g]) * x->p[g], arms[g] = want; }
    EACH_G(g) if (g != G_CAN && g != G_BREAD) other += arms[g] * x->p[g]; if (more > 0 && other > 0) { const double left = fmax(0, 1 - more / other); EACH_G(g) if (g != G_CAN && g != G_BREAD) arms[g] *= left; }
}
static double officials(const Nation *x, int war) { return x->taxes * (war ? ARMS * .3 + (.7 - ARMS) * .2 + .3 : .2 * .3 + .45 * .2 + .35); } // what the state pays in wages
static void work(Nations *w, Today *t, int n, int war) { // how much each factory makes, who works there, what is repaired and what new ones are started
    Nation *x = &w->of[n]; double *plan = t->plan[n];
    EACH_G(g) { plan[g] = fmin(x->K[g], plan[g] + t->abroad[n][g]); double mat = 0; EACH_G(i) mat += need[g][i] * x->p[i]; if (x->p[g] < mat) plan[g] = 0; else if (x->p[g] < x->c[g]) plan[g] *= (x->p[g] - mat) / (x->c[g] - mat + 1e-9); }
    double all = 0, here = 0; const double st = x->state > 0 ? officials(x, war) / x->wage : 0, men = fmax(.2 * x->people, x->people * (war ? .98 + SHIFT : .98) - st); EACH_G(g) { const double l = WORK[g] / x->skill * plan[g]; all += l; if (FREIGHT[g] < 0) here += l; } // short of workers: first what can't come by ship, then the rest
    const double lf1 = here > men ? men / here : 1, lf2 = fmin(1, fmax(0, men - here) / fmax(all - here, 1e-9)); EACH_G(g) { const double lf = FREIGHT[g] < 0 ? lf1 : lf2; plan[g] *= lf; x->able[g] += ((lf < 1 ? fmax(.02, lf * x->able[g]) : fmin(1, x->able[g] * 1.2)) - x->able[g]) / 10; }
    EACH_G(g) { t->mend[n][g] = x->K[g] * .8 < x->out[g] || x->K[g] < 1.2 * plan[g] ? WEAR * x->K[g] : 0; EACH_G(i) t->works[n][i] += need[g][i] * plan[g] + kit[g][i] * t->mend[n][g]; } // repairs come first, except for factories nobody needs
    double room = 1; EACH_G(i) if (KIT[i] > 0) room = fmin(room, cl((x->S[i] / (SHELF[i] * x->lng[i] + 1e-9) - .3) / .4, 0, 1));
    if (w->day % 7 == 0 && x->firms > 0) EACH_G(g) if (x->max[g] > 0) { double full = 0, onway = x->wait[g]; EACH_G(i) full += kit[g][i] * x->p[i]; for (int k = 0; k < SITE_WEEKS; k++) onway += x->pipe[g][k]; // new factories, once a week: what sells in a year, less what is already being built
        double wanted = x->out[g] * (1 + GROW * (DAYS_TO_BUILD[g] + 365) / 365) / SPARE, most = x->max[g]; if (g == G_WHEAT || g == G_COTTON) most = fmin(most, fmax(0, x->land - x->K[g == G_WHEAT ? G_COTTON : G_WHEAT])); wanted = fmin(wanted, most);
        const double gain = fmax(x->pavg[g], x->home[g]) - x->c[g], add = cl((wanted - x->K[g] - onway) / 26, 0, fmax(x->K[g] * .01, wanted * .003)) * cl((gain * 365 / full - .03) / .1, 0, 1); x->wait[g] += fmin(add, x->firms * .02 / full) * (x->S[g] < .7 * SHELF[g] * x->lng[g] ? fmax(room, .5) : room); } // the better it pays, the more they build; no sudden yes or no
    EACH_G(g) EACH_G(i) t->sites[n][i] += x->wait[g] / SITE * kit[g][i];
}
static void shops(Nations *w, Today *t, int n, const int *fights) { // hand out what is on the shelves: running factories, then people, then everyone else together. Then wages, taxes, ships and prices
    Nation *x = &w->of[n]; const int d = w->day, war = fights[n]; double rf[G], rh[G], ro[G], sold[G], used[G] = {0}, pay = 0, jobs = 0, cons = 0, gov = 0, sent = 0; const double *hd = t->people[n], *fd = t->works[n], *bd = t->sites[n], *gd = t->state[n], *ex = t->abroad[n], *plan = t->plan[n], *D = t->all[n];
    EACH_G(g) { double left = x->S[g]; rf[g] = fd[g] > left ? left / fd[g] : 1; left = fmax(0, left - fd[g] * rf[g]); rh[g] = hd[g] > left ? left / hd[g] : 1; left = fmax(0, left - hd[g] * rh[g]); const double y = bd[g] + gd[g] + ex[g]; ro[g] = y > left ? left / y : 1; t->all[n][g] = fd[g] + hd[g] + y; }
    const double site = fmin(ro[G_CEMENT], fmin(ro[G_STEEL], ro[G_MACH])), fixed = fmin(rf[G_CEMENT], fmin(rf[G_STEEL], rf[G_MACH]));
    EACH_G(g) { sold[g] = hd[g] * rh[g] + bd[g] * site + gd[g] * ro[g]; cons += hd[g] * rh[g] * x->p[g]; gov += gd[g] * ro[g] * x->p[g]; x->guns += t->arms[n][g] * ro[g] * base[g]; } x->guns -= x->guns * WEAR * (war ? 4 : 1); if (war) { double ate = 0, all = 0; for (int k = 0; k < 2; k++) all += t->arms[n][FOOD[k]], ate += t->arms[n][FOOD[k]] * ro[FOOD[k]]; if (all > 0) x->guns -= x->guns * STARVE * (1 - fmin(ate / all, 1)); } // hungry soldiers don't heal
    EACH_G(g) { double f = 1; EACH_G(i) if (need[g][i] > 0) f = fmin(f, i == G_CARS && g != G_CARS ? .5 + .5 * rf[i] : rf[i]); x->q[g] = plan[g] * f; const double l = x->q[g] * WORK[g] / x->skill; jobs += l; pay += l * x->wage; EACH_G(i) used[i] += fmin(need[g][i] * x->q[g], need[g][i] * plan[g] * rf[i]); }
    EACH_G(g) { const double m = t->mend[n][g] * fixed; x->K[g] -= WEAR * x->K[g] - m; EACH_G(i) used[i] += kit[g][i] * m; }
    EACH_G(g) if (ex[g] > 0) { const double price = x->c[g] * MARGIN * x->p[g] / x->home[g]; EACH_N(j) { const double go = t->order[n][j][g] * ro[g]; float *flow = &w->flow[n][j][g]; *flow += ((float)go - *flow) / 30; if (go <= 0) continue; // ships leave, and are paid for when they do
        const double v = go * price * (1 + FREIGHT[g] * far_[n][j] * (war || fights[j] ? AT_SEA : 1)); w->of[j].firms -= v; sent += v; sold[g] += go; w->of[j].sea[g][d % SEA_DAYS] += go; w->of[j].onway[g] += go; } } else EACH_N(j) w->flow[n][j][g] *= 29 / 30.f;
    x->homes -= cons; x->state -= gov; x->firms += cons + gov + sent; pay = fmin(pay, fmax(x->firms, 0)); x->firms -= pay; const double owners = fmax(0, x->firms - 80 * pay) / 60; x->firms -= owners; const double offices = fmin(fmax(0, x->state) * .1, officials(x, war)); x->state -= offices; const double gross = pay + owners + offices, tax = TAX * gross; x->homes += gross - tax; x->state += tax;
    x->taxes += (tax - x->taxes) / 60; x->income += (gross - tax - x->income) / 30; jobs = (jobs + offices / x->wage) / x->people; x->work += (jobs - x->work) / 60; x->wage *= 1 + fmax(0, .025 + x->grows + .6 * (x->work - .93)) / 365; // nobody takes a pay cut
    double cost = 0; const int week = d / 7;
    EACH_G(g) { const double T = SHELF[g] * x->lng[g]; sold[g] += used[g]; x->S[g] = fmax(0, x->S[g] - sold[g]) + x->q[g]; double *in = &x->sea[g][(d + 1) % SEA_DAYS]; x->S[g] += *in; x->onway[g] -= *in; *in = 0; x->S[g] -= g == G_WHEAT ? ROT[g] * x->S[g] : ROT[g] * fmax(0, x->S[g] - SHELF[g] * x->avg[g]);
        x->avg[g] += (D[g] - x->avg[g]) / 60; x->avgh[g] += (D[g] - ex[g] - x->avgh[g]) / 60; x->lng[g] += (fmin(D[g], 1.5 * x->lng[g] + 1e-6) - x->lng[g]) / 365; x->most[g] = fmax(D[g], x->most[g] * (1 - .2 / 365));
        // The price. It goes home to what the thing costs; empty shelves and full order books push it up, and a full shelf costs money to keep.
        const double cover = x->S[g] / (T + 1e-9), extra = fmax(0, x->S[g] / fmax(fmax(x->avg[g], x->lng[g]), 1e-9) - SHELF[g]), over = x->K[g] > 0 ? x->want[g] / fmax(x->K[g] * x->able[g], 1e-9) - 1 : 0, busy = D[g] / (x->most[g] + 1e-9);
        const double up = .002 * cl(busy / .4, 0, 1) * fmax(cl(1 - cover / .3, 0, 1) * cl(x->none[g] * 5, 0, 1), cl(over, 0, 1)), down = .01 * (x->K[g] > 0 ? 1 - cl(5 * over, 0, 1) : 1) * fmax(cl((cover - .4) / .6, 0, 1), fmax(1 - cl(busy / .2, 0, 1), 1 - cl(5 * fmax(x->none[g], over), 0, 1)));
        x->tight[g] = fmax(0, x->tight[g] + up - down); const double aim = x->home[g] * exp(x->tight[g]) * (cover > 1 ? exp(-KEEP[g] * extra / 365) : 1 + .147 * (1 - cover) + .51 * cl((.4 - cover) / .4, 0, 1)); x->p[g] += (aim - x->p[g]) / 45; x->pavg[g] += (x->p[g] - x->pavg[g]) / 90;
        if (d % 7 == 0) { x->K[g] += x->pipe[g][week % SITE_WEEKS]; x->pipe[g][week % SITE_WEEKS] = 0; } const double go = x->wait[g] / SITE * site; x->wait[g] -= go; x->pipe[g][(week + DAYS_TO_BUILD[g] / 7 + 1) % SITE_WEEKS] += go; cost += BASKET[g] * x->p[g] / base[g]; }
    x->cost = cost; const double y = x->income / x->people / cost; x->slow += ((d ? x->slow : y) == 0 ? y : (y - x->slow) / 365);
}
void nations_day(Nations *w) {
    static Today today; Today *t = &today; memset(t, 0, sizeof *t); tables(); int fights[N]; wars(w, fights);
    EACH_N(n) { Nation *x = &w->of[n]; x->people *= 1 + .01 / 365; x->skill *= 1 + x->grows / 365; const int war = fights[n];
        EACH_G(g) { if (war) x->K[g] *= 1 - BOMB / 365; if (x->max[g] > 0 && x->max[g] < 1e17 && g != G_FISH) x->max[g] *= 1 + (YIELD + FIND * cl(x->p[g] / (x->c[g] * MARGIN) - 1, 0, 2)) / 365; } // people look for more when it pays; the sea has only so many fish
        x->land *= 1 + (YIELD + FIND * cl(fmax(x->p[G_WHEAT] / x->c[G_WHEAT], x->p[G_COTTON] / x->c[G_COTTON]) / MARGIN - 1, 0, 2)) / 365;
        EACH_G(g) { const double full = x->max[g] < 1e17 ? x->K[g] / fmax(x->max[g], 1e-9) : 0; double y = WORK[g] * (1 + full * full * full) * x->wage / (x->skill > 1 || HARD[g] == 0 ? x->skill : pow(x->skill, 1 + .6 * HARD[g])); EACH_G(i) y += (need[g][i] + kit[g][i] * WEAR / .85) * x->p[i]; x->c[g] = y; x->noise[g] = x->noise[g] * .9 + .1 * (2 * rnd(w) - 1); } // what one costs today
        shopping(x, cl(x->income + (x->homes - 40 * x->income) / 90, 0, fmax(0, x->homes) * .2), t->people[n]); EACH_G(g) t->people[n][g] *= 1 + x->noise[g];
        const double bond = war ? fmin(BOND * x->income, .01 * fmax(0, x->homes)) : 0; x->homes -= bond; x->state += bond; /* a war is paid with borrowed money */ const double purse = cl(x->taxes + (x->state - 20 * x->taxes) / 60, 0, fmax(0, x->state) * .2), arm = purse * (war ? ARMS : .2) + bond / .7, pub = purse * (war ? .7 - ARMS : .45); EACH_G(g) { t->arms[n][g] = arm * .7 * (war ? FRONT[g] : ARMY[g]) / x->p[g]; } if (war) feed(x, t->arms[n], arm * .7); EACH_G(g) { t->state[n][g] = t->arms[n][g] + pub * .8 * PUBLIC[g] / x->p[g]; } } // the rest of the purse is wages
    EACH_G(g) trade(w, t, fights, g); EACH_N(n) work(w, t, n, fights[n]); EACH_N(n) shops(w, t, n, fights);
    double out = 0, room = 0, in[N], go[N], Y = 0, M = 0, c = 0; EACH_N(n) { const Nation *x = &w->of[n]; go[n] = w->day > 365 ? x->people * MOVE * cl(.9 - x->work, 0, 1) / 365 : 0; in[n] = cl(x->work - .93, 0, 1) * x->income / x->cost; room += in[n]; out += go[n]; } if (room > 0) EACH_N(n) w->of[n].people += out * in[n] / room - go[n]; // people without work move to where there is some
    EACH_N(n) { const Nation *x = &w->of[n]; Y += x->income; M += x->homes + x->firms + x->state; c += x->cost * x->income; } c /= Y; if (w->day == 4 * 365) w->target = c; w->target *= 1 + .025 / 365; // one world bank: money grows with what is made, plus a little, shared out by income
    const double issue = M * fmax(0, .05 + (w->day > 4 * 365 ? .5 * log(w->target / c) : 0)) / 365; EACH_N(n) w->of[n].homes += issue * w->of[n].income / Y; w->money = M + issue; w->issued += issue; w->day++;
}
void nations_start(Nations *w, uint64_t seed, int years) { memset(w, 0, sizeof *w); w->dice = seed * 0x9E3779B97F4A7C15ull + 1; for (int i = 0; i < 9; i++) rnd(w); tables(); begin(w); for (int d = 0; d < years * 365; d++) nations_day(w); w->made = 1; }
double nations_price(int g) { tables(); return base[g]; }
void nations_cans(Nations *w) { // a game from when people ate raw fish: the fisheries they need now have stood there all along
    EACH_N(n) { Nation *x = &w->of[n]; double *const all[] = {x->K, x->S, x->avg, x->lng, x->avgh, x->out, x->q, x->buys, x->want}; for (int k = 0; k < (int)(sizeof all / sizeof *all); k++) all[k][G_CAN] *= 2.4; for (int d = 0; d < SEA_DAYS; d++) x->sea[G_CAN][d] *= 2.4; x->onway[G_CAN] *= 2.4; }
}
int nations_eats_war(int g) { return g == G_CAN || g == G_WHEAT || g == G_BREAD || g == G_FUEL || g == G_STEEL || g == G_MACH || g == G_AMMO; } // what keeps an army going: food first, then supplies
void nations_supply(Nations *w, int i, int g, double kg) { if (!nations_eats_war(g)) return; for (int k = 0; k < WARS; k++) if (w->war[k].on && (w->war[k].by == i || w->war[k].at == i)) { w->of[i].guns += kg / 1000 * w->of[i].p[g]; return; } } // you sold it to a country at war: its army heals by what it is worth there
static double by_sea(int g) { return FREIGHT[g] < 0 ? .12 : FREIGHT[g]; } // countries don't send each other fresh food, but your market does
double nations_pays(const Nations *w, int i, int g) { tables(); return w->of[i].p[g] / (1 + by_sea(g) * far_[0][i]); } // what is left of their price once it has come by ship from you
double nations_asks(const Nations *w, int i, int g) { tables(); return w->of[i].p[g] * (1 + by_sea(g) * far_[0][i]); } // what it costs you, brought to your harbour
double nations_far(int i) { tables(); return far_[0][i]; } // .6 next door, 1.8 on the other side of the Earth
float nations_skill(const Nation *x) { return (float)fmin(fmax(x->skill / 2.3, 0), .99); } // the part of the people who have been to school
float nations_sells(const Nations *w, int c) { const Nation *x = &w->of[c]; if (x->income <= 0) return 0; double all = 0; EACH_G(g) for (int j = 1; j < N; j++) if (j != c) all += (double)w->flow[c][j][g] * nations_price(g); return (float)(all * nations_gdp(x) * COUNTRY[c].people * 1e6 / x->income); } // dollars a year from abroad: their money in dollars, where all they earn is their GDP
float nations_gdp(const Nation *x) { return x->slow > 0 ? (float)(25500 * x->slow * x->slow) : 0; } // income in dollars. The curve puts the poorest at $850 and the richest near $90,000 when you start: fish alone never gets you far, factories do
void nations_passed(Nations *w, int who, int place) { tell(w, TALE_PASSED, who, place, 0); }

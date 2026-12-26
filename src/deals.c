// Orders from abroad. Every offer comes from a real country out there, at its own price and a bit more because it is in a hurry.
#include "game.h"
#include "countries.h"
#include "noise.h"
#include <math.h>
#include <string.h>

static uint32_t roll(State *s, uint32_t n) { return hash2((int)++s->world.trade.dice, 77, s->world.seed * 131 + 9) % n; }
static int fights(const Nations *n, int i) { for (int w = 0; w < WARS; w++) if (n->war[w].on && (n->war[w].by == i || n->war[w].at == i)) return 1; return 0; }
static void tell(State *s, int what, int64_t how) { play_news(&s->world.play, what, how); }
// ---- wars ---- grudge[who][0]: this country hunts your ships. grudge[0][who]: what you delivered to this country in its war, in tens of thousands of dollars
#define HUNTED 5  // one ship in so many is sunk while a country hunts you
#define WAR_PAYS 1.3 // what a country at war adds to an order
#define THANKS 4  // the winner pays you this part of what you delivered: one in four
int deals_foe(const State *s, int who) { const Nations *n = &s->world.earth.n; for (int w = 0; w < WARS; w++) if (n->war[w].on && who) { if (n->war[w].by == who) return n->war[w].at; if (n->war[w].at == who) return n->war[w].by; } return 0; }
int deals_hunts(const State *s, int who) { return who && s->world.earth.n.grudge[who][0]; }
int64_t deals_thanks(const State *s, int who) { return (int64_t)s->world.earth.n.grudge[0][who] * 1000000 / THANKS; } // cents, if they win
static int cans_here(const Play *p) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size <= BIG && p->works[k].linked) return 1; return 0; }
static int chased(const State *s) { int by = 0; for (int i = 1; i < NATIONS; i++) by |= deals_hunts(s, i); return by; }
static int raided(State *s) { return chased(s) && roll(s, HUNTED) == 0; }
static double peril(const State *s) { return chased(s) ? (double)HUNTED / (HUNTED - 1) : 1; } // what buys by itself counts the ships that never come: a kilo that arrives costs that much more
static int64_t a_ship(const State *s, int64_t most) { const int64_t part = s->world.play.cash / 10; return chased(s) && most > part ? part : most; } // and while you are hunted it never puts more than a tenth of your money on one ship
int deals_train(const State *s) { const Play *p = &s->world.play; int n = 0; for (int k = 0; k < WORKS; k++) n += p->works[k].on && p->works[k].linked && !on_foot(p->works[k].size) && hyp(p->works[k].x - s->town.port.x, p->works[k].z - s->town.port.z) > 220; return n >= 4; } // is a railway worth it? Next to the port there is neither room nor need for one
int deals_most(const Trade *t) { (void)t; return DEALS; }
int deals_running(const Trade *t) { int n = 0; for (int i = 0; i < DEALS; i++) n += t->deal[i].on; return n; }
int play_kiln(const Play *p) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == KILN) return k; return -1; }
int play_mill(const Play *p) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == MILL) return k; return -1; }
uint32_t deals_sea(int who) { return (uint32_t)((.2 + (nations_far(who) - .6) / 1.2 * 1.4) * DAY); } // how long a ship takes

// ---- what is still missing ----
static int64_t coming(const Trade *t, int g) { int64_t n = 0; for (int i = 0; i < CARGOES; i++) if (t->cargo[i].on && t->cargo[i].good == g) n += t->cargo[i].kg; return n; }
static int64_t steel_in(const State *s) { // steel that is being made or driven, and what the ore and fuel at the mill will give
    const Play *p = &s->world.play; int64_t n = 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == MILL) n += p->works[k].cans + p->works[k].raw / MIX;
    for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->works[p->lorry[i].works].size == MILL) n += p->lorry[i].cans + p->lorry[i].raw / MIX; for (int k = 0; k < WORKS; k++) if (p->works[k].size == MILL) n += s->world.trade.rail.cans[k] + s->world.trade.rail.raw[k] / MIX; return n;
}
static int64_t on_rope(const State *s, int g) { const Ship *h = &s->world.play.ship; return h->spare[0] == g + 1 && h->box < 0 ? -h->box : 0; }
static int makes_it(int size, int g) { return g == G_WHEAT ? size == FARM : g == G_MACH ? size == FORGE : g == G_AMMO ? size == SHELLS : size <= BIG; }
static int64_t under_way(const State *s, int g, int fish) { // cans or your own wheat on the way to the quay. fish: count the cans that will come out of the fish at the factories as well
    const Play *p = &s->world.play; int64_t n = 0; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (w->on && w->linked && !w->rise && makes_it(w->size, g)) n += w->cans + (g == G_CAN && fish ? w->raw * 6 / 10 : 0); }
    for (int i = 0; i < LORRIES; i++) { const Lorry *l = &p->lorry[i]; const int size = p->works[l->works].size; if (l->on && makes_it(size, g)) n += l->cans + (g == G_CAN && fish ? l->raw * 6 / 10 : 0); } const Rail *r = &s->world.trade.rail; for (int k = 0; k < WORKS; k++) if (makes_it(p->works[k].size, g)) n += r->cans[k] + (g == G_CAN && fish ? r->raw[k] * 6 / 10 : 0); return n;
}
int32_t deals_cans(const State *s, const Deal *d) { // kilos of cans you would be short of with this order too. 0: you will manage. What is caught from now on takes two and a half days to get into a can and onto the ship
    double all = d->kg - s->world.play.cans - (double)under_way(s, G_CAN, 1); for (int i = 0; i < DEALS; i++) { const Deal *q = &s->world.trade.deal[i]; if (q->on && q->good == G_CAN) all += q->kg - q->sent; } return (int32_t)fmax(all - play_cans(s) * .8 * fmax((double)d->days / DAY - 2.5, 0), 0);
}
int32_t deals_missing(const State *s, int g) { // kilos that all your orders need and nobody has bought yet
    const Trade *t = &s->world.trade; int64_t want = 0; const int part = g == G_ORE || g == G_FUEL, need = part ? G_STEEL : g;
    for (int i = 0; i < DEALS; i++) if (t->deal[i].on && t->deal[i].good == need) want += t->deal[i].kg - t->deal[i].sent;
    if (s->world.play.ship.spare[1] && s->world.play.ship.spare[1] != LOOSE) { const Ship *h = &s->world.play.ship; if (h->box > 0 && h->spare[0] == need + 1) want -= h->box; }
    want -= t->stock[need] + coming(t, need) + on_rope(s, need); if (need == G_STEEL) want -= steel_in(s);
    if (part) { if (want < 0) want = 0; int64_t own = 0; if (g == G_FUEL) for (int i = 0; i < DEALS; i++) if (t->deal[i].on && t->deal[i].good == G_FUEL) own += t->deal[i].kg - t->deal[i].sent;
        want = want * (g == G_ORE ? ORE_FOR : FUEL_FOR) + own - t->stock[g] - coming(t, g) - on_rope(s, g); }
    else if (need == G_STEEL && play_mill(&s->world.play) >= 0) { // ore and fuel you have bought already will be steel
        const int64_t ore = (t->stock[G_ORE] + coming(t, G_ORE)) / ORE_FOR, fuel = (t->stock[G_FUEL] + coming(t, G_FUEL)) / FUEL_FOR; want -= ore < fuel ? ore : fuel; }
    return want > 0 ? (int32_t)((want + 99) / 100 * 100) : 0;
}

// ---- who sells it ----
int deals_sellers(const State *s, int g, int32_t kg, Seller out[3]) { // the fastest, the cheapest, and one at war: cheap, but it may never arrive
    const Nations *n = &s->world.earth.n; double most = 0; int fast = -1, cheap = -1, risky = -1; double cost[NATIONS]; if (kg <= 0) return 0;
    for (int i = 1; i < NATIONS; i++) most = fmax(most, n->of[i].K[g]);
    for (int i = 1; i < NATIONS; i++) { const Nation *c = &n->of[i]; cost[i] = 0; if (c->K[g] < most * .03 || deals_hunts(s, i)) continue; const int war = fights(n, i);
        cost[i] = nations_asks(n, i, g) * (1 + .5 * (1 - sqrt(c->K[g] / most))) * (war ? .62 : 1); // one who makes little wants more for a whole shipload
        if (war) { if (risky < 0 || cost[i] < cost[risky]) risky = i; continue; } if (fast < 0 || deals_sea(i) < deals_sea(fast)) fast = i; if (cheap < 0 || cost[i] < cost[cheap]) cheap = i; }
    if (fast == cheap && cheap >= 0) { int b = -1; for (int i = 1; i < NATIONS; i++) if (cost[i] > 0 && i != cheap && !fights(n, i) && (b < 0 || cost[i] < cost[b])) b = i; if (b >= 0) cheap = b; } // the nearest is also the cheapest: then show the next one
    int m = 0; const int pick[3] = {fast, cheap, risky}; for (int k = 0; k < 3; k++) if (pick[k] >= 0 && !(k == 1 && pick[1] == pick[0])) out[m++] = (Seller){.who = (uint8_t)pick[k], .risk = k == 2, .kg = kg, .cost = (int64_t)(cost[pick[k]] * 100 * kg / 10000) * 10000, .ticks = deals_sea(pick[k])};
    return m;
}

// ---- offers ----
static void stock_up(State *s), fish_up(State *s), parts_up(State *s), owed_up(State *s); static int shops(const State *s, int size); static int32_t ammo_over(const State *s);
static int buyer(State *s, int g, int calm) { // calm: only from a country at peace, so you can always stay out of it
    // one of those who pay best. Steel goes to armies first
    const Nations *n = &s->world.earth.n; int best = 1; double most = -1; for (int i = 1; i < NATIONS; i++) { int busy = deals_hunts(s, i) || (calm && fights(n, i)); for (int k = 0; k < OFFERS; k++) busy |= s->world.trade.offer[k].on && s->world.trade.offer[k].who == i; for (int k = 0; k < DEALS; k++) busy |= s->world.trade.deal[k].on && s->world.trade.deal[k].who == i; if (busy) continue;
        const double v = fmin(nations_pays(n, i, g) / nations_price(g), 3) * (nations_eats_war(g) && fights(n, i) ? 1.6 : 1) * (.7 + .6 * roll(s, 1000) / 1000.); if (v > most) { most = v; best = i; } }
    return best;
}
static void offer(State *s, int k, int side) { // side: a country that has just gone to war, or 0
    Trade *t = &s->world.trade; static const uint8_t PASS_ON[4] = {G_WHEAT, G_COTTON, G_CEMENT, G_COPPER}; const int up = (int)(t->done > t->missed ? t->done - t->missed : 0), step = up > 8 ? 8 : up; int g = k == 2 ? G_STEEL : k == 1 ? G_CAN : PASS_ON[t->done + t->missed ? roll(s, 4) : 0];
    if (k == 1 && t->done && roll(s, 3) == 0) g = PASS_ON[roll(s, 4)];
    if (k == 0) for (int i = 0; i < 4; i++) if ((t->stock[PASS_ON[i]] > 2000 || (PASS_ON[i] == G_WHEAT && play_farm(&s->world.play) >= 0)) && deals_missing(s, PASS_ON[i]) == 0) { int taken = 0; for (int q = 0; q < DEALS; q++) taken |= t->deal[q].on && t->deal[q].good == PASS_ON[i]; if (!taken) g = PASS_ON[i]; } // you have some lying there, or a farm: someone will want it
    if (shops(s, FORGE) && (k == 0 || (k == 2 && roll(s, 2)))) g = G_MACH; // what you make, others want
    const int shells = shops(s, SHELLS) && ammo_over(s) >= 0; if (shells && k != 1 && (k == 2 || g != G_MACH) && roll(s, 2)) g = G_AMMO; // but your own army comes first
    if (side) g = k == 2 ? shells ? G_AMMO : G_STEEL : cans_here(&s->world.play) ? G_CAN : G_WHEAT; // armies want food and steel
    const int who = side ? side : buyer(s, g, k == 1); const Nations *n = &s->world.earth.n; const int war = fights(n, who); int32_t kg = g == G_STEEL ? 3000 + 400 * step : g == G_CAN ? 2500 + 400 * step : g == G_MACH || g == G_AMMO ? 2000 + 500 * step : 6000 + 600 * step; kg += (int32_t)roll(s, 3) * 1000; if (war) kg = kg * 3 / 2 / 100 * 100;
    Seller q[3]; const int m = g == G_CAN ? 0 : deals_sellers(s, g, kg, q); double each = nations_pays(n, who, g); const double hurry = (g == G_STEEL ? 1.08 : 1.2) + .07 * roll(s, 4);
    double other = 0; for (int i = 0; i < m; i++) if (!q[i].risk) { const double v = (double)q[i].cost / 100 / kg; other = other ? fmin(other, v) : v; } if (other > 0) each = other * hurry; // they could buy it from the same people as you. They pay more because you do the work and they are in a hurry
    if (g == G_CAN) each = fmax(each, s->world.play.can_price / 100 * 1.5); if (war) each *= WAR_PAYS;
    Deal *d = &t->offer[k]; *d = (Deal){.on = 1, .who = (uint8_t)who, .good = (uint8_t)g, .war = (uint8_t)war, .kg = kg, .pay = (int64_t)(each * kg / 500) * 50000, .days = (uint32_t)((g == G_STEEL || g == G_MACH || g == G_AMMO ? 8 : g == G_CAN ? 6 : 4) * DAY), .until = s->world.play.tick + DAY * 3 + roll(s, 5) * DAY / 2}; d->early = d->pay * 2 / 5 / 10000 * 10000;
}
static void over(State *s, Deal *d) { s->world.trade.last = *d; d->on = 0; }
static void end(State *s, Deal *d) { // too late: they buy it from someone else, and you give back what you got for nothing
    Trade *t = &s->world.trade; Play *p = &s->world.play; const int64_t owe = d->early - d->early * d->sent / d->kg + d->pay * 15 / 100; t->missed++; const int64_t fine = play_spend(p, owe); book(s, EXPORTS, d->good, 0, -(double)fine); tally_as(s, L_GOODS, L_FINES, fine); // and a fine
    int other = 1; for (int i = 1; i < NATIONS; i++) if (i != d->who && s->world.earth.n.of[i].K[d->good] * (.5 + roll(s, 100) / 100.) > s->world.earth.n.of[other].K[d->good]) other = i; over(s, d); tell(s, NEWS_LATE, owe / 100 * 100 + other);
}
int deals_order(State *s, const Order *o) {
    Trade *t = &s->world.trade; Play *p = &s->world.play;
    if (o->what == DO_TAKE) { if (o->who >= OFFERS || !t->offer[o->who].on || deals_running(t) >= deals_most(t)) return 1; for (int i = 0; i < DEALS; i++) if (!t->deal[i].on) { Deal *d = &t->deal[i]; *d = t->offer[o->who]; d->until = p->tick + d->days; t->offer[o->who].on = 0; t->again[o->who] = p->tick + DAY / 3; book(s, EXPORTS, d->good, 0, (double)play_earn(p, d->early)); tell(s, NEWS_TAKEN, i); const int foe = d->war ? deals_foe(s, d->who) : 0; if (foe && !deals_hunts(s, foe)) { s->world.earth.n.grudge[foe][0] = 1; for (int q = 0; q < OFFERS; q++) if (t->offer[q].on && t->offer[q].who == foe) t->offer[q].on = 0, t->again[q] = p->tick + DAY / 3; tell(s, NEWS_FOE, foe); } break; } return 1; }
    if (o->what == DO_MORE) { Deal *d = &t->offer[o->who % OFFERS]; if (!d->on || d->asked) return 1; d->asked = 1; // once for each offer: two in three pay a fifth more, the others walk away
        if (roll(s, 3)) { d->pay = d->pay * 6 / 5 / 50000 * 50000; d->early = d->pay * 2 / 5 / 10000 * 10000; tell(s, NEWS_MORE, o->who % OFFERS); } else { d->on = 0; t->again[o->who % OFFERS] = p->tick + DAY / 3; tell(s, NEWS_WALKED, d->who); } return 1; }
    if (o->what == DO_BUY) { const int g = (int)(o->who & 15), from = (int)(o->who >> 4 & 63); if (g >= GOODS) return 1; Seller q[3]; const int n = deals_sellers(s, g, deals_missing(s, g), q);
        for (int i = 0; i < n; i++) if (q[i].who == from) { if (!play_afford(p, q[i].cost)) return 1; for (int k = 0; k < CARGOES; k++) if (!t->cargo[k].on) { book(s, IMPORTS, g, q[i].kg, (double)play_spend(p, q[i].cost)); t->cargo[k] = (Cargo){.on = 1, .from = (uint8_t)from, .good = (uint8_t)g, .kg = q[i].kg, .cost = q[i].cost, .since = p->tick, .at = p->tick + q[i].ticks, .sunk = q[i].risk ? roll(s, 3) == 0 : raided(s)}; t->bought[g] += q[i].kg; tell(s, NEWS_BOUGHT, k); return 1; } }
        return 1; }
    return 0;
}

void deals_war(State *s, const War was[WARS]) { // a day has gone by out there: who started a war, and who won one
    Nations *n = &s->world.earth.n; Trade *t = &s->world.trade; Play *p = &s->world.play;
    for (int k = 0; k < WARS; k++) { const War *a = &was[k], *b = &n->war[k]; if (a->on && !b->on) { // over
            int won = 0; for (int i = 0; i < TALES; i++) if (n->tale[i].what == TALE_WON && n->tale[i].day == n->day - 1 && ((n->tale[i].a == a->by && n->tale[i].b == a->at) || (n->tale[i].a == a->at && n->tale[i].b == a->by))) won = n->tale[i].a;
            const int64_t thanks = won ? deals_thanks(s, won) : 0; const int mine = n->grudge[0][a->by] || n->grudge[0][a->at] || n->grudge[a->by][0] || n->grudge[a->at][0]; if (thanks > 0) { book(s, EXPORTS, GOODS, 0, (double)play_earn(p, thanks)); tell(s, NEWS_THANKS, thanks / 10000 * 10000 + won); } else if (mine) tell(s, NEWS_PEACE, a->by + 64 * a->at + 4096 * won);
            n->grudge[0][a->by] = n->grudge[0][a->at] = n->grudge[a->by][0] = n->grudge[a->at][0] = 0; }
        if (!b->on || (a->on && a->since == b->since)) continue; // it has just begun
        for (int i = 0; i < CARGOES; i++) { Cargo *c = &t->cargo[i]; if (c->on && !c->sunk && (c->from == b->by || c->from == b->at) && p->tick < c->since + (c->at - c->since) / 2) c->sunk = roll(s, 3) == 0; } // your ship is in the middle of it
        if (!p->sold) continue; tell(s, NEWS_WAR, b->by + 64 * b->at); const int first = (int)roll(s, 2); offer(s, 0, first ? b->by : b->at); offer(s, 2, first ? b->at : b->by); } // both sides ask you
}

// ---- every tick ----
void deals_tick(State *s) {
    Trade *t = &s->world.trade; Play *p = &s->world.play; if (!s->world.earth.n.made) return;
    if (p->tick % 30 == 0) for (int k = 0; k < OFFERS; k++) { if (t->offer[k].on && p->tick >= t->offer[k].until) t->offer[k].on = 0, t->again[k] = p->tick + 240; if (!t->offer[k].on && p->tick >= t->again[k]) offer(s, k, 0); }
    if (p->tick % 30 == 0 && !p->strike) owed_up(s);
    if (p->tick % (6 * HOUR) == 0 && !p->strike) stock_up(s), parts_up(s), fish_up(s);
    for (int i = 0; i < DEALS; i++) { Deal *d = &t->deal[i]; if (d->on && p->tick >= d->until && !(p->ship.spare[1] == i + 1 && p->ship.box > 0 && d->sent + p->ship.box >= d->kg)) { if (p->ship.spare[1] == i + 1) p->ship.spare[1] = 0; end(s, d); } }
    for (int k = 0; k < CARGOES; k++) { Cargo *c = &t->cargo[k]; if (c->on && c->sunk && p->tick >= c->since + (c->at - c->since) * 2 / 3) { c->on = 0; t->sunk[c->good] += c->kg; play_makes(p, -(double)c->cost); tell(s, NEWS_SUNK, k); } }
}

// ---- the quay ----
int deals_due(const State *s, uint32_t in) { // is there anything for the ship to bring or fetch within that many ticks?
    const Trade *t = &s->world.trade; const Play *p = &s->world.play; for (int k = 0; k < CARGOES; k++) if (t->cargo[k].on && !t->cargo[k].sunk && t->cargo[k].at <= p->tick + in) return 1;
    for (int i = 0; i < DEALS; i++) { const Deal *d = &t->deal[i]; if (!d->on) continue; const int32_t have = d->good == G_CAN ? p->cans : t->stock[d->good], left = d->kg - d->sent; if (have >= left || have >= 5000 || (have > 0 && d->until < p->tick + 2 * DAY)) return 1; }
    return 0;
}
int deals_wait(const State *s) { // what you promised is being made or driven to the quay: the ship waits for it, up to two days
    if (deals_due(s, 1200)) return 1; const Trade *t = &s->world.trade; if (s->world.play.ship.t >= 2 * DAY) return 0; for (int i = 0; i < DEALS; i++) { const Deal *d = &t->deal[i]; if (d->on && d->sent < d->kg && (d->good == G_STEEL ? steel_in(s) : d->good == G_CAN || d->good == G_WHEAT || d->good == G_MACH || d->good == G_AMMO ? under_way(s, d->good, 1) : 0) > 0) return 1; } return 0;
}
int deals_out(State *s) { // a box for the order that is due first
    Trade *t = &s->world.trade; Play *p = &s->world.play; Ship *h = &p->ship; const int32_t box = (int32_t)play_lifts(s);
    int next = -1; for (int i = 0; i < DEALS; i++) { const Deal *d = &t->deal[i]; if (d->on && d->sent < d->kg && (d->good == G_CAN ? p->cans : t->stock[d->good]) > 0 && (next < 0 || d->until < t->deal[next].until)) next = i; } if (next < 0) return 0;
    Deal *d = &t->deal[next]; const int g = d->good; int32_t *have = g == G_CAN ? &p->cans : &t->stock[g], left = d->kg - d->sent, kg = left < box ? left : box; if (kg > *have) { if (*have < 1000 && h->t < 1200) return 0; kg = *have; }
    t->hang = g == G_CAN ? kg * p->can_price : t->worth[g] * kg / *have; if (g != G_CAN) t->worth[g] -= t->hang; *have -= kg; h->box = kg; h->spare[0] = (uint8_t)(g + 1); h->spare[1] = (uint8_t)(next + 1); return 1;
}
int deals_lift(State *s) { // the next box, up on the rope
    Trade *t = &s->world.trade; Play *p = &s->world.play; Ship *h = &p->ship; const int32_t box = (int32_t)play_lifts(s);
    for (int k = 0; k < CARGOES; k++) { Cargo *c = &t->cargo[k]; if (!c->on || c->sunk || c->at > p->tick) continue; const int32_t kg = c->kg < box ? c->kg : box; const int64_t cost = c->cost * kg / c->kg; c->kg -= kg; c->cost -= cost; t->hang = (double)cost; h->box = -kg; h->spare[0] = c->good + 1; h->spare[1] = 0; if (!c->kg) c->on = 0; return 1; }
    return deals_out(s);
}
int32_t *deals_pile(State *s, int g) { return g == G_CAN ? &s->world.play.cans : g == G_FISH ? &s->world.play.raw : &s->world.trade.stock[g]; }
int32_t deals_lies(const State *s, int g) { return g == G_CAN ? s->world.play.cans : g == G_FISH ? s->world.play.raw : s->world.trade.stock[g]; }
int32_t deals_kept(const State *s, int g) { const int32_t here = deals_lies(s, g), k = s->world.trade.kept[g]; return k < here ? k : here; }
void deals_keep(State *s) { // what you used or sold is not kept any longer. Cans bought before raw fish could be bought were put where nobody looked
    Trade *t = &s->world.trade; s->world.play.cans += t->stock[G_CAN]; t->stock[G_CAN] = 0; for (int g = 0; g < GOODS; g++) { const int64_t most = deals_lies(s, g) + coming(t, g) + on_rope(s, g); if (t->kept[g] > most) t->kept[g] = (int32_t)most; }
}
static int32_t loose_of(const State *s, int g) { int64_t n = deals_lies(s, g); for (int i = 0; i < DEALS; i++) { const Deal *d = &s->world.trade.deal[i]; if (d->on && d->good == g) n -= d->kg - d->sent; } return n > 0 ? (int32_t)n : 0; }
int32_t deals_free(const State *s, int g) { return loose_of(s, g); } // at the harbour, and no order asks for it
static int32_t cement_over(const State *s) { if (play_kiln(&s->world.play) < 0) return 0; const int32_t n = loose_of(s, G_CEMENT) - (grow_taller(s) ? 2 * BLOCK_TAKES : 0); return n > 0 ? n : 0; } // your town builds first, ships buy the rest
static int shops(const State *s, int size) { const Play *p = &s->world.play; int n = 0; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; n += w->on && w->size == size && w->linked && !w->rise; } return n; }
static int32_t forge_hours(const State *s) { // how long the steel and copper for your machine works and ammo factories must last: until the next ship is here, and for the trucks on the road, 15 metres an hour
    float far = 0; for (int k = 0; k < WORKS; k++) if (s->world.play.works[k].on && is_shop(s->world.play.works[k].size)) far = fmaxf(far, s->loop[k].len); return 48 + 48 + (int32_t)(far / 15);
}
static float queue_hours(const State *s) { const int n = s->world.railway.count ? s->rails.trains : 0; return n > 1 ? fminf(36.f * (float)(n - 1), 144) : 0; } // trains that share track come less often: each has to bring more
static double an_hour(const State *s, int size) { double kg = 0; for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; if (w->on && w->linked && !w->rise && w->size == size) kg += flow_full(s, k) / 24; } return kg; } // what your buildings of a kind can make in an hour, with their levels and skill
static int32_t parts_for(const State *s, int size, int i) { return (int32_t)(an_hour(s, size) * (double)(forge_hours(s) + queue_hours(s)) * shop_part(size, i) / shop_out(size)); } // kilos of steel, or copper, that these buildings should have waiting
static int32_t steel_over(const State *s) { const int32_t n = loose_of(s, G_STEEL) - parts_for(s, FORGE, 0) - parts_for(s, SHELLS, 0); return n > 0 ? n : 0; } // the rest stays for your own factories
static int32_t ammo_over(const State *s) { return !shops(s, SHELLS) ? 0 : loose_of(s, G_AMMO) - war_ammo_need(s); } // what your army needs stays home. Below zero: so much is missing
static int32_t over_of(const State *s, int g) { const int32_t rests = market_rests(s, g), sold = market_sold(s, g), all = loose_of(s, g); int32_t n = (g == G_STEEL ? steel_over(s) : g == G_CEMENT ? cement_over(s) : g == G_WHEAT || g == G_MACH ? all : g == G_AMMO && ammo_over(s) > 0 ? ammo_over(s) : 0) - rests; const int32_t free_ = all - deals_kept(s, g); if (n > free_) n = free_; if (n < sold) n = sold; return n < all ? n : all; } // what may go on the ship: not what waits for your price, but always what is sold
int32_t deals_loose(const State *s) { int32_t n = 0; for (int i = 0; i < MARKET_MANY; i++) if (MARKET_GOODS[i] != G_CAN) n += over_of(s, MARKET_GOODS[i]); return n; } // on the quay, and no order asks for it: wheat that nobody here eats, and steel
double deals_price(const State *s, int g) { // cents for a kilo that nobody has ordered
    if (g != G_STEEL && g != G_CEMENT && g != G_MACH && g != G_AMMO) return WHEAT_SELL; const Nations *n = &s->world.earth.n; double all = 0; for (int i = 1; i < NATIONS; i++) all += nations_pays(n, i, g); return all / (NATIONS - 1) * 100 * STEEL_SHARE; // cement goes the same way
}
static void owed_up(State *s) { // steel you promised: its ore and fuel are ordered at once, even while the mill is still being built. From the cheapest who is in time, never from a country at war
    Trade *t = &s->world.trade; Play *p = &s->world.play; if (play_mill(p) < 0) return; uint32_t due = 0; for (int i = 0; i < DEALS; i++) if (t->deal[i].on && t->deal[i].good == G_STEEL && (!due || t->deal[i].until < due)) due = t->deal[i].until; if (!due) return;
    int32_t kg[2] = {deals_missing(s, G_ORE), deals_missing(s, G_FUEL)}; int64_t cost = 0; Seller from[2]; if (!kg[0] && !kg[1]) return;
    for (int g = 0; g < 2; g++) { if (!kg[g]) continue; Seller q[3]; const int n = deals_sellers(s, g ? G_FUEL : G_ORE, kg[g], q); int best = -1; for (int i = 0; i < n; i++) { if (q[i].risk) continue; const int late = p->tick + q[i].ticks + 5 * DAY / 2 > due; if (best < 0) { best = i; continue; } const int was = p->tick + q[best].ticks + 5 * DAY / 2 > due; if (late != was ? was : late ? q[i].ticks < q[best].ticks : q[i].cost < q[best].cost) best = i; } if (best < 0) return; from[g] = q[best]; cost += q[best].cost; }
    if (cost > p->cash - ZONE_KEEPS / 4) return; // too poor for both: then the order page asks you
    for (int g = 0; g < 2; g++) { if (!kg[g]) continue; int k = 0; while (k < CARGOES && t->cargo[k].on) k++; if (k == CARGOES) return; const int good = g ? G_FUEL : G_ORE; book(s, IMPORTS, good, kg[g], (double)play_spend(p, from[g].cost)); t->cargo[k] = (Cargo){.on = 1, .from = from[g].who, .good = (uint8_t)good, .kg = kg[g], .cost = from[g].cost, .since = p->tick, .at = p->tick + from[g].ticks, .sunk = raided(s)}; t->bought[good] += kg[g]; tell(s, NEWS_BOUGHT, k); }
}
static int fish_from(const State *s, Seller *from) { // the cheapest who sells fish and isn't at war
    Seller q[3]; int best = -1; const int n = deals_sellers(s, G_FISH, 10000, q);
    for (int i = 0; i < n; i++) if (!q[i].risk && (best < 0 || q[i].cost < q[best].cost)) best = i;
    if (best >= 0) *from = q[best];
    return best >= 0;
}
double deals_fish(const State *s) { Seller q; return fish_from(s, &q) ? (double)q.cost / 10000 : 0; } // cents for a kilo from abroad
static void fish_up(State *s) { // what your fisheries need and your boats don't bring, a big fishery buys abroad, as long as there is something to earn
    Trade *t = &s->world.trade; Play *p = &s->world.play;
    double day = 0; int big = 0; int32_t have = p->raw;
    for (int k = 0; k < WORKS; k++) {
        const Works *w = &p->works[k];
        if (w->on && w->linked && !w->rise && w->size <= BIG) day += (double)flow_full(s, k) / CAN_FROM, have += w->raw + w->coming, big |= w->size == BIG;
    }
    if (!big || p->strike) return;
    double boats = 0;
    for (int i = 0; i < BOATS; i++) if (p->boat[i].on) boats += BOAT_A_DAY * play_times(s, FLEET);
    for (int i = 0; i < CARGOES; i++) if (t->cargo[i].on && t->cargo[i].good == G_FISH) have += t->cargo[i].kg;
    for (int i = 0; i < DEALS; i++) if (t->deal[i].on && t->deal[i].good == G_FISH) have -= t->deal[i].kg - t->deal[i].sent;
    const int32_t port = p->ship.crane == 1 ? (int32_t)(CRANE_BUYS * play_times(s, QUAY)) : ROPE_BUYS;
    if (day <= boats || p->cans > port) return; // the boats bring enough, or the ships can't take the cans away as it is
    Seller q; if (!fish_from(s, &q)) return;
    const double each = (double)q.cost / 10000, worth = p->can_price * CAN_FROM; if (each * peril(s) > worth * .7) return;
    const double full = fmin((day - fmax(boats, 0)) * (2.5 + (double)q.ticks / DAY), port); int32_t kg = (int32_t)(full - have);
    if (kg < full / 4) return;
    const double money = (double)a_ship(s, (p->cash - ZONE_KEEPS) / 2); if (kg * each > money) kg = (int32_t)(money / each);
    kg = kg / 1000 * 1000; if (kg < 2000) return;
    int k = 0; while (k < CARGOES - 2 && t->cargo[k].on) k++; if (k == CARGOES - 2) return;
    const int64_t cost = (int64_t)(kg * each); book(s, IMPORTS, G_FISH, kg, (double)play_spend(p, cost));
    t->cargo[k] = (Cargo){.on = 1, .from = q.who, .good = G_FISH, .kg = kg, .cost = cost, .since = p->tick, .at = p->tick + q.ticks, .sunk = raided(s)}; t->bought[G_FISH] += kg; tell(s, NEWS_BOUGHT, k);
}
static double steel_worth(const State *s) { // cents a kilo: what a ship pays, or what your own machine works would have to pay for it abroad
    double w = deals_price(s, G_STEEL); if ((!shops(s, FORGE) && !shops(s, SHELLS)) || steel_over(s) > 0) return w; Seller q[3]; const int n = deals_sellers(s, G_STEEL, 10000, q); double least = 0; for (int i = 0; i < n; i++) if (!q[i].risk && (least <= 0 || (double)q[i].cost / 10000 < least)) least = (double)q[i].cost / 10000; return least > w ? least : w;
}
int deals_dear(const State *s) { // the ore and fuel cost more than the steel brings, so the mill buys none
    double cost = 0; for (int g = 0; g < 2; g++) { Seller q[3]; const int n = deals_sellers(s, g ? G_FUEL : G_ORE, 1000 * (g ? FUEL_FOR : ORE_FOR) * 10, q); double least = 0; for (int i = 0; i < n; i++) if (!q[i].risk && (least <= 0 || (double)q[i].cost < least)) least = (double)q[i].cost; if (least <= 0) return 0; cost += least; } return cost / 10000 * peril(s) > steel_worth(s) - 15;
}
static void stock_up(State *s) { // every mill buys its own ore and fuel, for two and a half days, as long as there is something to earn
    Trade *t = &s->world.trade; Play *p = &s->world.play; float far = 0; /* metres by train, there and back at 25 a second */ int32_t mills = 0, ore = t->stock[G_ORE] / ORE_FOR, fuel = t->stock[G_FUEL] / FUEL_FOR; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (w->on && w->linked && !w->rise && w->size == MILL) { mills++; if (rail_serves(s, k)) far = fmaxf(far, s->world.railway.count ? s->rails.run[k] : s->track.len); ore += w->raw / MIX; fuel += w->raw / MIX; } } if (!mills) return;
    for (int i = 0; i < DEALS; i++) if (t->deal[i].on && (t->deal[i].good == G_FUEL || t->deal[i].good == G_ORE)) { const int32_t kg = t->deal[i].kg - t->deal[i].sent; if (t->deal[i].good == G_ORE) ore -= kg / ORE_FOR; else fuel -= kg / FUEL_FOR; }
    int slot = 0; for (int k = 0; k < CARGOES; k++) if (t->cargo[k].on) { if (t->cargo[k].good == G_ORE) ore += t->cargo[k].kg / ORE_FOR; if (t->cargo[k].good == G_FUEL) fuel += t->cargo[k].kg / FUEL_FOR; }
    const int32_t port = p->ship.crane == 1 ? (int32_t)(CRANE_BUYS * play_times(s, QUAY)) : ROPE_BUYS, all = (int32_t)(an_hour(s, MILL) * (double)(60 + far * .064f + queue_hours(s))), want = all < port ? all : port; if (loose_of(s, G_STEEL) > port) return; // no more than the crane can lift, and nothing while steel piles up on the quay
    Seller a[3], b[3]; const int n = deals_sellers(s, G_ORE, 1000 * ORE_FOR * 10, a), m = deals_sellers(s, G_FUEL, 1000 * FUEL_FOR * 10, b); int o = -1, f = -1; for (int i = 0; i < n; i++) if (!a[i].risk && (o < 0 || a[i].cost < a[o].cost)) o = i; for (int i = 0; i < m; i++) if (!b[i].risk && (f < 0 || b[i].cost < b[f].cost)) f = i;
    if (o < 0 || f < 0 || (double)(a[o].cost + b[f].cost) / 10000 * peril(s) > steel_worth(s) - 15) return; // nothing to earn today
    for (int g = 0; g < 2; g++) { const Seller *q = g ? &b[f] : &a[o]; const int32_t trip = (int32_t)(an_hour(s, MILL) * (q->ticks / HOUR)), full = want + trip < port ? want + trip : port; int32_t kg = full - (g ? fuel : ore); /* enough to last until the next ship is here */ if (kg < full / 4) continue; const int64_t have = p->cash - ZONE_KEEPS; const double each = (double)q->cost / 10000; const double money = (double)a_ship(s, have / 2); if (kg * each > money) kg = (int32_t)(money / each); kg = kg / 1000 * 1000; if (have <= 0 || kg < 2000) continue; while (slot < CARGOES - 2 && t->cargo[slot].on) slot++; if (slot >= CARGOES - 2) return; // two places stay free for what you buy yourself
        const int64_t cost = (int64_t)(kg * each); const int good = g ? G_FUEL : G_ORE; kg *= g ? FUEL_FOR : ORE_FOR; book(s, IMPORTS, good, kg, (double)play_spend(p, cost)); t->cargo[slot] = (Cargo){.on = 1, .from = q->who, .good = (uint8_t)good, .kg = kg, .cost = cost, .since = p->tick, .at = p->tick + q->ticks, .sunk = raided(s)}; t->bought[good] += kg; tell(s, NEWS_BOUGHT, slot); }
}
int deals_sell(State *s, int32_t least) { // a box of that wheat, for whoever comes by
    Trade *t = &s->world.trade; Ship *h = &s->world.play.ship; int g = -1; int32_t kg = 0; for (int i = 0; i < MARKET_MANY; i++) { const int q = MARKET_GOODS[i]; if (q == G_CAN) continue; const int32_t n = over_of(s, q); if (n <= 0) continue; if (market_sold(s, q) > 0 || ((q == G_MACH || q == G_AMMO) && n >= 500 && n >= least / 4)) { g = q; kg = n; break; } if (n > kg) g = q, kg = n; }
    if (g < 0 || (g != G_MACH && g != G_AMMO && !market_sold(s, g) && kg < least)) return 0; /* a few machines are worth a whole hold of wheat */ { const int32_t box = (int32_t)play_lifts(s); if (kg > box) kg = box; } if (g == G_FISH) t->hang = kg * s->world.play.fish_price, s->world.play.landed -= kg; else t->hang = t->worth[g] * kg / t->stock[g], t->worth[g] -= t->hang; *deals_pile(s, g) -= kg; h->box = kg; h->spare[0] = (uint8_t)(g + 1); h->spare[1] = LOOSE; return 1;
}
int64_t deals_land(State *s) { // it is down: on the quay, or in the ship. Returns what you were paid: part of it when you say yes, the rest with every box
    Trade *t = &s->world.trade; Play *p = &s->world.play; Ship *h = &p->ship; const int g = h->spare[0] - 1, i = h->spare[1] - 1; int64_t got = 0;
    if (h->box < 0) { *deals_pile(s, g) -= h->box; if (g == G_FISH) p->landed -= h->box; if (g != G_CAN && g != G_FISH) t->worth[g] += t->hang; if (!deals_due(s, 0)) tell(s, NEWS_LANDED_IN, g); }
    else if (h->spare[1] == LOOSE) { got = play_earn(p, market_paid(s, g, h->box, deals_price(s, g))); p->sold += got; book(s, EXPORTS, g, h->box, (double)got); t->sent[g] += h->box; play_makes(p, (double)got - t->hang); }
    else if (i < 0) { if (g == G_CAN) p->cans += h->box; else { t->stock[g] += h->box; t->worth[g] += t->hang; } } // the order ended while it hung there: back on the quay
    else { Deal *d = &t->deal[i]; const int64_t rest = d->pay - d->early, had = rest * d->sent / d->kg; d->sent += h->box; nations_supply(&s->world.earth.n, d->who, g, h->box); got = play_earn(p, rest * d->sent / d->kg - had); book(s, EXPORTS, g, h->box, (double)got); t->sent[g] += h->box; if (g == G_CAN) p->shipped += h->box; const double part = (double)d->pay * h->box / d->kg; play_makes(p, part - t->hang); t->profit += (int64_t)(part - t->hang);
        if (d->sent >= d->kg) { t->earned += d->pay; t->done++; if (d->war && deals_foe(s, d->who)) { uint8_t *sold = &s->world.earth.n.grudge[0][d->who]; const int64_t all = *sold + d->pay / 1000000; *sold = (uint8_t)(all < 255 ? all : 255); } over(s, d); tell(s, NEWS_DONE, d->pay); } }
    t->hang = 0; h->box = 0; h->spare[0] = h->spare[1] = 0; return got;
}

// ---- the mill ----
int32_t deals_mix(const State *s) { const Trade *t = &s->world.trade; const int32_t o = t->stock[G_ORE] / ORE_FOR, f = t->stock[G_FUEL] / FUEL_FOR; int32_t own = 0; for (int i = 0; i < DEALS; i++) if (t->deal[i].on && t->deal[i].good == G_FUEL) own += t->deal[i].kg - t->deal[i].sent; const int32_t free_ = f - own; const int32_t n = o < free_ ? o : free_; return n > 0 ? n * MIX : 0; }
int32_t deals_load(State *s, int32_t kg) { // ore and fuel onto a lorry
    Trade *t = &s->world.trade; const int32_t have = deals_mix(s); if (kg > have) kg = have; kg = kg / MIX * MIX; if (kg <= 0) return 0; const int32_t o = kg / MIX * ORE_FOR, f = kg / MIX * FUEL_FOR; const double a = t->worth[G_ORE] * o / t->stock[G_ORE], b = t->worth[G_FUEL] * f / t->stock[G_FUEL];
    t->worth[G_ORE] -= a; t->worth[G_FUEL] -= b; t->in_mill += a + b; t->stock[G_ORE] -= o; t->stock[G_FUEL] -= f; return kg;
}
void deals_steel(State *s, int32_t kg) { Trade *t = &s->world.trade; if (kg <= 0) return; const double all = (double)steel_in(s) + kg, w = t->in_mill * kg / all; t->in_mill -= w; t->worth[G_STEEL] += w; t->stock[G_STEEL] += kg; } // unloaded at the harbour: call it when the lorry is empty
int32_t deals_parts(const State *s, int size) { const int32_t a = loose_of(s, G_STEEL) / shop_part(size, 0), b = loose_of(s, G_COPPER) / shop_part(size, 1); return (a < b ? a : b) * shop_mix(size); } // steel and copper on the quay for the machine works or the ammo factory, in the right parts
int32_t deals_fit(State *s, int size, int32_t kg) { // onto a lorry. What it cost goes straight to the goods it will be
    Trade *t = &s->world.trade; const int32_t have = deals_parts(s, size), mix = shop_mix(size); if (kg > have) kg = have; kg = kg / mix * mix; if (kg <= 0) return 0; const int part[2] = {G_STEEL, G_COPPER};
    for (int i = 0; i < 2; i++) { const int32_t of = kg / mix * shop_part(size, i); const double v = t->worth[part[i]] * of / t->stock[part[i]]; t->worth[part[i]] -= v; t->worth[shop_good(size)] += v; t->stock[part[i]] -= of; } return kg;
}
void deals_forge(State *s, Works *w, float share) { const int z = w->size, out = shop_out(z); int32_t n = (int32_t)((float)(z == FORGE ? FORGE_HOUR : SHELLS_HOUR) * share) / out; if (n > w->raw / shop_mix(z)) n = w->raw / shop_mix(z); w->raw -= n * shop_mix(z); w->cans += n * out; w->made += n * out; Trade *t = &s->world.trade; t->used[G_STEEL] += n * shop_part(z, 0); t->used[G_COPPER] += n * shop_part(z, 1); }
void deals_shop(State *s, int size, int32_t kg) { s->world.trade.stock[shop_good(size)] += kg; } // unloaded at the harbour
static void parts_up(State *s) { // the machine works and the ammo factory buy their own copper, and the steel your mills don't give them
    Trade *t = &s->world.trade; Play *p = &s->world.play; static const int SHOP[2] = {FORGE, SHELLS}; const int on[2] = {shops(s, FORGE) && loose_of(s, G_MACH) <= 40000, shops(s, SHELLS) && ammo_over(s) <= 40000}; if (!on[0] && !on[1]) return; const double pays[2] = {deals_price(s, G_MACH), ammo_over(s) < 0 ? (double)war_ammo_cost(s, 10000) / 10000 : deals_price(s, G_AMMO)}; // your own army would have to buy it abroad
    int64_t have[2] = {loose_of(s, G_STEEL) + coming(t, G_STEEL) + (int64_t)fmin((double)steel_in(s), an_hour(s, MILL) * 48), /* ore in the mill's yard is steel only once it is melted: two days of it */ loose_of(s, G_COPPER) + coming(t, G_COPPER)}; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (w->on && is_shop(w->size)) for (int i = 0; i < 2; i++) have[i] += (w->raw + w->coming) / shop_mix(w->size) * shop_part(w->size, i); }
    for (int i = 0; i < 2; i++) { const int g = i ? G_COPPER : G_STEEL; Seller q[3]; double least = 0; { const int m = deals_sellers(s, g, 10000, q); for (int e = 0; e < m; e++) if (!q[e].risk && (least <= 0 || (double)q[e].cost / 10000 < least)) least = (double)q[e].cost / 10000; } if (least <= 0) continue;
        int32_t want = 0; for (int e = 0; e < 2; e++) if (on[e] && least * peril(s) * shop_part(SHOP[e], i) / shop_out(SHOP[e]) <= pays[e] * .85) want += parts_for(s, SHOP[e], i); int32_t kg = want - (int32_t)have[i]; if (want <= 0 || kg < want / 5) continue; kg = (kg + 999) / 1000 * 1000; const int m = deals_sellers(s, g, kg, q); int o = -1; for (int e = 0; e < m; e++) if (!q[e].risk && (o < 0 || q[e].cost < q[o].cost)) o = e; if (o < 0) continue;
        const double each = (double)q[o].cost / kg; const int64_t cash = p->cash - ZONE_KEEPS; const double money = (double)a_ship(s, cash / 4); if (kg * each > money) kg = (int32_t)(money / each) / 1000 * 1000; /* never half your money at once */ if (cash <= 0 || kg < 1000) continue;
        int slot = 0; while (slot < CARGOES - 2 && t->cargo[slot].on) slot++; if (slot >= CARGOES - 2) return; const int64_t cost = (int64_t)(kg * each); book(s, IMPORTS, g, kg, (double)play_spend(p, cost)); t->cargo[slot] = (Cargo){.on = 1, .from = q[o].who, .good = (uint8_t)g, .kg = kg, .cost = cost, .since = p->tick, .at = p->tick + q[o].ticks, .sunk = raided(s)}; t->bought[g] += kg; tell(s, NEWS_BOUGHT, slot); }
}
void deals_cement(State *s, int32_t kg) { Trade *t = &s->world.trade; if (kg <= 0) return; t->stock[G_CEMENT] += kg; t->worth[G_CEMENT] += kg * 4.; } // from your own works: it cost the fuel
int deals_use(State *s, int g, int32_t kg) { Trade *t = &s->world.trade; if (loose_of(s, g) < kg) return 0; t->worth[g] -= t->worth[g] * kg / t->stock[g]; t->stock[g] -= kg; t->used[g] += kg; return 1; } // your own country takes it, but never what an order waits for
void deals_smelt(State *s, Works *w, float share) { int32_t kg = (int32_t)(MILL_HOUR * share) * MIX; if (kg > w->raw) kg = w->raw; kg = kg / MIX * MIX; w->raw -= kg; w->cans += kg / MIX; w->made += kg / MIX; Trade *t = &s->world.trade; t->made += kg / MIX; t->used[G_ORE] += kg / MIX * ORE_FOR; t->used[G_FUEL] += kg / MIX * FUEL_FOR; }

// ---- what to do next ----
static int32_t grown(const State *s, int k, uint32_t until) { // the wheat your farm can have on the quay by then: what is on the road, what lies in the yard, and what still grows
    const Play *p = &s->world.play; const Works *w = &p->works[k]; const float trip = w->linked ? s->loop[k].port / 8 * 120 + 600 : DAY, left = (float)until - (float)p->tick - trip; int32_t kg = 0; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->lorry[i].works == k) kg += p->lorry[i].cans; kg += s->world.trade.rail.cans[k];
    return kg + (left > 0 ? w->cans + (int32_t)(left / DAY * FARM_DAY) : 0);
}
int deals_step(const State *s, int i) { // for one order
    const Trade *t = &s->world.trade; const Play *p = &s->world.play; const Deal *d = &t->deal[i]; if (!d->on) return STEP_NONE; const int g = d->good, mill = play_mill(p);
    if (g == G_CAN) { int works = 0, loose = 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size <= BIG) works++, loose += !p->works[k].linked; return !works ? STEP_FISHERY : loose == works ? STEP_ROAD : STEP_WAIT; }
    if (g == G_STEEL && mill >= 0) { if (deals_missing(s, G_ORE)) return STEP_ORE; if (deals_missing(s, G_FUEL)) return STEP_FUEL; Supply u; power_supply(s, &u); if (power_lack(s, &u, mill)) return STEP_POWER; if (!p->works[mill].linked) return STEP_ROAD; return STEP_WAIT; }
    const int forge = play_first(p, g == G_AMMO ? SHELLS : FORGE); if ((g == G_MACH || g == G_AMMO) && forge >= 0) { if (!p->works[forge].linked) return STEP_ROAD; Supply u; power_supply(s, &u); return power_lack(s, &u, forge) ? STEP_POWER : STEP_WAIT; }
    const int farm = play_farm(p); if (g == G_WHEAT && farm >= 0 && deals_missing(s, g) <= grown(s, farm, d->until)) return p->works[farm].linked ? STEP_WAIT : STEP_ROAD; // your own farm grows it in time
    return deals_missing(s, g) ? g == G_STEEL ? STEP_STEEL : STEP_BUY : STEP_WAIT;
}
int deals_open(const State *s) { const Trade *t = &s->world.trade; return s->world.play.sold > 0 || t->done || t->missed || deals_running(t); } // the world only asks you for something once you have sold it something
int deals_aim(const State *s, int *which) { // one thing at a time: orders first, and while their ships are at sea, your own country
    const Trade *t = &s->world.trade; const Play *p = &s->world.play; const int own = play_aim(s), power = own == AIM_POWER || own == AIM_MORE; *which = -1; if (!deals_open(s)) return own; int64_t due = INT64_MAX; int aim = -1;
    for (int i = 0; i < DEALS; i++) { const int k = deals_step(s, i); if (k <= STEP_WAIT || t->deal[i].until >= due) continue; due = t->deal[i].until; *which = i; aim = k == STEP_FISHERY ? AIM_FISHERY : k == STEP_ROAD ? AIM_ROAD : k == STEP_POWER ? (own == AIM_LINE || own == AIM_MORE ? own : AIM_POWER) : k == STEP_STEEL && s->world.food.skill >= MILL_SKILL ? AIM_MILL : AIM_BUY; }
    if (aim >= 0) return aim; int any = 0; for (int k = 0; k < OFFERS; k++) any |= t->offer[k].on; const int64_t c = p->cash;
    if (own == AIM_ROAD || own == AIM_LINE || (power && c >= COST_GENERATOR) || (deals_running(t) && own == AIM_FARM && c >= COST_FARM)) return own; // what stands still comes first
    if ((own == AIM_KILN && c >= COST_KILN) || (own == AIM_SCHOOL && c >= COST_SCHOOL) || (own == AIM_FORGE && c >= COST_FORGE)) return own; // a step up you can pay for doesn't wait behind an offer: there is always one
    if (!t->rail.on && !s->world.railway.count && c >= 14000000) { if (deals_train(s)) return AIM_TRAIN; } // enough to carry, and enough to pay it with
    return any && deals_running(t) < deals_most(t) ? AIM_ORDER : own;
}
int deals_call(const State *s) { // nothing runs and somebody waits for you: then the orders come to you, and not again for six days if you say no
    const Trade *t = &s->world.trade; const Play *p = &s->world.play; int any = 0; for (int i = 0; i < OFFERS; i++) any |= t->offer[i].on; for (int k = 0; k < WORKS; k++) if (p->works[k].on && !p->works[k].linked) return 0; /* first the road you are busy with */ if (!p->made || !any || deals_running(t) || !deals_open(s)) return 0;
    return !t->seen || p->tick - t->seen > 6 * DAY;
}

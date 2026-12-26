// Who makes electricity, who gets it and what it costs. Rules only: where the poles stand is in lay.c, how it looks in craft.c and live.c.
#include "game.h"
#include "noise.h"
#include <string.h>

_Static_assert(TOWN == WORKS + PLANTS, "power.h counts the buildings too");
static const float KW[] = {0, 60, 160, 30, 100, 10, 80, 0, 120, 110}; // by the size of a building: small and big fishery, warehouse, mill, farm, cement works
float power_wants(int size) { return size > 0 && size < (int)(sizeof KW / sizeof *KW) ? KW[size] : 0; }
float power_need(const State *s, int k) { const Works *w = &s->world.play.works[k]; return !w->on || s->world.trade.power.own >> k & 1 ? 0 : power_wants(w->size) * play_wants(play_level(s, k)); }
int power_end(const State *s, int e, float *x, float *z) { // where an end stands. 0: there is nothing
    if (e < 0 || e >= ENDS) return 0; if (e < WORKS) { const Works *w = &s->world.play.works[e]; *x = w->x; *z = w->z; return w->on; } if (e == TOWN) { *x = s->town.post.x; *z = s->town.post.z; return s->town.nhome > 0; }
    const Plant *p = &s->world.trade.power.plant[e - WORKS]; *x = p->x; *z = p->z; return p->on;
}
float power_kw(const State *s, int i) { return PLANT_KW * play_times(s, WORKS + i); } // what a plant can give
static float gives(const State *s, int i) { const Plant *q = &s->world.trade.power.plant[i]; return !q->on || q->rise || s->world.raid.hurt[WORKS + i] > 0 || war_taken(s, q->x, q->z) ? 0 : q->kind == SOLAR && s->world.play.storm < 0 ? power_kw(s, i) * CLOUDY : power_kw(s, i); } // kilowatts, right now
float power_town(const State *s) { return (float)s->town.homes * HOME_KW; } // kilowatts for light in every house
static void join(uint8_t *g, int a, int b) { const uint8_t x = g[a], y = g[b]; if (x != y) for (int k = 0; k < ENDS; k++) if (g[k] == y) g[k] = x; }
void power_supply(const State *s, Supply *o) {
    const Power *p = &s->world.trade.power; const Play *y = &s->world.play; memset(o, 0, sizeof *o); for (int i = 0; i < ENDS; i++) o->net[i] = o->plan[i] = (uint8_t)i;
    for (int i = 0; i < WIRES; i++) { const Wire *w = &p->wire[i]; if (!w->on) continue; join(o->plan, w->a, w->b); if (!w->rise) join(o->net, w->a, w->b); }
    int one[ZONES] = {0}; for (int k = 0; k < WORKS; k++) { const int z = y->works[k].on && y->works[k].size != FARM ? zone_at(y, y->works[k].x, y->works[k].z, NULL) : 0; if (!z) continue; if (one[z - 1]) join(o->plan, one[z - 1] - 1, k), join(o->net, one[z - 1] - 1, k); else one[z - 1] = k + 1; } // a zone has its own cable: one line brings power to all of it
    for (int i = 0; i < PLANTS; i++) { const Plant *q = &p->plant[i]; if (!q->on) continue; o->coming[o->plan[WORKS + i]] += power_kw(s, i); o->made[o->net[WORKS + i]] += gives(s, i); }
    for (int k = 0; k < WORKS; k++) { const float kw = power_need(s, k); o->wanted[o->plan[k]] += kw; if (!y->works[k].rise) o->need[o->net[k]] += kw * (y->works[k].raw > 0 || y->works[k].size == FARM ? 1 : RESTS); }
    for (int k = 0; k < ENDS; k++) { const float made = o->made[o->net[k]], need = o->need[o->net[k]]; o->all_coming += o->coming[k]; o->all_wanted += o->wanted[k]; o->share[k] = k < WORKS && power_need(s, k) <= 0 ? 1 : made <= 0 ? 0 : need <= made ? 1 : made / need; }
    const float all = power_town(s); const int g = o->net[TOWN]; o->town = clampf(o->made[g] - o->need[g], 0, all); o->share[TOWN] = all > 0 ? o->town / all : 0;
}
float power_used(const State *s, const Supply *u, int net) { return fminf(fminf(u->wanted[net], u->coming[net]) + (u->plan[TOWN] == net ? power_town(s) : 0), u->coming[net]); } // kilowatts once everything works
static float room(const Supply *u, int net) { return u->coming[net] - u->wanted[net]; } // what a net will have left over
float power_light(const State *s, const Supply *u, int *a) { // the shortest line that brings the town light, from a net with some to spare. Metres, 0: there is none
    float best = 1e9f, x, z, q, r; if (u->coming[u->plan[TOWN]] > 0 || !power_end(s, TOWN, &x, &z)) return 0;
    for (int j = 0; j < TOWN; j++) { if (!power_end(s, j, &q, &r) || room(u, u->plan[j]) < power_town(s) * .3f) continue; const float d = hyp(q - x, r - z); if (d < best && d <= WIRE_MOST) best = d, *a = j; }
    return best < 1e8f ? best : 0;
}
float power_link(const State *s, const Supply *u, int k, int *a, int *b) { // the shortest line that brings building k more power, from its own net to one that has some to give. Metres, 0: there is none
    float best = 1e9f; for (int i = 0; i < ENDS; i++) { float x, z; if (u->plan[i] != u->plan[k] || !power_end(s, i, &x, &z)) continue;
        for (int j = 0; j < ENDS; j++) { float q, r; if (u->plan[j] == u->plan[k] || !power_end(s, j, &q, &r) || u->coming[u->plan[j]] <= 0 || room(u, u->plan[j]) < fminf(power_need(s, k), 60) - .5f) continue; const float d = hyp(q - x, r - z); if (d < best && d <= WIRE_MOST) { best = d; *a = i; *b = j; } } }
    return best < 1e8f ? best : 0;
}
int power_lack(const State *s, const Supply *u, int k) {
    if (power_need(s, k) <= 0 || (u->coming[u->plan[k]] > 0 && room(u, u->plan[k]) > -.5f)) return LACK_NONE;
    int a, b; return power_link(s, u, k, &a, &b) > 0 ? LACK_LINE : u->coming[u->plan[k]] > 0 ? LACK_MORE : LACK_PLANT;
}
int power_first(const State *s, const Supply *u, int *lack) { // the building that needs you most: factories stand still without power, a warehouse and a farm only go slower. -1: all is well
    int at = -1; *lack = LACK_NONE; for (int pass = 0; pass < 2 && at < 0; pass++) for (int k = 0; k < WORKS && at < 0; k++) { const int size = s->world.play.works[k].size, hand = size == FARM; if (hand != pass) continue; const int l = power_lack(s, u, k); if (l) at = k, *lack = l; }
    return at;
}
int power_plants(const State *s) { int n = 0; for (int i = 0; i < PLANTS; i++) n += s->world.trade.power.plant[i].on; return n; }

int power_spots(const State *s, int kind, Pt *spot, float *line, int most) { // the places nearest to who needs it where a plant fits, best first. line: metres to them
    Supply u; power_supply(s, &u); int lack, k = power_first(s, &u, &lack); float x = 0, z = 0; if (k < 0) for (int i = 0; i < WORKS && k < 0; i++) if (power_need(s, i) > 0) k = i; if (k < 0) for (int i = 0; i < WORKS && k < 0; i++) if (s->world.play.works[i].on) k = i;
    if (k >= 0) power_end(s, k, &x, &z); else quay_at(s, 0, 60, &x, &z); int n = 0;
    for (int ring = 0; ring < 16 && n < most; ring++) for (int i = 0; i < 24 && n < most; i++) { const float a = (float)i * .2618f + (float)ring * .11f, d = 30 + (float)ring * 11, px = x + cosf(a) * d, pz = z + sinf(a) * d; float turn, near = 1e9f; for (int q = 0; q < n; q++) near = fminf(near, hyp(spot[q].x - px, spot[q].z - pz)); if (near < 48 || lay_plot(s, kind, px, pz, &turn) != SITE_OK) continue; spot[n] = (Pt){px, pz}; line[n++] = d; }
    return n;
}

// ---- once an hour, and what you order ----
void power_ready(State *s) { // a country from before there were lines keeps running as it did
    Power *p = &s->world.trade.power; if (p->made) return; p->made = 1; for (int k = 0; k < WORKS; k++) if (s->world.play.works[k].on) p->own |= 1u << k;
    for (int i = 0; i < DEALS; i++) { const Deal *d = &s->world.trade.deal[i]; if (d->on && d->sent) play_earn(&s->world.play, (d->pay - d->early) * d->sent / d->kg); } // and back then an order was paid when all of it was on board
}
static double fuel_price(const State *s) { Seller q[3]; const int n = deals_sellers(s, G_FUEL, 100000, q); int64_t best = 0; for (int i = 0; i < n; i++) if (!q[i].risk && (!best || q[i].cost < best)) best = q[i].cost; return (double)best / 100000; } // cents for a kilo, brought to your harbour
static float burns(const State *s, const Supply *u) { // kilowatts that come out of fuel right now: the sun gives first, generators make up the rest
    float kw = 0; for (int g = 0; g < ENDS; g++) { float sun = 0; for (int i = 0; i < PLANTS; i++) if (s->world.trade.power.plant[i].kind == SOLAR && u->net[WORKS + i] == g) sun += gives(s, i); kw += fmaxf(fminf(u->need[g], u->made[g]) + (g == u->net[TOWN] ? u->town : 0) - sun, 0); } return kw;
}
double power_bill(const State *s, const Supply *u) { // cents for a day on which everything works
    float kw = 0; for (int g = 0; g < ENDS; g++) { float sun = 0; for (int i = 0; i < PLANTS; i++) if (s->world.trade.power.plant[i].on && s->world.trade.power.plant[i].kind == SOLAR && u->plan[WORKS + i] == g) sun += power_kw(s, i); kw += fmaxf(power_used(s, u, g) - sun, 0); } return (double)(kw * 24 * FUEL_KWH) * s->world.trade.power.fuel;
}
void power_hour(State *s, const Supply *u) {
    Power *p = &s->world.trade.power; Play *y = &s->world.play; if (y->tick % DAY == 0 || p->fuel <= 0) p->fuel = (float)fuel_price(s);
    { const float t = u->share[TOWN]; if (t > 0 && !p->best) play_news(y, NEWS_LIGHT, 0); p->lit = t > p->lit ? fminf(p->lit + 1 / 36.f, t) : fmaxf(p->lit - 1 / 36.f, t); p->best = fmaxf(p->best, p->lit); if (u->town > 0) { const int64_t c = play_tax(y, (int64_t)(u->town * FUEL_KWH * SELLS_AT * p->fuel)); play_makes(y, (double)c); } }
    const float kg = burns(s, u) * FUEL_KWH; if (kg <= 0) return; const double c = (double)kg * p->fuel; p->burnt += (int32_t)kg; const int64_t paid = play_spend(y, (int64_t)c); book(s, IMPORTS, G_FUEL, (double)kg, (double)paid); tally_as(s, L_GOODS, L_FUEL, paid); play_makes(y, -c);
}
void power_tick(State *s) {
    Power *p = &s->world.trade.power; Play *y = &s->world.play;
    for (int i = 0; i < PLANTS; i++) if (p->plant[i].on && p->plant[i].rise > 0 && !--p->plant[i].rise) play_news(y, NEWS_PLANT, p->plant[i].kind);
    for (int i = 0; i < WIRES; i++) if (p->wire[i].on && p->wire[i].rise > 0 && !--p->wire[i].rise) play_news(y, NEWS_LINE, p->wire[i].a | p->wire[i].b << 8);
}
int power_order(State *s, const Order *o) { // 1: it was about power
    Power *p = &s->world.trade.power; Play *y = &s->world.play; float turn, x, z, q, r;
    if (o->what == DO_GENERATOR || o->what == DO_SOLAR) { const int kind = o->what == DO_SOLAR ? SOLAR : GENERATOR, cost = kind == SOLAR ? COST_SOLAR : COST_GENERATOR; int i = 0; while (i < PLANTS && p->plant[i].on) i++; if (i == PLANTS || lay_plot(s, kind, o->x, o->z, &turn) != SITE_OK || !play_afford(y, cost)) return 1;
        play_pay(y, cost); p->plant[i] = (Plant){.on = 1, .kind = (uint8_t)kind, .after = (uint8_t)y->nlaid, .x = o->x, .z = o->z, .turn = turn, .rise = 5 * 120}; lay_plant(s, i, 1); lay_cables(s); return 1; }
    if (o->what != DO_LINE) return 0; const int a = o->who & 255, b = o->who >> 8 & 255; if (a == b || !power_end(s, a, &x, &z) || !power_end(s, b, &q, &r)) return 1; const float m = hyp(q - x, r - z); if (m > WIRE_MOST) return 1;
    int i = 0; for (int k = 0; k < WIRES; k++) if (p->wire[k].on && ((p->wire[k].a == a && p->wire[k].b == b) || (p->wire[k].a == b && p->wire[k].b == a))) return 1; while (i < WIRES && p->wire[i].on) i++; const int64_t c = (int64_t)(m * COST_WIRE); if (i == WIRES || !play_afford(y, c)) return 1;
    play_pay(y, c); p->wire[i] = (Wire){.on = 1, .a = (uint8_t)a, .b = (uint8_t)b, .rise = 90 + (int32_t)(m * 1.6f)}; lay_cables(s); return 1;
}

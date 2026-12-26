// A pretend player: looks at the country the way you would and gives one order at a time. Used by the tests and for pictures of a game under way.
#include "game.h"
#include <math.h>
static int64_t left_over(const State *s, const Deal *d, int make) { // what an order leaves you if you buy from the cheapest who is quick enough. Below zero: no use
    Seller q[3]; int64_t cost = 0; if (d->good == G_CAN) return d->pay - (int64_t)d->kg * 330; const int parts = make ? 2 : 1; for (int k = 0; k < parts; k++) { const int g = make ? k ? G_FUEL : G_ORE : d->good; const int n = deals_sellers(s, g, d->kg * (make && !k ? ORE_FOR : 1), q); int64_t best = 0; for (int i = 0; i < n; i++) if (!q[i].risk && q[i].ticks + DAY * (make ? 4 : 2) < d->days && (!best || q[i].cost < best)) best = q[i].cost; if (!best) return -1; cost += best; }
    return d->pay - cost;
}
static int64_t mill_takes(const State *s) { // a steel mill, its power, the line and the road
    Supply u; power_supply(s, &u); float most = 0; for (int i = 0; i < ENDS; i++) most = fmaxf(most, u.coming[i] - u.wanted[i]); return COST_MILL + 1200000 + (most < power_wants(MILL) ? COST_GENERATOR : 0);
}
static Order supply(const State *s, int64_t *owed) { // what you promised comes first: the mill as soon as an order for steel can pay for it, then what has to be bought. owed: what is still to be paid for
    const Trade *t = &s->world.trade; const Play *p = &s->world.play; const int64_t c = p->cash;
    for (int i = 0; i < DEALS; i++) { const int step = deals_step(s, i); const Deal *d = &t->deal[i]; if (step == STEP_STEEL && s->world.food.skill >= MILL_SKILL && c > COST_MILL + 300000) { Pt w[8]; float r[8]; const int n = lay_spots(s, w, r); if (n) return (Order){.what = DO_MILL, .x = w[0].x, .z = w[0].z}; }
        const int g = step == STEP_ORE ? G_ORE : step == STEP_FUEL ? G_FUEL : step == STEP_BUY ? d->good : -1; if (g < 0) continue; Seller q[3]; const int n = deals_sellers(s, g, deals_missing(s, g), q); int from = -1; for (int k = 0; k < n; k++) if (!q[k].risk && q[k].cost <= c && p->tick + q[k].ticks + DAY * (g == d->good ? 1 : 3) < d->until && (from < 0 || q[k].cost < q[from].cost)) from = k; if (from >= 0) return (Order){.what = DO_BUY, .who = (uint32_t)(g | q[from].who << 4)}; int64_t least = 0; for (int k = 0; k < n; k++) if (!q[k].risk && (!least || q[k].cost < least)) least = q[k].cost; *owed += least; }
    return (Order){0};
}
static Order take(const State *s) { // say yes to the order that pays best
    const Trade *t = &s->world.trade; const Play *p = &s->world.play; const int64_t c = p->cash; int64_t most = 0; int best = -1; const int mill = play_mill(p); int fishery = 0; for (int k = 0; k < WORKS; k++) fishery |= p->works[k].on && p->works[k].size <= BIG && p->works[k].linked;
    if (deals_running(t) >= deals_most(t)) return (Order){0}; int busy = 0; for (int i = 0; i < DEALS; i++) busy |= t->deal[i].on && t->deal[i].good == G_STEEL;
    for (int i = 0; i < OFFERS; i++) { const Deal *d = &t->offer[i]; if (!d->on || (d->good == G_CAN && (!fishery || deals_cans(s, d) > 0)) || (d->good == G_STEEL && (busy || s->world.food.skill < MILL_SKILL || (mill < 0 && c + d->early < mill_takes(s))))) continue; const int64_t v = left_over(s, d, d->good == G_STEEL); if (v > most && c + d->early > (d->pay - v) * (d->good == G_STEEL ? 0 : 1)) { most = v; best = i; } }
    return best < 0 ? (Order){0} : (Order){.what = DO_TAKE, .who = (uint32_t)best};
}
static Order power(const State *s, int sun) { // a plant for whoever has none, then the line
    const Play *p = &s->world.play; const int64_t c = p->cash; Supply u; power_supply(s, &u); int lack, a, b; const int k = power_first(s, &u, &lack); if (k < 0) return (Order){0}; const int hand = p->works[k].size == FARM;
    if (lack == LACK_LINE) { const float m = power_link(s, &u, k, &a, &b); return m > 0 && m * COST_WIRE < c - (hand ? 800000 : 0) ? (Order){.what = DO_LINE, .who = (uint32_t)(a | b << 8)} : (Order){0}; }
    if (hand && lack == LACK_PLANT) return (Order){0}; const int sunny = sun && c > COST_SOLAR + 900000; if (c < (sunny ? COST_SOLAR : COST_GENERATOR) + 100000) return (Order){0}; Pt q[4]; float m[4]; return power_spots(s, sunny ? SOLAR : GENERATOR, q, m, 4) ? (Order){.what = sunny ? DO_SOLAR : DO_GENERATOR, .x = q[0].x, .z = q[0].z} : (Order){0};
}
Order pilot(Pilot *a, const State *s) {
    if (!a->spots) a->spots = lay_spots(s, a->spot, a->road);
    const Play *p = &s->world.play; const Order none = {0}; if (p->tick < a->next) return none; a->next = p->tick + (uint32_t)a->lazy * 120; int64_t c = p->cash; int boats = 0, works = 0, big = 0, small = -1;
    for (int k = 0; k < BOATS; k++) boats += p->boat[k].on;
    for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size <= BIG) works++, big |= p->works[k].size == BIG, small = small < 0 && p->works[k].size == SMALL && !p->works[k].rise ? k : small;
    if (a->farm && play_farm(p) < 0 && !p->sold) { Pt q[8]; float r[8]; const int n = lay_farmland(s, q, r); if (n) return (Order){.what = DO_FARM, .x = q[0].x, .z = q[0].z}; }
    if (!works && !p->sold && !a->farm && c > COST_CANNERY) { Pt q[8]; float r[8]; const int n = lay_spots(s, q, r); if (n) return (Order){.what = DO_CANNERY, .x = q[0].x, .z = q[0].z}; }
    const Order w = power(s, a->sun); if (w.what) return w;
    for (int k = 0; k < WORKS; k++) if (p->works[k].on && !p->works[k].linked && c > 700000) { const Yard *y = &s->town.port; return (Order){.what = DO_ROAD, .who = (uint32_t)k, .x = y->x - y->ox * 53 - y->ax * 8, .z = y->z - y->oz * 53 - y->az * 8}; }
    int64_t owed = 0; if (!a->fish) { const Order o = supply(s, &owed); if (o.what) return o; } c -= owed;
    for (int i = 0; i < DEALS; i++) if (deals_step(s, i) == STEP_STEEL) { c -= mill_takes(s); break; } // the mill comes first: they wait for their steel
    if (!s->world.trade.rail.on && !s->world.railway.count && c > 18000000) { Pt q[1]; float m[1]; if (p->tick % DAY < DAY / 8 && deals_train(s) && lay_stations(s, q, m, 1)) return (Order){.what = DO_RAIL, .x = q[0].x, .z = q[0].z}; }
    { int k; if (play_kiln(p) < 0 && c > COST_KILN + 1500000 && deals_aim(s, &k) == AIM_KILN) { Pt q[8]; float r[8]; if (lay_spots(s, q, r)) return (Order){.what = DO_KILN, .x = q[0].x, .z = q[0].z}; }
      const int aim = deals_aim(s, &k); if ((aim == AIM_SCHOOL && c > COST_SCHOOL + 1000000) || (aim == AIM_FORGE && c > COST_FORGE + 2500000)) { Pt q[8]; float r[8]; if (aim == AIM_SCHOOL ? lay_schools(s, q, r) : lay_spots(s, q, r)) return (Order){.what = aim == AIM_SCHOOL ? DO_SCHOOL : DO_FORGE, .x = q[0].x, .z = q[0].z}; } }
    if (!p->ship.crane && (s->world.trade.done >= 4 || (works && big)) && c > COST_CRANE + 1500000) return (Order){.what = DO_CRANE};
    int starving = 0, crowded = 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size <= BIG && !p->works[k].rise) { starving += p->works[k].raw < 1000; crowded += play_room(p, k) < 5000; }
    if (works && boats < BOATS && starving && p->raw < 7000 && c > play_boat_cost(s) + 200000) return (Order){.what = DO_BOAT};
    if (!a->fish && play_farm(p) < 0 && s->world.trade.done && c > COST_FARM + 500000) { Pt q[8]; float r[8]; const int n = lay_farmland(s, q, r); if (n && c > COST_FARM + 700000 + (int64_t)(r[0] * COST_ROAD)) return (Order){.what = DO_FARM, .x = q[0].x, .z = q[0].z}; }
    const Order o = a->fish || owed || !deals_open(s) ? none : take(s); if (o.what) return o;
    if (!works && p->sold && c > COST_CANNERY + 400000) { Pt q[8]; float r[8]; const int n = lay_spots(s, q, r); if (n) return (Order){.what = DO_CANNERY, .x = q[0].x, .z = q[0].z}; }
    if (works && p->raw > 12000 && crowded && c > COST_BIGGER + 1500000) if (small >= 0) return (Order){.what = DO_BIGGER, .who = (uint32_t)small};
    { Supply u; int from; power_supply(s, &u); const float m = p->sold ? power_light(s, &u, &from) : 0; if (m > 0 && c > (int64_t)(m * COST_WIRE) + 1500000) return (Order){.what = DO_LINE, .who = (uint32_t)(from | TOWN << 8)}; }
    return none;
}

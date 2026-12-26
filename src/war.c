// The war on your own land. A country with a reason sends a fleet, it lies off one of your beaches for some days, and then both armies push.
// No luck and no quick fingers in it: soldiers, guns, ammunition and food decide, and all of them cost money, on both sides.
#include "game.h"
#include "countries.h"
#include "noise.h"
#include <math.h>
#include <string.h>

static uint32_t roll(Siege *w, uint32_t n) { w->dice = w->dice * 1664525u + 1013904223u; return (w->dice >> 8) % n; }
static void tell(State *s, int what, int64_t how) { play_news(&s->world.play, what, how); }
static void stage(State *s, uint32_t to, uint32_t ticks) { Siege *w = &s->world.siege; w->stage = to; w->since = s->world.play.tick; w->until = w->since + ticks; }

// ---- places ----
int war_land(const State *s, float x, float z) { const Yard *y = &s->town.port; const float u = (x - y->x) * y->ax + (z - y->z) * y->az; return u < -120 ? AREA_NORTH : u > 150 ? AREA_SOUTH : AREA_TOWN; } // which part of the country a place is in
int war_taken(const State *s, float x, float z) { const Siege *w = &s->world.siege; return (w->stage == WAR_HELD || (w->stage == WAR_FIGHT && w->again)) && war_land(s, x, z) == (int)w->area; } // nothing works for you there
void war_ready(State *s) { // the two beaches: from the land towards the sea until the sand is wet
    const Yard *y = &s->town.port;
    for (int i = 0; i < 2; i++) {
        const float along = i ? 330.f : -205.f; float x = 0, z = 0, w = -260;
        for (; w < 400; w += 2) { x = y->x + y->ax * along + y->ox * w; z = y->z + y->az * along + y->oz * w; if (ground_at(s, x, z) < .4f) break; }
        s->beach[i] = (Pt){x, z};
    }
}
Pt war_beach(const State *s) { return s->beach[s->world.siege.area == AREA_SOUTH]; }

// ---- what an army needs and does ----
float war_shoots(float men, float guns) { return men * MAN_SHOOTS + guns * GUN_SHOOTS; } // kilos of ammunition in a day of fighting
float war_eats(float men) { return men * MAN_EATS; }
static float part(float have, float need) { return need <= 0 ? 1 : clampf(have / need, 0, 1); }
float war_strength(const Siege *w, int side) { // 1 is one soldier with enough of everything
    const float ammo = part(w->ammo[side], war_shoots(w->men[side], w->guns[side]) / 24), food = part(w->food[side], war_eats(w->men[side]) / 24);
    const int home = side == OURS && !w->again; return (w->men[side] + w->guns[side] * GUN_FIRE) * (.2f + .8f * ammo) * (.5f + .5f * food) * (home ? AT_HOME_EDGE : 1);
}
int war_men_most(const State *s) { return s->town.homes / 10; } // more can't be spared from work
static double worth(const State *s) { const Play *p = &s->world.play; return (double)p->cash / 100 + 10 * fmax(p->makes, 0) / 100; } // dollars: what there is to take
static float they_bring(const State *s) { return clampf((float)(worth(s) / 2250), 400, 9000); }
int64_t war_peace(const State *s) { const Siege *w = &s->world.siege; return (int64_t)(worth(s) * (w->stage == WAR_HELD ? .15 : .25) / 1000) * 100000; } // cents they want for going home
int64_t war_gun_cost(const State *s, int n) { // cents: what doesn't already lie at your port is bought abroad
    double c = 0; const int g[2] = {G_MACH, G_STEEL}; const int32_t need[2] = {GUN_MACH * n, GUN_STEEL * n};
    for (int i = 0; i < 2; i++) { const int32_t buy = need[i] - deals_free(s, g[i]); if (buy <= 0) continue; Seller q[3]; const int m = deals_sellers(s, g[i], 10000, q); double least = 0; for (int k = 0; k < m; k++) if (!q[k].risk && (least <= 0 || (double)q[k].cost < least)) least = (double)q[k].cost; c += (least > 0 ? least / 10000 : nations_price(g[i]) * 300) * buy; }
    return (int64_t)(c / 10000) * 10000;
}

// ---- money and goods ----
static void spent(State *s, int64_t cents) { s->world.siege.spent += (int32_t)(cents / 100); }
static int32_t fetch(State *s, int g, int32_t most) { // from what lies free at the port to the army
    int32_t kg = deals_free(s, g); if (kg > most) kg = most; if (kg <= 0) return 0; Trade *t = &s->world.trade; int32_t *pile = deals_pile(s, g);
    if (g != G_CAN) { const double w = t->worth[g] * kg / *pile; t->worth[g] -= w; s->world.siege.spent += (int32_t)(w / 100); } else s->world.siege.spent += (int32_t)(kg * s->world.play.can_price / 100);
    *pile -= kg; t->used[g] += kg; return kg;
}
static void order_in(State *s, int g, float want) { // ammunition and cans are ordered by themselves: in a hurry from the nearest, else from the cheapest who is in time
    Siege *w = &s->world.siege; Trade *t = &s->world.trade; Play *p = &s->world.play; int64_t have = deals_free(s, g); int slot = -1;
    for (int k = 0; k < CARGOES; k++) if (t->cargo[k].on) { if (t->cargo[k].good == g) have += t->cargo[k].kg; } else if (slot < 0) slot = k;
    int32_t kg = (int32_t)(ceilf((want - (float)have) / 1000) * 1000); if (kg < 1000 || slot < 0) return;
    Seller q[3]; const int n = deals_sellers(s, g, kg, q); int best = -1; const uint32_t left = w->stage == WAR_FIGHT || w->until < p->tick ? 0 : w->until - p->tick;
    for (int i = 0; i < n; i++) if (!q[i].risk && (best < 0 || (q[i].ticks + DAY / 2 <= left ? q[best].ticks + DAY / 2 > left || q[i].cost < q[best].cost : q[best].ticks + DAY / 2 > left && q[i].ticks < q[best].ticks))) best = i;
    if (best < 0) return; const double each = (double)q[best].cost / kg; const int64_t most = p->cash - ZONE_KEEPS; if (each * kg > (double)most) kg = (int32_t)(most / each / 1000) * 1000; if (kg < 1000) return;
    const int64_t cost = (int64_t)(each * kg); book(s, IMPORTS, g, kg, (double)play_spend(p, cost));
    t->cargo[slot] = (Cargo){.on = 1, .from = q[best].who, .good = (uint8_t)g, .kg = kg, .cost = cost, .since = p->tick, .at = p->tick + q[best].ticks}; t->bought[g] += kg; tell(s, NEWS_BOUGHT, slot);
}
float war_line(const State *s) { const Siege *w = &s->world.siege; const float ground = w->stage == WAR_FIGHT ? w->ground : w->stage == WAR_HELD ? 0 : w->stage ? 185 : 215; return -(12 + 118 * (1 - ground / GROUND)); } // how far out from the beach the armies meet. It is always land
float war_carries(const State *s) { // kilos an hour from the port to the beach
    const Play *p = &s->world.play; const Siege *w = &s->world.siege; int way = 0;
    for (int k = 0; k < WORKS; k++) way |= p->works[k].on && p->works[k].linked && !p->works[k].rise && war_land(s, p->works[k].x, p->works[k].z) == (int)w->area;
    return WAR_CARRY * (way ? WAR_ROAD : 1);
}
static void supply(State *s) { // what your army needs, from the port to the beach
    Siege *w = &s->world.siege; Play *p = &s->world.play; const float shoots = war_shoots(w->men[OURS] + w->new_men, w->guns[OURS] + w->new_guns), eats = war_eats(w->men[OURS] + w->new_men);
    if (!p->strike) order_in(s, G_AMMO, shoots * 3 - w->ammo[OURS]); if (deals_free(s, G_CAN) < eats) order_in(s, G_CAN, eats * 2 - w->food[OURS]);
    float line = war_carries(s); const float full[2] = {shoots * 1.5f, eats * 1.5f}, lack[2] = {fmaxf(full[0] - w->ammo[OURS], 0), fmaxf(full[1] - w->food[OURS], 0)}, all = lack[0] + lack[1]; if (all <= 0) return;
    const float meals = (float)fetch(s, G_CAN, (int32_t)fminf(line, lack[1])); w->food[OURS] += meals; w->ammo[OURS] += (float)fetch(s, G_AMMO, (int32_t)fminf(line - meals, lack[0])); // food first, the rest of the trucks take ammunition
}
static void drill(State *s) { // new soldiers and guns come a few every hour, all of them within half a day
    Siege *w = &s->world.siege; const float men = fminf(w->new_men, fmaxf(w->new_men / 6, 25)), guns = fminf(w->new_guns, fmaxf(w->new_guns / 8, .25f));
    w->men[OURS] += men; w->new_men -= men; w->guns[OURS] += guns; w->new_guns -= guns;
    if (w->men[OURS] + w->new_men > 0) { const int64_t c = play_wages(&s->world.play, (int64_t)((w->men[OURS] + w->new_men) * MAN_WAGE / 24)); if (w->stage) spent(s, c); }
}

// ---- how it goes ----
static int reason(const State *s, int i) { return deals_hunts(s, i) ? WHY_GRUDGE : WHY_WEAK; }
static void begins(State *s) { // the likeliest one: near, strong, and best of all with a grudge
    Siege *w = &s->world.siege; const Nations *n = &s->world.earth.n; double sum = 0, v[NATIONS] = {0};
    for (int i = 1; i < NATIONS; i++) { int busy = 0; for (int k = 0; k < WARS; k++) busy |= n->war[k].on && (n->war[k].by == i || n->war[k].at == i) && !deals_hunts(s, i); if (busy) continue; v[i] = sqrt(n->of[i].guns) * pow(clampf(1.6f - (float)nations_far(i), .05f, 1), 2) * (deals_hunts(s, i) ? 6 : 1); sum += v[i]; }
    double at = sum * roll(w, 10000) / 10000; int who = 1; for (int i = 1; i < NATIONS; i++) { if (v[i] <= 0) continue; who = i; if ((at -= v[i]) < 0) break; }
    const float men = they_bring(s); if ((w->men[OURS] + w->guns[OURS] * GUN_FIRE) * AT_HOME_EDGE > men * 1.6f) { w->next = s->world.play.tick + 8 * DAY; tell(s, NEWS_DARED, who); return; } // your army is too strong for them
    int north = 0, south = 0; const Play *p = &s->world.play; for (int k = 0; k < WORKS; k++) if (p->works[k].on) { const int a = war_land(s, p->works[k].x, p->works[k].z); north += a == AREA_NORTH; south += a == AREA_SOUTH; }
    w->who = (uint32_t)who; w->why = (uint32_t)reason(s, who); w->area = north == south ? AREA_NORTH + roll(w, 2) : north > south ? AREA_NORTH : AREA_SOUTH; w->again = 0; w->spent = w->back = 0; w->dead[0] = w->dead[1] = 0; w->hit[0] = w->hit[1] = 0; w->npast = 0;
    w->men[THEIRS] = w->came[0] = men; w->guns[THEIRS] = w->came[1] = roundf(men / 150); w->ammo[THEIRS] = war_shoots(men, w->came[1]) * 2.5f; w->food[THEIRS] = war_eats(men) * 2.5f; w->reserve = 2; w->ground = GROUND / 2;
    Nation *e = &s->world.earth.n.of[who]; const double pays = fmax(e->state, 0) * .2; e->state -= pays; e->firms += pays; e->guns *= .92; // the fleet costs them a fifth of what the state has
    stage(s, WAR_SAILS, WAR_SAIL_DAYS * DAY); if (s->world.play.speed > 1) s->world.play.speed = 1; tell(s, NEWS_FLEET, who);
}
static void ends(State *s, int days) { Siege *w = &s->world.siege; w->last_spent = w->spent; w->again = 0; w->new_men = fmaxf(w->new_men, 0); w->next = s->world.play.tick + (uint32_t)(days + (int)roll(w, 15)) * DAY; stage(s, WAR_NONE, 0); }
static void won(State *s) { // they leave, pay for part of it, and leave guns behind
    Siege *w = &s->world.siege; Play *p = &s->world.play; const int64_t pay = play_earn(p, (int64_t)w->spent * 50); book(s, EXPORTS, GOODS, 0, (double)pay); w->back = (int32_t)(pay / 100);
    const float left = floorf(w->guns[THEIRS] / 3); w->guns[OURS] += left; s->world.earth.n.of[w->who].guns *= .7; s->world.earth.n.grudge[w->who][0] = 0; w->won++; w->men[THEIRS] = w->guns[THEIRS] = 0; tell(s, NEWS_WAR_WON, w->who + 64 * (int64_t)w->back); ends(s, 45);
}
static void fallen(State *s) { // the land is theirs, and a third of the treasury with it
    Siege *w = &s->world.siege; Play *p = &s->world.play; const int64_t lost = play_spend(p, p->cash * 3 / 10); tally_as(s, L_GOODS, L_FINES, lost); spent(s, lost);
    w->ground = 0; w->fallen += !w->again; w->again = 0; stage(s, WAR_HELD, WAR_HOLD_DAYS * DAY); tell(s, NEWS_FALLEN, w->who);
}
static void fight(State *s) { // one hour
    Siege *w = &s->world.siege; const float hours = (float)(s->world.play.tick - w->since) / HOUR; w->hit[0] = war_strength(w, OURS); w->hit[1] = war_strength(w, THEIRS); const float all = w->hit[0] + w->hit[1];
    for (int a = 0; a < 2; a++) { // every shot is gone, and every meal
        const float eats = war_eats(w->men[a]) / 24, fed = part(w->food[a], eats); w->ammo[a] = fmaxf(w->ammo[a] - war_shoots(w->men[a], w->guns[a]) / 24, 0); w->food[a] = fmaxf(w->food[a] - eats, 0);
        const float dead = fminf(w->hit[!a] * .004f * (1 - .6f * fed), w->men[a]); w->men[a] -= dead; w->dead[a] += dead; w->guns[a] *= 1 - .004f * w->hit[!a] / fmaxf(all, 1);
    }
    if ((uint32_t)hours % 12 == 0 && w->reserve > 0) { const float day = fminf(w->reserve, .5f); w->reserve -= day; w->ammo[THEIRS] += war_shoots(w->men[THEIRS], w->guns[THEIRS]) * day; w->food[THEIRS] += war_eats(w->men[THEIRS]) * day; }
    w->ground = clampf(w->ground + 9 * (w->hit[0] - w->hit[1]) / fmaxf(all, 1) * (1 + hours / 48), 0, GROUND);
    if ((uint32_t)hours % 2 == 0) { if (w->npast == WAR_PAST) memmove(w->past, w->past + 1, (WAR_PAST - 1) * sizeof *w->past), w->npast--; w->past[w->npast++] = w->ground; }
    if (w->ground >= GROUND || w->men[THEIRS] < w->came[0] * .25f) won(s); else if (w->ground <= 0) fallen(s);
}
void war_hour(State *s) {
    Siege *w = &s->world.siege; Play *p = &s->world.play; if (!p->made) return; if (!w->dice) w->dice = 0x5eed ^ p->tick;
    drill(s); if (w->stage == WAR_NONE) { // only a country with something to take, and people who can defend it
        if (s->town.homes < 6000 || worth(s) < 1500000) return; if (!w->next) w->next = p->tick + 4 * DAY; if (p->tick >= w->next) begins(s); return; }
    if (w->stage == WAR_HELD) { const int64_t lost = play_spend(p, (int64_t)((double)p->cash * WAR_TAKES / 24)); tally_as(s, L_GOODS, L_FINES, lost); spent(s, lost); }
    supply(s); const float day = 1 / 24.f; if (w->stage != WAR_FIGHT) w->food[OURS] = fmaxf(w->food[OURS] - war_eats(w->men[OURS]) * day / 2, 0);
    if (w->stage == WAR_FIGHT) { fight(s); return; } if (p->tick < w->until) return;
    if (w->stage == WAR_SAILS) { stage(s, WAR_WAITS, WAR_WAIT_DAYS * DAY); tell(s, NEWS_ANCHOR, w->who); }
    else if (w->stage == WAR_WAITS) { w->men[OURS] += (float)s->town.homes / 120; stage(s, WAR_FIGHT, 0); if (p->speed > 1) p->speed = 1; tell(s, NEWS_LANDS, w->who); } // people from the beach villages come with what they have
    else if (w->stage == WAR_HELD) { w->men[THEIRS] = w->guns[THEIRS] = 0; tell(s, NEWS_THEY_LEFT, w->who); ends(s, 15); } // an army on foreign land costs them too much
}
int war_obey(State *s, const Order *o) { // 1: it was for the army
    Siege *w = &s->world.siege; Play *p = &s->world.play;
    if (o->what == DO_MEN) { int n = (int)clampf(o->x, 0, 20000); const int room = war_men_most(s) - (int)(w->men[OURS] + w->new_men); if (n > room) n = room; if (n <= 0 || !play_afford(p, (int64_t)n * MAN_COST)) return 1; play_pay(p, (int64_t)n * MAN_COST); tally_as(s, L_BUILD, L_FINES, (int64_t)n * MAN_COST); if (w->stage) spent(s, (int64_t)n * MAN_COST); w->new_men += (float)n; return 1; }
    if (o->what == DO_GUNS) { const int n = (int)clampf(o->x, 0, 200); const int64_t c = war_gun_cost(s, n); if (n <= 0 || !play_afford(p, c)) return 1; const int g[2] = {G_MACH, G_STEEL}; const int32_t need[2] = {GUN_MACH * n, GUN_STEEL * n}; const int32_t was = w->spent; for (int i = 0; i < 2; i++) fetch(s, g[i], need[i]); if (!w->stage) w->spent = was;
        if (c) { const int64_t paid = play_spend(p, c); book(s, IMPORTS, G_MACH, 0, (double)paid); tally_as(s, L_GOODS, L_FINES, paid); if (w->stage) spent(s, paid); } w->new_guns += (float)n; return 1; }
    if (o->what == DO_PEACE) { if (!w->stage) return 1; const int64_t c = war_peace(s); if (!play_afford(p, c)) return 1; const int64_t paid = play_spend(p, c); book(s, IMPORTS, GOODS, 0, (double)paid); tally_as(s, L_GOODS, L_FINES, paid); spent(s, paid); w->bought_off++; w->men[THEIRS] = w->guns[THEIRS] = 0; tell(s, NEWS_BOUGHT_OFF, w->who); ends(s, 18); return 1; } // who pays once is asked again sooner
    if (o->what == DO_RETAKE) { if (w->stage != WAR_HELD || w->men[OURS] < 1) return 1; w->again = 1; w->ground = GROUND / 4; w->npast = 0; w->reserve = 1; w->ammo[THEIRS] = fmaxf(w->ammo[THEIRS], war_shoots(w->men[THEIRS], w->guns[THEIRS])); w->food[THEIRS] = fmaxf(w->food[THEIRS], war_eats(w->men[THEIRS])); stage(s, WAR_FIGHT, 0); tell(s, NEWS_LANDS, w->who + 64); return 1; }
    if (o->what == DO_SEND_HOME) { if (!w->stage) w->men[OURS] = w->new_men = 0; return 1; }
    return 0;
}

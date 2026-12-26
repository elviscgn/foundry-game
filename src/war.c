// The war on your own land. Take an order from a country at war and the other side is your enemy: when it is stronger than you, it sends a fleet.
// One number decides everything: your strength against theirs. The stronger army pushes the front, and nobody ever takes anybody's money. No luck and no quick fingers in it.
#include "game.h"
#include "countries.h"
#include "noise.h"
#include <math.h>
#include <string.h>

static uint32_t roll(Siege *w, uint32_t n) { w->dice = w->dice * 1664525u + 1013904223u; return (w->dice >> 8) % n; }
static void tell(State *s, int what, int64_t how) { play_news(&s->world.play, what, how); }
static void stage(State *s, uint32_t to, uint32_t ticks) { Siege *w = &s->world.siege; w->stage = to; w->since = s->world.play.tick; w->until = w->since + ticks; w->move = 0; }

// ---- places ----
int war_land(const State *s, float x, float z) { const Yard *y = &s->town.port; const float u = (x - y->x) * y->ax + (z - y->z) * y->az; return u < WAR_NORTH ? AREA_NORTH : u > WAR_SOUTH ? AREA_SOUTH : AREA_TOWN; } // which part of the country a place is in
Pt war_beach(const State *s) { return s->beach[s->world.siege.area == AREA_SOUTH]; }
Front war_shape(const State *s, int edge, float ground) { // the line for one state of the fight. edge: they hold the area and you push in from its edge, or else they come from the sea
    const Siege *w = &s->world.siege; const Yard *y = &s->town.port; const int south = w->area == AREA_SOUTH; const Pt B = war_beach(s); if (!edge) return (Front){B, {y->ox, y->oz}, -(12 + 118 * (1 - ground / GROUND)), WAR_CURVE, 0};
    const float along = (B.x - y->x) * y->ax + (B.z - y->z) * y->az, back = (south ? WAR_SOUTH : WAR_NORTH) - along; return (Front){{B.x + y->ax * back - y->ox * 70, B.z + y->az * back - y->oz * 70}, {south ? y->ax : -y->ax, south ? y->az : -y->az}, WAR_DEEP * ground / GROUND, 0, 0};
}
float war_ground(const State *s, float more) { const Siege *w = &s->world.siege; return clampf(w->ground - w->move * (1 - clampf(((float)(s->world.play.tick % HOUR) + more) / HOUR, 0, 1)), 0, GROUND); } // the front goes on between two hours. more: ticks since the last one, for the picture
Front war_front(const State *s, float more) { // where it is right now, and so whose land is whose
    const Siege *w = &s->world.siege; const float t = clampf(((float)(s->world.play.tick - w->since) + more) / (WAR_LANDING * HOUR), 0, 1); Front f = war_shape(s, (int)w->again, war_ground(s, more)); f.on = w->stage == WAR_HELD || w->stage == WAR_FIGHT; if (w->again) return f;
    if (w->stage == WAR_FIGHT) f.line = mixf(0, f.line, t); /* the land is theirs only as far as their soldiers have come */ if (w->stage == WAR_HELD) f.line -= 900 * t * t, f.bent *= 1 - t; /* they spread over the rest of it */ return f;
}
int war_taken(const State *s, float x, float z) { // is this place theirs? Nothing works for you there. The colours of the war map say the same: see scene.metal
    const Front f = war_front(s, 0); if (!f.on || war_land(s, x, z) != (int)s->world.siege.area) return 0; const float dx = x - f.at.x, dz = z - f.at.z, side = fmaxf(fabsf(dx * f.n.z - dz * f.n.x) - 100, 0); return dx * f.n.x + dz * f.n.z - f.line - side * side * f.bent > 0;
}

// The way your soldiers run from the town to each beach: found once on a rough map of the island, round houses, factories and water.
#define STEP_ 8.f
#define SIDE 160
static float mid_x, mid_z; static uint8_t shut[SIDE * SIDE]; static int32_t from[SIDE * SIDE], todo[SIDE * SIDE];
static int cell(float x, float z) { const int i = (int)floorf((x - mid_x) / STEP_) + SIDE / 2, j = (int)floorf((z - mid_z) / STEP_) + SIDE / 2; return i < 0 || j < 0 || i >= SIDE || j >= SIDE ? -1 : j * SIDE + i; }
static Pt spot(int c) { return (Pt){mid_x + ((float)(c % SIDE - SIDE / 2) + .5f) * STEP_, mid_z + ((float)(c / SIDE - SIDE / 2) + .5f) * STEP_}; }
static void close_round(float x, float z, float r) { for (float a = z - r; a <= z + r; a += STEP_ / 2) for (float b = x - r; b <= x + r; b += STEP_ / 2) if ((a - z) * (a - z) + (b - x) * (b - x) <= r * r) { const int c = cell(b, a); if (c >= 0) shut[c] = 1; } }
int war_room(const State *s, float x, float z, const Pt *taken, int n, float apart) { // can somebody stand here: on dry land, off the roads, and not inside a building
    if (ground_at(s, x, z) < 1.2f || !lay_clear(s, x, z, 4)) return 0; for (int j = 0; j < n; j++) if (hyp(x - taken[j].x, z - taken[j].z) < apart) return 0;
    for (int j = 0; j < WORKS; j++) { const Works *q = &s->world.play.works[j]; if (q->on && hyp(x - q->x, z - q->z) < 27) return 0; } for (int j = 0; j < PLANTS; j++) { const Plant *q = &s->world.trade.power.plant[j]; if (q->on && hyp(x - q->x, z - q->z) < 19) return 0; }
    for (int j = 0; j < s->nblocks; j++) { const Block *q = &s->blocks[j]; if (hyp(x - q->x, z - q->z) < hyp(q->hw, q->hd) + 3) return 0; } return 1;
}
#define DRILL 15 // so many squads stand on the parade ground
void war_wake(State *s) { war_ways(s); raid_ready(s); } // the camp moved
void war_ways(State *s) { // where your soldiers wait in peace, and how they run from there to both beaches
    const Yard *y = &s->town.port; if (y->half <= 0) return; mid_x = y->x - y->ox * 150; mid_z = y->z - y->oz * 150; const int home = play_first(&s->world.play, BASE); Pt gate = {y->x - y->ox * (y->deep + 40), y->z - y->oz * (y->deep + 40)}; int n = 0;
    if (home >= 0) { const Works *w = &s->world.play.works[home]; const float c = cosf(w->turn), q = sinf(w->turn); gate = (Pt){w->x - q * 30, w->z + c * 30}; // in rows on the parade ground, and the big guns in lines on both sides of the wall
        for (int i = 0; i < DRILL; i++) { const float lx = -7.f + 5.2f * (float)(i % 5), lz = 12.5f - 6 * (float)(i / 5); s->camp[n++] = (Pt){w->x + lx * c - lz * q, w->z + lx * q + lz * c}; }
        int m = SQUADS; for (int i = 0; i < 24 && m > n; i++) { const float lx = (i & 1 ? 1.f : -1.f) * (29 + 9 * (float)(i / 10)), lz = 14 - 7 * (float)(i / 2 % 5), x = w->x + lx * c - lz * q, z = w->z + lx * q + lz * c; if (war_room(s, x, z, s->camp, n, 6)) s->camp[--m] = (Pt){x, z}; }
        for (float far = 32; far < 260 && n < m; far += 6) for (int i = 0, all = 6 + (int)(far / 2); i < all && n < m; i++) { const float a = 6.2832f * (float)i / (float)all + w->turn + 1.57f, x = w->x + cosf(a) * far, z = w->z + sinf(a) * far; int near = 0; for (int j = m; j < SQUADS; j++) near |= hyp(s->camp[j].x - x, s->camp[j].z - z) < 8; if (!near && war_room(s, x, z, s->camp, n, 8)) s->camp[n++] = (Pt){x, z}; }
        for (; n < m; n++) s->camp[n] = s->camp[n % DRILL]; n = SQUADS; }
    for (float far = 6; far < 260 && n < SQUADS; far += 6) for (int i = 0, all = 6 + (int)(far / 2); i < all && n < SQUADS; i++) { const float a = 6.2832f * (float)i / (float)all + far, x = gate.x + cosf(a) * far, z = gate.z + sinf(a) * far; if (war_room(s, x, z, s->camp, n, 11)) s->camp[n++] = (Pt){x, z}; }
    for (; n < SQUADS; n++) s->camp[n] = n ? s->camp[n % (n < 4 ? 1 : 4)] : gate;
    for (int c = 0; c < SIDE * SIDE; c++) { const Pt q = spot(c); shut[c] = ground_at(s, q.x, q.z) < .7f; from[c] = -1; }
    for (int j = 0; j < WORKS; j++) { const Works *q = &s->world.play.works[j]; if (q->on) close_round(q->x, q->z, 24); } for (int j = 0; j < PLANTS; j++) { const Plant *q = &s->world.trade.power.plant[j]; if (q->on) close_round(q->x, q->z, 16); }
    for (int j = 0; j < s->nblocks; j++) { const Block *q = &s->blocks[j]; close_round(q->x, q->z, hyp(q->hw, q->hd) * .8f); } for (int j = 0; j < s->town.nhome; j++) { const Home *q = &s->town.home[j]; if (q->is) close_round(q->x, q->z, 7); }
    int start = -1; { const Pt a = home >= 0 ? gate : s->camp[0]; float d = 1e9f; for (int c = 0; c < SIDE * SIDE; c++) { const Pt q = spot(c); const float v = hyp(q.x - a.x, q.z - a.z); if (!shut[c] && v < d) d = v, start = c; } } if (start < 0) return; int at = 0, end = 0; from[start] = start; todo[end++] = start; while (at < end) { const int c = todo[at++], i = c % SIDE, j = c / SIDE; static const int D[8][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}}; for (int k = 0; k < 8; k++) { const int a = i + D[k][0], b = j + D[k][1], q = b * SIDE + a; if (a < 0 || b < 0 || a >= SIDE || b >= SIDE || shut[q] || from[q] >= 0) continue; if (k > 3 && (shut[j * SIDE + a] || shut[b * SIDE + i])) continue; from[q] = c; todo[end++] = q; } }
    for (int e = 0; e < 2; e++) { const Pt B = s->beach[e], to = {B.x - y->ox * 92, B.z - y->oz * 92}; int best = start; float d = 1e9f; for (int k = 0; k < end; k++) { const Pt q = spot(todo[k]); const float v = hyp(q.x - to.x, q.z - to.z); if (v < d) d = v, best = todo[k]; }
        static Pt p[SIDE * 4]; int m = 0; for (int c = best; m < SIDE * 4 - 1; c = from[c]) { p[m++] = spot(c); if (c == start) break; } for (int r = 0; r < 3; r++) for (int i = 1; i + 1 < m; i++) p[i] = (Pt){(p[i - 1].x + 2 * p[i].x + p[i + 1].x) / 4, (p[i - 1].z + 2 * p[i].z + p[i + 1].z) / 4}; // from the beach back to the town, and its corners rounded
        WarWay *w = &s->warway[e]; w->n = 0; w->len = 0; for (int i = m - 1; i >= 0; i -= 2) { if (w->n >= WARWAY) break; if (w->n) w->len += hyp(p[i].x - w->p[w->n - 1].x, p[i].z - w->p[w->n - 1].z); w->at[w->n] = w->len; w->p[w->n++] = p[i]; } }
}
void war_ready(State *s) { // the two beaches: from the land towards the sea until the sand is wet
    const Yard *y = &s->town.port;
    for (int i = 0; i < 2; i++) {
        const float along = i ? 330.f : -205.f; float x = 0, z = 0, w = -260;
        for (; w < 400; w += 2) { x = y->x + y->ax * along + y->ox * w; z = y->z + y->az * along + y->oz * w; if (ground_at(s, x, z) < .4f) break; }
        s->beach[i] = (Pt){x, z};
    }
    war_ways(s);
}

// ---- how strong ----
float war_strong(float men, float guns) { return men + guns * GUN_FIRE; } // the only thing that counts
float war_strength(const Siege *w, int side) { return war_strong(w->men[side], w->guns[side]); } // of those at the front
void war_coming(const Siege *w, float *men, float *guns) { *men = w->new_men; *guns = w->new_guns; for (int i = 0; i < MARCHES; i++) *men += w->march[i].men, *guns += w->march[i].guns; } // yours who are still on their way
float war_ours(const Siege *w) { float men, guns; war_coming(w, &men, &guns); return war_strength(w, OURS) + war_strong(men, guns); }
int war_men(const State *s) { float men, guns; war_coming(&s->world.siege, &men, &guns); return (int)(s->world.siege.men[OURS] + men + .5f); }
int war_men_most(const State *s) { return s->town.homes / 10; } // more can't be spared from work
static double worth(const State *s) { const Play *p = &s->world.play; return (double)p->cash / 100 + 10 * fmax(p->makes, 0) / 100; } // dollars
static void they_bring(const State *s, float *men, float *guns) { *men = roundf(clampf((float)(worth(s) / 2250), 400, 9000)); *guns = roundf(*men / 150); } // the richer you are, the more they send
int war_enemy(const State *s) { int who = 0; for (int i = 1; i < NATIONS; i++) if (deals_hunts(s, i) && (!who || s->world.earth.n.of[i].guns > s->world.earth.n.of[who].guns)) who = i; return who; } // the strongest country that is your enemy. 0: you have none
float war_threat(const State *s) { float men, guns; they_bring(s, &men, &guns); return war_strong(men, guns); } // how strong an enemy would come today
float war_wants(const State *s) { const Siege *w = &s->world.siege; const float they = w->stage && w->stage != WAR_LEAVES ? war_strength(w, THEIRS) : war_enemy(s) ? war_threat(s) : 0; return fmaxf(they * 1.1f - war_ours(w), 0); } // how much is missing until you are a tenth stronger than they are
int war_small(const State *s) { return s->town.homes < 6000 || worth(s) < 1500000; } // nobody sends a fleet to a village

// ---- what it costs ----
static const int PART[WAR_PARTS] = {G_MACH, G_STEEL, G_CEMENT, G_AMMO};
static double abroad(const State *s, int g) { Seller q[3]; const int m = deals_sellers(s, g, 10000, q); double least = 0; for (int k = 0; k < m; k++) if (!q[k].risk && (least <= 0 || (double)q[k].cost < least)) least = (double)q[k].cost; return least > 0 ? least / 10000 : nations_price(g) * 300; } // cents for a kilo from whoever sells it cheapest
int64_t war_parts(const State *s, const int32_t need[WAR_PARTS]) { // cents: what doesn't already lie at your port is bought abroad
    double c = 0; const int *g = PART;
    for (int i = 0; i < WAR_PARTS; i++) { const int32_t buy = need[i] - deals_free(s, g[i]); if (buy > 0) c += abroad(s, g[i]) * buy; }
    return (int64_t)c;
}
int64_t war_gun_cost(const State *s, int n) { return war_parts(s, (int32_t[WAR_PARTS]){GUN_MACH * n, GUN_STEEL * n}) / 10000 * 10000; }
int war_parts_for(const State *s) { const int32_t m = deals_free(s, G_MACH) / GUN_MACH, t = deals_free(s, G_STEEL) / GUN_STEEL; return m < t ? m : t; } // so many guns can be made from what lies at your port
int64_t war_ready_cost(const State *s, int *men, int *guns) { // the cheapest way to be a little stronger than they are: guns as long as one costs less than the soldiers it stands for, then soldiers, and more guns when nobody is left to sign up. Cents
    const float need = ceilf(war_wants(s)); *men = *guns = 0; if (need <= 0) return 0; const int most = (int)ceilf(need / GUN_FIRE), room = war_men_most(s) - war_men(s) > 0 ? war_men_most(s) - war_men(s) : 0; int64_t was = 0;
    while (*guns < most) { const int64_t c = war_gun_cost(s, *guns + 1); if (c - was > (int64_t)(GUN_FIRE * MAN_COST)) break; was = c; ++*guns; }
    const float left = need - (float)*guns * GUN_FIRE; if (left > 0) { *men = (int)fminf(ceilf(left / 10) * 10, (float)room); if (left > (float)*men) *guns += (int)ceilf((left - (float)*men) / GUN_FIRE); } return (int64_t)*men * MAN_COST + (*guns ? war_gun_cost(s, *guns) : 0);
}
int64_t war_air_cost(const State *s, int n) { return war_parts(s, (int32_t[WAR_PARTS]){AIR_MACH * n, AIR_STEEL * n, 0, AIR_AMMO * n}) / 10000 * 10000; }
static void spent(State *s, int64_t cents) { if (s->world.siege.stage) s->world.siege.spent += (int32_t)(cents / 100); }
static void fetch(State *s, int g, int32_t most) { // from what lies free at the port to the army
    int32_t kg = deals_free(s, g); if (kg > most) kg = most; if (kg <= 0) return; Trade *t = &s->world.trade; int32_t *pile = deals_pile(s, g); const double w = t->worth[g] * kg / *pile; t->worth[g] -= w; spent(s, (int64_t)w); *pile -= kg; t->used[g] += kg;
}
void war_take(State *s, const int32_t need[WAR_PARTS], int64_t c) { // what lies at the port goes into it, the rest is paid
    for (int i = 0; i < WAR_PARTS; i++) fetch(s, PART[i], need[i]); if (c <= 0) return; const int64_t paid = play_spend(&s->world.play, c); book(s, IMPORTS, G_MACH, 0, (double)paid); tally_as(s, L_GOODS, L_FINES, paid); spent(s, paid);
}

// ---- ammunition: an item like any other. It lies at the port, and every hour of fighting takes some ----
static float burns(float men, float guns) { return men * AMMO_MAN + guns * AMMO_GUN; }
float war_burns(const State *s) { const Siege *w = &s->world.siege; float men, guns; war_coming(w, &men, &guns); return burns(w->men[OURS] + men, w->guns[OURS] + guns); }
float war_hours(const State *s) { const Siege *w = &s->world.siege; const float have = w->stage == WAR_HELD ? 0 : w->stage == WAR_FIGHT ? w->ground / GROUND : .5f; return 10 + AMMO_HOURS * (1 - have); }
float war_lasts(const State *s) { const float b = war_burns(s); return b > 0 ? (float)deals_free(s, G_AMMO) / b : 0; }
float war_fires(const State *s) { const float b = burns(s->world.siege.men[OURS], s->world.siege.guns[OURS]); return b <= 0 ? 1 : AMMO_DRY + (1 - AMMO_DRY) * fminf((float)deals_free(s, G_AMMO) / b, 1); }
int32_t war_ammo_need(const State *s) { return (int32_t)ceilf(war_burns(s) * war_hours(s) / ITEM) * ITEM; } // for the soldiers and guns you have, for a whole fight
int32_t war_ammo_short(const State *s, int men, int guns) { const float n = (war_burns(s) + burns((float)men, (float)guns)) * war_hours(s) - (float)deals_free(s, G_AMMO); return n <= 0 ? 0 : (int32_t)ceilf(n / ITEM) * ITEM; }
int64_t war_ammo_cost(const State *s, int32_t kg) { return (int64_t)(abroad(s, G_AMMO) * kg) / 10000 * 10000; }
static void ammo(State *s, int32_t kg, double cents) { Trade *t = &s->world.trade; t->stock[G_AMMO] += kg; t->worth[G_AMMO] += cents; t->bought[G_AMMO] += kg; t->kept[G_AMMO] += kg; } // onto the quay. No ship takes it away
void war_loads(State *s) { fetch(s, G_AMMO, AMMO_LOAD); }
void arms_ready(State *s) { Arms *a = &s->world.arms; if (a->on) return; a->on = 1; a->part = 0; market_deeper(s); const int32_t kg = (int32_t)(war_burns(s) * war_hours(s)) / ITEM * ITEM; if (s->world.play.made && kg > 0) ammo(s, kg, 0); } // soldiers of an older save had it in their price, so they get it now

// ---- how it goes ----
static void march(State *s) { // whoever signed up in the last hour leaves the town together. They count at the front once they are there
    Siege *w = &s->world.siege; const uint32_t now = s->world.play.tick;
    for (int i = 0; i < MARCHES; i++) { March *m = &w->march[i]; if ((m->men > 0 || m->guns > 0) && now - m->since >= WAR_MARCH * HOUR) w->men[OURS] += m->men, w->guns[OURS] += m->guns, *m = (March){0}; }
    if (w->new_men <= 0 && w->new_guns <= 0) return; if (!w->stage) { w->men[OURS] += w->new_men; w->guns[OURS] += w->new_guns; w->new_men = w->new_guns = 0; return; } // in peace they stay in the camp by the town
    int at = -1, last = 0; for (int i = 0; i < MARCHES; i++) { if (w->march[i].men <= 0 && w->march[i].guns <= 0) { if (at < 0) at = i; } else if (w->march[i].since >= w->march[last].since) last = i; } if (at < 0) at = last; else w->march[at].since = now;
    w->march[at].men += w->new_men; w->march[at].guns += w->new_guns; w->new_men = w->new_guns = 0;
}
static void begins(State *s, int who) {
    Siege *w = &s->world.siege; int north = 0, south = 0; const Play *p = &s->world.play; for (int k = 0; k < WORKS; k++) if (p->works[k].on) { const int a = war_land(s, p->works[k].x, p->works[k].z); north += a == AREA_NORTH; south += a == AREA_SOUTH; }
    w->who = (uint32_t)who; w->why = WHY_GRUDGE; w->area = north == south ? AREA_NORTH + roll(w, 2) : north > south ? AREA_NORTH : AREA_SOUTH; w->again = 0; w->spent = 0; w->dead[0] = w->dead[1] = 0; w->ground = GROUND / 2;
    they_bring(s, &w->men[THEIRS], &w->guns[THEIRS]); w->came[0] = w->men[THEIRS]; w->came[1] = w->guns[THEIRS];
    Nation *e = &s->world.earth.n.of[who]; const double pays = fmax(e->state, 0) * .2; e->state -= pays; e->firms += pays; e->guns *= .92; // the fleet costs them a fifth of what the state has
    war_ways(s); stage(s, WAR_SAILS, WAR_SAIL_DAYS * DAY); if (s->world.play.speed > 1) s->world.play.speed = 1; tell(s, NEWS_FLEET, who);
}
static void won(State *s) { // they run for their boats and leave some guns behind
    Siege *w = &s->world.siege; w->ground = GROUND; w->guns[OURS] += floorf(w->guns[THEIRS] / 3); s->world.earth.n.of[w->who].guns *= .7; s->world.earth.n.grudge[w->who][0] = 0; w->won++; w->last_spent = w->spent; tell(s, NEWS_WAR_WON, w->who); stage(s, WAR_LEAVES, WAR_LEAVE_DAYS * DAY);
}
static void fallen(State *s) { Siege *w = &s->world.siege; w->ground = 0; w->fallen += !w->again; tell(s, NEWS_FALLEN, w->who); stage(s, WAR_HELD, 0); } // the land is theirs until you take it back. Your money stays yours
static void fight(State *s) { // one hour: each side loses as much as the other is strong, so the stronger one stays the stronger one
    Siege *w = &s->world.siege; const float hours = (float)(s->world.play.tick - w->since) / HOUR, b = war_strength(w, THEIRS); float a = war_strength(w, OURS); if (!w->again && hours < WAR_LANDING) return; // they are still coming up the beach
    const float slow = s->gunner.on ? GUN_SLOW : 1; a *= war_fires(s); { Arms *m = &s->world.arms; m->part += slow * burns(w->men[OURS], w->guns[OURS]); const int32_t kg = (int32_t)m->part; m->part -= (float)kg; fetch(s, G_AMMO, kg); } const float hit[2] = {a, b}; for (int e = 0; e < 2; e++) { if (hit[e] <= 0) continue; const float gone = slow * fminf(.004f * hit[!e] / hit[e], .25f); w->dead[e] += w->men[e] * gone; w->men[e] *= 1 - gone; w->guns[e] *= 1 - gone; if (e == THEIRS && w->men[e] < 1) w->men[e] = w->guns[e] = 0; } // when their last soldier is gone they give up their guns. Yours come with people of their own
    const float edge = (a - b) / fmaxf(a + b, 1), was = w->ground; w->ground = clampf(was + slow * ((edge >= 0 ? 1.5f : -1.5f) + 6 * edge), 0, GROUND); w->move = w->ground - was; if (w->ground >= GROUND) won(s); else if (w->ground <= 0) fallen(s);
}
void war_hour(State *s) {
    Siege *w = &s->world.siege; Play *p = &s->world.play; if (!p->made) return; if (!w->dice) w->dice = 0x5eed ^ p->tick;
    raid_hour(s); march(s); switch (w->stage) {
    case WAR_NONE: { const int who = war_enemy(s); if (!who || war_small(s)) { w->next = 0; return; } if (!w->next) w->next = p->tick + (3 + roll(w, 4)) * DAY; // an enemy needs some days to get its fleet together
        if (p->tick < w->next) return; if (war_ours(w) >= war_threat(s)) { w->next = p->tick + 8 * DAY; tell(s, NEWS_DARED, who); } else begins(s, who); return; }
    case WAR_SAILS: if (p->tick >= w->until) stage(s, WAR_WAITS, WAR_WAIT_DAYS * DAY), tell(s, NEWS_ANCHOR, w->who); return;
    case WAR_WAITS: if (p->tick >= w->until) { stage(s, WAR_FIGHT, 0); if (p->speed > 1) p->speed = 1; tell(s, NEWS_LANDS, w->who); } return;
    case WAR_FIGHT: fight(s); return;
    case WAR_HELD: if (p->tick - w->since >= WAR_LANDING * HOUR) w->again = 1; if (w->men[THEIRS] > w->came[0] * .4f) w->men[THEIRS] *= 1 - .015f / 24, w->guns[THEIRS] *= 1 - .015f / 24; return; // every day some of them sail home
    case WAR_LEAVES: if (p->tick >= w->until) { w->men[THEIRS] = w->guns[THEIRS] = 0; w->next = 0; stage(s, WAR_NONE, 0); } return; }
}
int war_obey(State *s, const Order *o) { // 1: it was for the army
    if (o->what == DO_JOIN) { gunner_join(s); return 1; }
    Siege *w = &s->world.siege; Play *p = &s->world.play;
    if (o->what == DO_MEN) { int n = (int)clampf(o->x, 0, 20000); const int room = war_men_most(s) - war_men(s); if (n > room) n = room; const int64_t c = (int64_t)n * MAN_COST; if (n <= 0 || !play_afford(p, c)) return 1; play_pay(p, c); tally_as(s, L_BUILD, L_FINES, c); spent(s, c); w->new_men += (float)n; return 1; }
    if (o->what == DO_GUNS) { const int n = (int)clampf(o->x, 0, 200); const int64_t c = war_gun_cost(s, n); if (n <= 0 || !play_afford(p, c)) return 1; war_take(s, (int32_t[WAR_PARTS]){GUN_MACH * n, GUN_STEEL * n}, c); w->new_guns += (float)n; return 1; }
    if (o->what == DO_READY) { int men, guns; const int64_t c = war_ready_cost(s, &men, &guns); const int32_t kg = war_ammo_short(s, men, guns); if (!play_afford(p, c + war_ammo_cost(s, kg))) return 1; if (kg) war_obey(s, &(Order){.what = DO_AMMO, .x = (float)(kg / ITEM)}); if (men) war_obey(s, &(Order){.what = DO_MEN, .x = (float)men}); if (guns) war_obey(s, &(Order){.what = DO_GUNS, .x = (float)guns}); return 1; }
    if (o->what == DO_AMMO) { const int32_t kg = (int32_t)clampf(o->x, 0, 100000) * ITEM; const int64_t c = war_ammo_cost(s, kg); if (kg <= 0 || !play_afford(p, c)) return 1; const int64_t paid = play_spend(p, c); book(s, IMPORTS, G_AMMO, kg, (double)paid); ammo(s, kg, (double)paid); return 1; } // the war has cost it once it is shot
    if (o->what == DO_RETAKE) { if (w->stage != WAR_HELD || !w->again || war_strength(w, OURS) <= war_strength(w, THEIRS)) return 1; w->ground = 0; stage(s, WAR_FIGHT, 0); tell(s, NEWS_LANDS, w->who + 64); return 1; } // from the edge, and every bit of it has to be won
    if (o->what == DO_SEND_HOME) { if (!w->stage) w->men[OURS] = w->new_men = 0; return 1; }
    return raid_obey(s, o);
}

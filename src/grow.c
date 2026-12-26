// How the home town grows. People come where there is work and food: every few seconds one more house goes up beside a street, and the street reaches as far as its last house.
#include "game.h"
#include "home.h"
#include "models.h"
#include "noise.h"
#include <string.h>

static int logged(const Food *f) { int n = 0; for (int i = 0; i < HOMES / 32; i++) n += __builtin_popcount(f->stands[i]); return n; }
static void note(State *s, int i) { Food *f = &s->world.food; const int n = logged(f); f->order[n] = (uint16_t)i; f->after[n] = (uint16_t)(s->world.play.nlaid + (uint32_t)power_plants(s) + s->world.trade.rail.on); f->stands[i / 32] |= 1u << (i & 31); }
static int block_home(const Food *f, int i) { return f->order[f->round ? i % f->round : i]; } // the house that apartment block i stands on: the oldest first, and then round again
static void count(State *s) { // how many houses and people there are, and what each house has become: the older ones are built bigger as more come after them
    Town *t = &s->town; const Food *f = &s->world.food; const uint32_t now = s->world.play.tick; t->stood = 0; for (int i = 0; i < t->nhome; i++) t->stood += t->home[i].is; t->homes = (f->village ? VILLAGE_PEOPLE : HOME_PEOPLE) + (f->grown > 1 ? f->grown - 1 : 0) * HOUSEHOLD + f->blocks * BLOCK_MORE; uint8_t tall[HOMES] = {0}; for (int i = 0; i < f->blocks; i++) tall[block_home(f, i)] = f->round && i >= f->round ? 5 : 4;
    for (int i = 0, n = 0; i < t->nhome; i++) { Home *h = &t->home[i]; if (!h->is) continue; const float best = s->world.trade.power.best, after = (float)(t->stood - ++n) * (1 + best) + 45 * best, j = rnd(i, 7, 977); const uint8_t kind = tall[i] ? tall[i] : after > 170 + 120 * j && h->far < 190 ? 3 : after > 50 + 90 * j ? 2 : 1; if (kind != h->kind) { h->was = h->kind; h->kind = kind; if (h->was) h->born = now; } }
}
void grow_follow(State *s, const float port[WORKS], const float len[WORKS]) { // the ways changed: the trucks go on from where they are
    Play *p = &s->world.play; for (int i = 0; i < LORRIES; i++) { Lorry *l = &p->lorry[i]; const int k = l->works; const Loop *o = &s->loop[k]; if (!l->on || !o->n || port[k] < 1 || (o->port == port[k] && o->len == len[k])) continue; if (l->doing == TO_PORT) l->at *= o->port / port[k]; else if (l->doing == AT_PORT) l->at = o->port; else if (l->doing == TO_WORKS) l->at = o->port + (l->at - port[k]) * (o->len - o->port) / fmaxf(len[k] - port[k], 1); }
}
static void reroute(State *s) { float port[WORKS], len[WORKS]; for (int k = 0; k < WORKS; k++) port[k] = s->loop[k].port, len[k] = s->loop[k].len; lay_loops(s); grow_follow(s, port, len); lay_lamps(s); } // new pieces of street can be a shorter way
static int again; // how many of the houses stand again while a game loads
void grow_again(State *s, int built) { // the houses that went up before you built the next thing. In the same order as then, so the ground comes out the same
    Town *t = &s->town; const Food *f = &s->world.food; if (!f->grown) return; const int all = logged(f), first = all - (f->grown - 1);
    while (again < all && f->after[again] <= built) { const int to = again < first ? first : again + 1; for (int i = again; i < to; i++) if (f->order[i] < t->nhome) t->home[f->order[i]].is = 1; int n[STREETS]; for (int k = 0; k < t->nstreet; k++) n[k] = t->way[k].n; town_open(s); for (int k = 0; k < t->nstreet; k++) if (!again || t->way[k].n != n[k]) lay_street(s, k, 0, t->way[k].n - 1); for (int i = again; i < to; i++) if (f->order[i] < t->nhome) lay_house(s, f->order[i]); again = to; }
}
void grow_wake(State *s) { // after loading or making a world: the houses that stood, and everything you built, once more
    Town *t = &s->town; Food *f = &s->world.food; for (int i = 0; i < t->nhome; i++) t->home[i].is = 0; again = 0; town_open(s); lay_wake(s);
    if (!f->grown) { int n = 0; memset(f->stands, 0, sizeof f->stands); for (int i = 0; i < t->nhome && n < (f->village ? VILLAGE_HOMES : HOMES_FIRST); i++) if (lay_free(s, i)) note(s, i), n++; f->grown = 1; grow_again(s, 1 << 20); }
    roads_paint(s, 0, RMAP); lay_loops(s); lay_cables(s); count(s); for (int i = 0; i < f->blocks; i++) lay_taller(s, block_home(f, i));
}
int grow_wants(const State *s) { const int work = play_hands(&s->world.play), men = war_men(s), more = work * 3 / 2; return (s->world.food.village ? VILLAGE_HOMES + (more < VILLAGE_MORE ? more : VILLAGE_MORE) : HOMES_FIRST) + (work * PEOPLE_A_JOB + men * HANDS_IN) / HOUSEHOLD + (int)(40 * s->world.trade.power.best); } // houses for everyone who would come for the work there is
static int rooms(const State *s) { return s->town.stood + s->world.food.blocks * (BLOCK_MORE / HOUSEHOLD); } // how many households the town has a home for
int grow_taller(const State *s) { const int n = s->world.food.blocks; if (n >= BLOCKS_FIRST && !play_missing(s)) return 0; return rooms(s) < grow_wants(s); } // an old house could become an apartment block, and somebody would live in it
int grow_why(const State *s) { // what the town is doing
    const Play *p = &s->world.play; return p->strike || p->hunger > HUNGRY ? GROW_HUNGRY : rooms(s) >= grow_wants(s) ? GROW_NO_WORK : s->town.full ? GROW_FULL : GROW_YES;
}
enum { TOLD = 15 }; static const int AT[TOLD] = {500, 1000, 2000, 4000, 8000, 10000, 14000, 20000, 30000, 40000, 60000, 80000, 100000, 150000, 200000}; // worth telling
static void one(State *s) {
    Town *t = &s->town; Food *f = &s->world.food; int i = 0; while (i < t->nhome && (t->home[i].is || !lay_free(s, i))) i++; t->full = i == t->nhome; if (t->full) return;
    int from[STREETS], n[STREETS]; for (int k = 0; k < t->nstreet; k++) from[k] = t->street[k].lo, n[k] = t->way[k].n; Home *h = &t->home[i]; h->is = 1; h->born = s->world.play.tick; note(s, i); f->grown++;
    if (town_open(s)) { float z0 = 1e9f, z1 = -1e9f; for (int k = 0; k < t->nstreet; k++) { const Way *a = &t->way[k]; if (a->n == n[k]) continue; lay_street(s, k, 0, a->n - 1); const int gone = n[k] ? from[k] - t->street[k].lo : 0; for (int e = 0; e < a->n; e++) if (!n[k] || e <= gone + 1 || e >= gone + n[k] - 2) z0 = fminf(z0, a->z[e]), z1 = fmaxf(z1, a->z[e]); } if (z1 > z0) roads_paint(s, (int)(z0 - 14 + WORLD / 2), (int)(z1 + 14 + WORLD / 2)); reroute(s); }
    lay_house(s, i); const int was = t->homes; count(s); for (int k = 0; k < TOLD; k++) if (was < AT[k] && t->homes >= AT[k]) play_news(&s->world.play, NEWS_GROWN, AT[k]);
}
static int taller(State *s) { // cement at the harbour: the oldest house makes way for five floors of homes
    Town *t = &s->town; Food *f = &s->world.food; if (!grow_taller(s) || !deals_use(s, G_CEMENT, BLOCK_TAKES)) return 0; if (!f->round && f->blocks >= s->town.stood) f->round = f->blocks; const int i = block_home(f, f->blocks++), was = t->homes; count(s); t->home[i].born = s->world.play.tick; lay_taller(s, i);
    if (f->blocks == 1 || f->blocks % 10 == 0) play_news(&s->world.play, NEWS_BLOCK, f->blocks); for (int k = 0; k < TOLD; k++) if (was < AT[k] && t->homes >= AT[k]) play_news(&s->world.play, NEWS_GROWN, AT[k]); return 1;
}
void grow_hour(State *s) { // a big factory fills up faster than a small one, but never all at once
    const float lit = s->world.trade.power.lit; if (lit > 0) count(s); /* with light, houses get bigger */ Food *f = &s->world.food; const int why = grow_why(s); if (why != GROW_YES && why != GROW_FULL) return; /* full: look again now and then, something may have gone */ f->growing += (f->village && s->town.stood < VILLAGE_MORE ? .9f : .3f) * clampf((float)(grow_wants(s) - rooms(s)) / 40, .3f, 1) * (1 + lit); if (f->growing >= 1) { f->growing -= 1; if (!taller(s)) one(s); }
}
int grow_model(const Home *h, float *tall, uint32_t tick) { // what to draw for a house, and how much of its height is up
    const uint32_t v = (uint32_t)(h->x * 7 + h->z * 13 + 9000); static const uint8_t HUT[4] = {0, 2, 1, 3}; const float up = h->born && tick - h->born < RISES ? (float)(tick - h->born) / RISES : 1, low = h->was ? .45f : .04f; *tall = low + (1 - low) * up * up * (3 - 2 * up); if (h->kind == 5) { *tall *= .62f + .04f * (float)(v % 4); return M_TOWER + 2 + (int)(v & 1); } if (h->kind == 4) { static const float HIGH[5] = {.78f, .70f, .74f, .66f, .72f}; *tall *= HIGH[v % 5]; return M_BLOCK + (int)(v % 5); }
    return h->kind == 3 ? M_SHOP + (int)(v & 3) : h->kind == 2 ? M_HOUSE + (int)(v % 6) : M_SWAHILI + HUT[v & 3];
}

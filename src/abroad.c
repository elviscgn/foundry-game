// The rest of the world while you build: when its days pass, who buys your cans, how rich everyone is, and how that changed. What the countries themselves do is in nations.c.
#include <math.h>
#include "game.h"
#include "countries.h"
#include <string.h>
#ifndef WORLD_FILE
#define WORLD_FILE "assets/world.bin"
#endif
__asm__(".section __TEXT,__const\n.globl _world_start\n.p2align 4\n_world_start:\n.incbin \"" WORLD_FILE "\"\n.text\n");
extern const Start world_start; // the world as it is on your first day: eight years, worked out before by tools/bake.c

float world_gdp(const State *s, int i) { return i ? nations_gdp(&s->world.earth.n.of[i]) : play_gdp(s); } // dollars a year for each person
static double cans(const Nations *n) { double p = 0; for (int i = 1; i < NATIONS; i++) p += nations_pays(n, i, G_CAN) / (NATIONS - 1); return p; }
static void look(State *s) { // your place, and who pays the most for a can
    Abroad *e = &s->world.earth; Nations *n = &e->n; const float you = play_gdp(s); uint32_t place = 1; int below = 0; for (int i = 1; i < NATIONS; i++) { const float x = nations_gdp(&n->of[i]); if (x > you) place++; else if (!below || x > nations_gdp(&n->of[below])) below = i; }
    n->place = place; if (!n->best) n->best = place; if (place < n->best) { n->best = place; nations_passed(n, below, (int)place); play_news(&s->world.play, NEWS_PASSED, below + 100 * (int64_t)place); }
    int buyer = e->buyer ? (int)e->buyer : 1; for (int i = 1; i < NATIONS; i++) if (nations_pays(n, i, G_CAN) > nations_pays(n, buyer, G_CAN) * (e->buyer ? 1.1 : 1)) buyer = i; e->buyer = (uint32_t)buyer; // they stay with you until somebody pays a tenth more
    e->cans = (float)(cans(n) / cans(&world_start.n));
}
static void remember(State *s, float day) { // the line in the graph. When it is full every second point goes, and from then on they lie twice as far apart
    Past *q = &s->world.earth.past; if (q->n == PAST) { int m = 0; for (int k = 0; k < PAST; k += 2) { q->day[m] = q->day[k]; for (int i = 0; i < NATIONS; i++) q->of[i][m] = q->of[i][k]; m++; } q->n = (uint32_t)m; q->every *= 2; }
    q->day[q->n] = day; for (int i = 0; i < NATIONS; i++) q->of[i][q->n] = world_gdp(s, i); q->n++; q->next = day + q->every;
}
static float today(const State *s) { return (float)s->world.play.tick / DAY; }
static void rescale(Abroad *e) { // the graph of an older game, in the new dollars
    if (e->scale) return; for (int i = 1; i < NATIONS; i++) for (uint32_t k = 0; k < e->past.n; k++) e->past.of[i][k] = 25500 * powf(e->past.of[i][k] / 11425, 2 / 1.53f);
    e->scale = 1;
}
void abroad_wake(State *s) {
    Abroad *e = &s->world.earth; if (!s->world.play.made) return;
    if (e->n.made) rescale(e);
    if (e->n.made) return; memset(e, 0, sizeof *e); e->n = world_start.n; e->scale = 1; Past *q = &e->past; q->every = 1; q->n = BEFORE; const float now = today(s);
    for (int k = 0; k < BEFORE; k++) { q->day[k] = now + (float)(k - BEFORE); q->of[0][k] = q->day[k] < 0 ? play_gdp_first(s) : 0; for (int i = 1; i < NATIONS; i++) q->of[i][k] = world_start.was[i][k]; } // 0: nobody wrote it down
    look(s); remember(s, now);
}
void abroad_tick(State *s, const Order *o) {
    if (s->world.play.made) books_day(s);
    const Play *p = &s->world.play; Abroad *e = &s->world.earth; if (!p->made) return; rescale(e); if (o->what && o->what != DO_SPEED) e->n.dice = (e->n.dice ^ (p->tick + 1ull) * 0x9E3779B97F4A7C15ull) | 1; // whatever you do, the world's luck turns out another way
    e->n.next += p->speed; if (e->n.next < EARTH_DAY) return; e->n.next -= EARTH_DAY; nations_day(&e->n); look(s); if (today(s) >= e->past.next) remember(s, today(s));
}

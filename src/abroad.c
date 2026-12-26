// The rest of the world while you build: when its days pass, who buys your cans, how rich everyone is, and how that changed. What the countries themselves do is in nations.c.
#include <math.h>
#include "game.h"
#include "countries.h"
#include "home.h"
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
    int buyer = e->buyer ? (int)e->buyer : 1; if (deals_hunts(s, buyer)) buyer = buyer % (NATIONS - 1) + 1; for (int i = 1; i < NATIONS; i++) if (!deals_hunts(s, i) && nations_pays(n, i, G_CAN) > nations_pays(n, buyer, G_CAN) * (e->buyer ? 1.1 : 1)) buyer = i; e->buyer = (uint32_t)buyer; // they stay with you until somebody pays a tenth more
    e->cans = (float)(cans(n) / cans(&world_start.n));
}
void world_measure(const State *s, int by, float has[NATIONS]) { // the same thing for every country, as it is today
    const Nations *n = &s->world.earth.n; float usd[BOOK_GOODS], kg[BOOK_GOODS], most = 1; for (int c = 1; c < NATIONS; c++) most = fmaxf(most, (float)n->of[c].guns);
    for (int c = 0; c < NATIONS; c++) { const float people = c ? (float)COUNTRY[c].people * 1e6f : (float)s->town.homes;
        has[c] = by == BY_EACH ? world_gdp(s, c) : by == BY_ALL ? world_gdp(s, c) * people : by == BY_PEOPLE ? people : by == BY_SKILL ? 100 * (c ? nations_skill(&n->of[c]) : s->world.food.skill) : by == BY_EXPORTS ? c ? nations_sells(n, c) : 365 * books_a_day(s, 0, EXPORTS, usd, kg) : c ? fmaxf(1, 100 * (float)n->of[c].guns / most) : 0; }
}
float world_past(const State *s, int by, int c, int k) { // and as it was at a point of the graph
    const Past *q = &s->world.earth.past; const Kept *m = &s->world.kept; return by == BY_EACH ? q->of[c][k] : by == BY_ALL ? q->of[c][k] * m->of[0][c][k] : m->of[by - BY_PEOPLE][c][k];
}
static void recall(State *s) { // the past of what a game from before version 12 never wrote down. The time before you is known from the baked world, your sales from the books, and in between goes a straight line to today
    Kept *m = &s->world.kept; const Past *q = &s->world.earth.past; const Books *b = &s->world.earth.books; if (m->on || !q->n) return; m->on = 1; const float now = fmaxf((float)s->world.play.tick / DAY, 1); float has[NATIONS], big[BEFORE];
    for (int k = 0; k < BEFORE; k++) { big[k] = 1; for (int c = 1; c < NATIONS; c++) big[k] = fmaxf(big[k], world_start.guns[c][k]); }
    for (int by = BY_PEOPLE; by < MEASURES; by++) { world_measure(s, by, has); for (int c = 0; c < NATIONS; c++) for (uint32_t k = 0; k < q->n; k++) { const float day = q->day[k]; int i = BEFORE + (int)lroundf(day); i = i < 0 ? 0 : i >= BEFORE ? BEFORE - 1 : i;
        const float then = by == BY_PEOPLE ? c ? has[c] : s->world.food.village ? VILLAGE_PEOPLE : has[0] : !c ? 0 : by == BY_SKILL ? 100 * world_start.knew[c][i] : by == BY_EXPORTS ? world_start.sold[c][i] : fmaxf(1, 100 * world_start.guns[c][i] / big[i]);
        float v = day <= 0 ? then : then + (has[c] - then) * fminf(day / now, 1); if (!c && by == BY_EXPORTS && day > 0 && b->day) { const int d = (int)day + 1; float sum = 0; int n = 0; for (int e = d; e > d - BOOK_DAYS && e >= (int)b->first && e > (int)b->day - BOOK_LINE && e <= (int)b->day; e--) sum += fmaxf(b->line[e % BOOK_LINE][EXPORTS], 0), n++; if (n) v = 365 * sum / (float)n; }
        m->of[by - BY_PEOPLE][c][k] = v; } }
}
static void remember(State *s, float day) { // the line in the graph. When it is full every second point goes, and from then on they lie twice as far apart
    Kept *w = &s->world.kept; float has[NATIONS]; Past *q = &s->world.earth.past; if (q->n == PAST) { int m = 0; for (int k = 0; k < PAST; k += 2) { q->day[m] = q->day[k]; for (int i = 0; i < NATIONS; i++) { q->of[i][m] = q->of[i][k]; for (int b = 0; b < MEASURES - BY_PEOPLE; b++) w->of[b][i][m] = w->of[b][i][k]; } m++; } q->n = (uint32_t)m; q->every *= 2; }
    q->day[q->n] = day; for (int i = 0; i < NATIONS; i++) q->of[i][q->n] = world_gdp(s, i); for (int by = BY_PEOPLE; by < MEASURES; by++) { world_measure(s, by, has); for (int i = 0; i < NATIONS; i++) w->of[by - BY_PEOPLE][i][q->n] = has[i]; } q->n++; q->next = day + q->every;
}
static float today(const State *s) { return (float)s->world.play.tick / DAY; }
static void rescale(Abroad *e) { // the graph of an older game, in the new dollars
    if (e->scale == 1) { nations_cans(&e->n); e->scale = 2; } if (e->scale) return; for (int i = 1; i < NATIONS; i++) for (uint32_t k = 0; k < e->past.n; k++) e->past.of[i][k] = 25500 * powf(e->past.of[i][k] / 11425, 2 / 1.53f);
    nations_cans(&e->n); e->scale = 2;
}
void abroad_wake(State *s) {
    Abroad *e = &s->world.earth; if (!s->world.play.made) return;
    if (e->n.made) rescale(e);
    if (e->n.made) { recall(s); return; } memset(&s->world.kept, 0, sizeof s->world.kept); { const uint8_t r = e->rounded; memset(e, 0, sizeof *e); e->rounded = r; } e->n = world_start.n; e->scale = 2; Past *q = &e->past; q->every = 1; q->n = BEFORE; const float now = today(s);
    for (int k = 0; k < BEFORE; k++) { q->day[k] = now + (float)(k - BEFORE); q->of[0][k] = q->day[k] < 0 ? play_gdp_first(s) : 0; for (int i = 1; i < NATIONS; i++) q->of[i][k] = world_start.was[i][k]; } // 0: nobody wrote it down
    recall(s); look(s); remember(s, now);
}
void abroad_tick(State *s, const Order *o) {
    if (s->world.play.made) books_day(s);
    const Play *p = &s->world.play; Abroad *e = &s->world.earth; if (!p->made) return; rescale(e); if (o->what && o->what != DO_SPEED) e->n.dice = (e->n.dice ^ (p->tick + 1ull) * 0x9E3779B97F4A7C15ull) | 1; // whatever you do, the world's luck turns out another way
    e->n.next += p->speed; if (e->n.next < EARTH_DAY) return; e->n.next -= EARTH_DAY; { War was[WARS]; memcpy(was, e->n.war, sizeof was); nations_day(&e->n); deals_war(s, was); } look(s); if (today(s) >= e->past.next) remember(s, today(s));
}

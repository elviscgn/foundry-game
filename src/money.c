// The treasury: how much was in it, day by day, and where every dollar came from and went.
#include "game.h"
#include "pen.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void tally(State *s, int what, int64_t c) { // cents
    Ledger *l = &s->world.ledger; const uint32_t now = s->world.play.tick / DAY + 1; if (!l->day) l->day = l->first = now; while (l->day < now) { l->day++; memset(l->sum[l->day % LEDGER_DAYS], 0, sizeof l->sum[0]); }
    l->sum[l->day % LEDGER_DAYS][what] += (float)c / 100; l->all[what] += c;
}
void tally_as(State *s, int was, int is, int64_t c) { tally(s, was, -c); tally(s, is, c); } // the same money, named better
static void look_round(State *s, uint32_t q) { // twice a day: what did each building make?
    Flow *w = &s->world.flow; if (w->n && q == w->last) return; for (int k = 0; k < WORKS; k++) { const Works *b = &s->world.play.works[k]; const int32_t now = b->on ? b->made : 0; w->made[w->n % FLOWS][k] = !w->n || !b->on || b->rise || now < w->seen[k] || w->seen[k] < 0 ? -1 : (float)(now - w->seen[k]); w->seen[k] = b->on && !b->rise ? now : -1; } w->n++; w->last = q;
}
float flow_day(const State *s, int k) { const Flow *w = &s->world.flow; float kg = 0; int n = 0; if (!s->world.play.works[k].on) return 0; for (uint32_t i = 0; i < FLOWS && i < w->n; i++) if (w->made[i][k] >= 0) kg += w->made[i][k], n++; return n ? kg / (float)n * 2 : 0; } // kilos a day, over its last four days
float flow_one(int z) { static const float KG[] = {[SMALL] = 5400, [BIG] = 14400, [MILL] = MILL_HOUR * 24, [FARM] = FARM_DAY, [KILN] = KILN_DAY, [SCHOOL] = 0, [FORGE] = FORGE_HOUR * 24, [SHELLS] = SHELLS_HOUR * 24}; return z >= 0 && z <= SHELLS ? KG[z] : 0; } // kilos a day from a new building of this kind
float flow_full(const State *s, int k) { return flow_one(s->world.play.works[k].size) * play_times(s, k) * play_faster(s); } // and what it could make
int flow_makes(int z) { return z == MILL ? G_STEEL : z == FARM ? G_WHEAT : z == KILN ? G_CEMENT : is_shop(z) ? shop_good(z) : z == SMALL || z == BIG ? G_CAN : -1; }
int flow_uses(int z, int g[2], float each[2]) { // the kilos of each good in one kilo of what it makes
    if (z == SMALL || z == BIG) { g[0] = G_FISH; each[0] = 1 / .6f; return 1; } if (z == MILL) { g[0] = G_ORE; g[1] = G_FUEL; each[0] = ORE_FOR; each[1] = FUEL_FOR; return 2; } if (is_shop(z)) { g[0] = G_STEEL; g[1] = G_COPPER; for (int i = 0; i < 2; i++) each[i] = (float)shop_part(z, i) / (float)shop_out(z); return 2; } if (z == KILN) { g[0] = G_FUEL; each[0] = KILN_FUEL; return 1; } return 0;
}
double flow_worth(const State *s, int g, double kg) { const double now = market_was(s, g, 0); return kg * (g == G_FISH ? s->world.play.fish_price : now > 0 ? now : nations_price(g) * 100); } // cents, at today's price
void tally_hour(State *s) { tally(s, L_SOLD, 0); look_round(s, s->world.play.tick / (DAY / 2)); Ledger *l = &s->world.ledger; const uint32_t q = s->world.play.tick / (DAY / 4); if (l->n && q == l->last) return; l->last = q; l->cash[l->n++ % PURSE] = (float)s->world.play.cash / 100; } // four times a day
double tally_of(const State *s, int what, int days) { const Ledger *l = &s->world.ledger; if (!days) return (double)l->all[what] / 100; double v = 0; for (uint32_t d = l->day, i = 0; i < (uint32_t)days && i < LEDGER_DAYS && d >= l->first && d; d--, i++) v += l->sum[d % LEDGER_DAYS][what]; return v; }

static const char *const NAME[LINES_OF] = {"Sold to other countries", "Food your people bought", "Taxes", "Roads sold back", "Buildings and boats", "Roads and rails", "Wages", "Fuel", "Goods and materials", "Schools and nurses", "War and late orders"};
static const char *big(char m[32], double usd) { char c[24]; if (fabs(usd) >= 9.95e6) snprintf(m, 32, "$%.1f million", fabs(usd) / 1e6); else snprintf(m, 32, "$%s", commas(c, floor(fabs(usd) + .5))); return m; }
static void line_of(Pen *p, float x0, float y0, float x1, float y1, int live) { // point at it to read a day
    const State *s = p->s; const Ledger *l = &s->world.ledger; const float k = p->k; static float v[PURSE + 1]; int n = 0; char m[32], t[64]; const uint32_t many = l->n < PURSE ? l->n : PURSE; for (uint32_t i = 0; i < many; i++) v[n++] = l->cash[(l->n - many + i) % PURSE]; v[n++] = (float)s->world.play.cash / 100;
    float hi = 100; for (int i = 0; i < n; i++) hi = fmaxf(hi, v[i]); const float step = round_up(hi / 3.4f), top = fmaxf(hi * 1.06f, step), sy = (y1 - y0) / top, gx0 = x0 + 70 * k, wx = (x1 - gx0) / (float)(n > 1 ? n - 1 : 1);
    for (float a = 0; a <= top; a += step) { const float y = y1 - a * sy; round_box(p, gx0, y - .5f * k, x1, y + .5f * k, 0, 0, RULE, a > 0 ? .6f : 1); say(p, F_TEXT, 14, gx0 - 10 * k, y + 5 * k, RIGHT, FAINT, 1, "%s", big(m, a)); }
    if (n < 3) { say(p, F_TEXT, 16, (gx0 + x1) / 2, (y0 + y1) / 2, MIDDLE, FAINT, 1, "The line starts now and grows as the days pass"); return; }
    for (int i = 1; i < n; i++) { const float xa = gx0 + wx * (float)(i - 1), xb = gx0 + wx * (float)i, ya = y1 - v[i - 1] * sy, yb = y1 - v[i] * sy, up = fminf(ya, yb) - k; Quad *q = quad(p, Q_AREA, xa, up, xb, y1, GAIN, .24f); q->tex[0] = ya - up; q->tex[1] = yb - up; q->p = y1 - y0; }
    for (int i = 1; i < n; i++) line(p, gx0 + wx * (float)(i - 1), y1 - v[i - 1] * sy, gx0 + wx * (float)i, y1 - v[i] * sy, 3 * k, GAIN, 1);
    int at = n - 1; const int in = live && over(p, gx0 - 6 * k, y0 - 10 * k, x1 + 6 * k, y1 + 10 * k); if (in) at = (int)clampf(roundf((p->f->x - gx0) / wx), 0, (float)(n - 1)); const float cx = gx0 + wx * (float)at, cy = y1 - v[at] * sy; if (in) round_box(p, cx - .7f * k, y0, cx + .7f * k, y1, 0, 0, FAINT, .6f); disc(p, cx, cy, 8 * k, 0, PAPER, 1); disc(p, cx, cy, 5.5f * k, 0, GAIN, 1);
    const int now = (int)(s->world.play.tick / DAY) + 1;
    #define DAY_OF(i) ((i) == n - 1 ? now : (int)((l->last - (uint32_t)(n - 2 - (i))) / 4) + 1)
    say(p, F_TEXT, 14, gx0, y1 + 22 * k, LEFT, FAINT, 1, "Day %d", DAY_OF(0)); say(p, F_TEXT, 14, x1, y1 + 22 * k, RIGHT, FAINT, 1, "Now");
    if (in) { snprintf(t, sizeof t, "Day %d: %s", DAY_OF(at), big(m, v[at])); const float w = wide(p, F_BOLD, 15, t) + 22 * k, bx = clampf(cx - w / 2, gx0, x1 - w), by = cy - 44 * k < y0 - 12 * k ? cy + 16 * k : cy - 44 * k; round_box(p, bx, by, bx + w, by + 28 * k, 9 * k, 0, INSET, 1); say(p, F_BOLD, 15, bx + 11 * k, by + 19.5f * k, LEFT, TEXT, 1, "%s", t); }
    #undef DAY_OF
}
static double side(Pen *p, float x0, float x1, float y, int out, int days, double scale, float grow, float *end) { // the money that came in, or that went out, the biggest first
    const State *s = p->s; const float k = p->k; char m[32]; double v[LINES_OF], all = 0; const int a = out ? L_BUILD : 0, b = out ? LINES_OF : L_BUILD; for (int i = a; i < b; i++) all += v[i] = tally_of(s, i, days);
    say(p, F_BIG, 20, x0, y, LEFT, TEXT, 1, out ? "Money out" : "Money in"); say(p, F_BIG, 20, x1, y, RIGHT, out ? LOSS : GAIN, 1, "%s%s", out ? "-" : "+", big(m, all)); y += 12 * k; int n = 0;
    for (;; n++) { int g = -1; for (int i = a; i < b; i++) if (v[i] >= .5 && (g < 0 || v[i] > v[g])) g = i; if (g < 0) break; y += 31 * k; say(p, F_TEXT, 16, x0, y - 7 * k, LEFT, TEXT, 1, "%s", NAME[g]); const float w = say(p, F_BOLD, 16, x1, y - 7 * k, RIGHT, TEXT, 1, "%s", big(m, v[g])); (void)w; round_box(p, x0, y, x1, y + 4 * k, 2 * k, 0, INSET, .8f); round_box(p, x0, y, x0 + fmaxf((float)(v[g] / scale) * (x1 - x0) * grow, 4 * k), y + 4 * k, 2 * k, 0, out ? LOSS : GAIN, 1); v[g] = 0; }
    if (!n) y += 24 * k, say(p, F_TEXT, 15, x0, y, LEFT, FAINT, 1, "Nothing yet"); *end = y; return all;
}
void purse_page(void *pen, float in) {
    Pen *p = pen; const State *s = p->s; Ui *u = p->u; const Face *f = p->f; const float k = p->k, was = p->a; if (in < .01f || !s->world.play.made) { u->warm[W_PURSE + 1] = 0; return; } const int live = u->tool == TOOL_PURSE, plain = p->plain; p->plain = 1; p->a = in; if (live) p->d->hot |= HOT_COVER;
    float x, y, x1; int shut; const float y1 = fminf(94 * k + 582 * k, f->h - 118 * k); const int hit = sheet(p, in, &x, &y, &x1, y1, W_TABS, OWN_TABS, 2, 1, live, &shut); if (hit == 0) u->tool = TOOL_GOODS; if (live && (shut || f->key == KEY_ESC)) u->tool = TOOL_NONE;
    const Ledger *l = &s->world.ledger; const float grow = ease(&u->warm[W_PURSE + 1], live, 5, f->dt), rx = x1 - 400 * k, r1 = x1 - 18 * k, lx = x + 18 * k, l1 = rx - 48 * k; char m[32], a[64]; const double cash = (double)s->world.play.cash / 100;
    const float w = say(p, F_BIG, 46, lx, y + 46 * k, LEFT, TEXT, 1, "%s", big(m, cash)); double old = cash; for (int i = 0; i < LINES_OF; i++) old -= (i < L_BUILD ? 1 : -1) * tally_of(s, i, 10); const int days10 = l->day ? (int)fmin(l->day - l->first + 1, 10) : 0; // ten days, or as long as it was written down: the same days as the sums beside it
    if (days10 > 1) { const double part = old >= 1 ? (cash / old - 1) * 100 : cash > old ? 1000 : -100; const int days = days10; if (part > 999) snprintf(a, sizeof a, "+%s", big(m, cash - old)); else snprintf(a, sizeof a, "%+.1f%%", part); say(p, F_BIG, 20, lx + w + 18 * k, y + 32 * k, LEFT, part < 0 ? LOSS : GAIN, 1, "%s", a); /* from almost nothing a percentage says nothing */ say(p, F_TEXT, 15, lx + w + 18 * k, y + 52 * k, LEFT, FAINT, 1, "in %d day%s", days, days == 1 ? "" : "s"); }
    line_of(p, lx, y + 100 * k, l1, y1 - 40 * k, live);
    static const char *const SPAN[3] = {"Today", "10 days", "All"}; static const int DAYS[3] = {1, 10, 0}; const uint32_t span = (u->span + 1) % 3; /* 0 is ten days: what it opens on */ const float cell = (r1 - rx) / 3; round_box(p, rx, y, r1, y + 38 * k, 13 * k, 0, INSET, 1); for (uint32_t i = 0; i < 3; i++) { const float bx = rx + cell * (float)i; const int is = i == span, on = live && !is && over(p, bx, y, bx + cell, y + 38 * k); const float g = warm(p, W_PURSE + 2 + (int)i, on); if (is) round_box(p, bx + 4 * k, y + 4 * k, bx + cell - 4 * k, y + 34 * k, 10 * k, 0, TEXT, 1); say(p, F_BIG, 16, bx + cell / 2, y + 24.5f * k, MIDDLE, is ? PAPER : g > .5f ? TEXT : FAINT, 1, "%s", SPAN[i]); if (on && f->click) u->span = (i + 2) % 3, u->warm[W_PURSE + 1] = 0; }
    const int days = DAYS[span]; double top = 1; for (int i = 0; i < LINES_OF; i++) top = fmax(top, tally_of(s, i, days)); float at = y + 74 * k; const double got = side(p, rx, r1, at, 0, days, top, grow, &at), gone = side(p, rx, r1, at + 42 * k, 1, days, top, grow, &at), left = got - gone;
    const float by = fminf(at + 40 * k, y1 - 6 * k); say(p, F_BIG, 18, rx, by, LEFT, TEXT, 1, left < 0 ? "You spent more" : "You made"); say(p, F_BIG, 24, r1, by, RIGHT, left < 0 ? LOSS : GAIN, 1, "%s%s", left < 0 ? "-" : "+", big(m, left)); if (l->first > 1) { snprintf(a, sizeof a, "Written down since day %u", l->first); say(p, F_TEXT, 14, l1, y + 52 * k, RIGHT, FAINT, 1, "%s", a); }
    p->plain = plain; p->a = was;
}

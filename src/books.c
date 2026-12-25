// The country's books: what crosses the sea, and for how much. Exports are what the world pays you for, imports what you pay the world for. And the page that shows them, for all 48 countries.
#include "flags.h"
#include "countries.h"

void books_day(State *s) { // a new day starts a clean page, and the oldest one goes
    Books *b = &s->world.earth.books; const uint32_t now = s->world.play.tick / DAY + 1; if (!b->day) b->day = b->first = now;
    while (b->day < now) { b->day++; for (int w = 0; w < 2; w++) { b->line[b->day % BOOK_LINE][w] = 0; for (int g = 0; g < BOOK_GOODS; g++) b->usd[w][b->day % BOOK_DAYS][g] = b->kg[w][b->day % BOOK_DAYS][g] = 0; } }
}
void book(State *s, int way, int good, double kg, double cents) { Books *b = &s->world.earth.books; books_day(s); const uint32_t d = b->day; b->usd[way][d % BOOK_DAYS][good] += (float)(cents / 100); b->kg[way][d % BOOK_DAYS][good] += (float)kg; b->line[d % BOOK_LINE][way] += (float)(cents / 100); }

float books_a_day(const State *s, int c, int way, float usd[BOOK_GOODS], float kg[BOOK_GOODS]) { // dollars and kilos a day, by good. You: over your last ten days. The others: over their last month
    float all = 0; for (int g = 0; g < BOOK_GOODS; g++) usd[g] = kg[g] = 0;
    if (!c) { const Books *b = &s->world.earth.books; if (!b->day) return 0; const float now = (float)s->world.play.tick / DAY + 1, from = fmaxf((float)b->first, (float)b->day - BOOK_DAYS + 1), days = fmaxf(now - from, 1);
        for (int g = 0; g < BOOK_GOODS; g++) { for (int d = 0; d < BOOK_DAYS; d++) usd[g] += b->usd[way][d][g] / days, kg[g] += b->kg[way][d][g] / days; usd[g] = fmaxf(usd[g], 0); all += usd[g]; } return all; }
    const Nations *w = &s->world.earth.n; const Nation *x = &w->of[c]; if (x->income <= 0) return 0; const double rate = (double)world_gdp(s, c) * COUNTRY[c].people * 1e6 / 365 / x->income; // their money in dollars: all they earn in a day is their GDP
    for (int g = 0; g < GOODS; g++) { for (int j = 1; j < NATIONS; j++) if (j != c) { const float f = way == IMPORTS ? w->flow[j][c][g] : w->flow[c][j][g]; usd[g] += (float)(f * nations_price(g) * rate); } all += usd[g]; }
    return all;
}
static const char *cash(char out[32], double x) { char m[24]; x = fabs(x); if (x >= 9.95e8) snprintf(out, 32, "$%.1f billion", x / 1e9); else if (x >= 9.95e6) snprintf(out, 32, "$%.0f million", x / 1e6); else if (x >= 9.95e5) snprintf(out, 32, "$%.1f million", x / 1e6); else snprintf(out, 32, "$%s", commas(m, x)); return out; }
static const char *weight(char out[32], double kg) { char m[24]; if (kg < 1000) snprintf(out, 32, "%.0f kg", kg); else if (kg < 1e4) snprintf(out, 32, "%.1f t", kg / 1000); else snprintf(out, 32, "%s t", commas(m, kg / 1000)); return out; }

enum { B_CLOSE = W_BOOKS, B_ROW, B_WITH = B_ROW + NATIONS, B_BACK = B_WITH + 8, B_GROW = W_BOOKS + 72, BLUE = 0x3a9bea };
static const uint32_t SIDE[2] = {BLUE, RED};
static int most(float *v, int n) { int b = 0; for (int i = 1; i < n; i++) if (v[i] > v[b]) b = i; return b; }

enum { ROWS = 5, REST = 15, VISITORS, SHOPS };
static void stream(Pen *p, float edge, float hub, float y, float w, int c, int way, float scale, float grow) { // one side of the books. Goods run between the edge of the page and your flag, and a wide stream is a lot of money
    const float k = p->k, side = way == IMPORTS ? 1.f : -1.f, near_ = edge + side * w; float usd[BOOK_GOODS], kg[BOOK_GOODS]; char m[32], t[32]; const float all = books_a_day(p->s, c, way, usd, kg);
    struct { int what; float usd, kg, thick, high; } r[ROWS]; int n = 0; float sum = 0, tall = 0; for (; n < ROWS; n++) { const int g = most(usd, BOOK_GOODS); if (usd[g] < .5f) break; r[n].what = g < GOODS ? g : way == IMPORTS ? SHOPS : VISITORS; r[n].usd = usd[g]; r[n].kg = kg[g]; usd[g] = 0; }
    if (n == ROWS) { float rest = 0; for (int g = 0; g < BOOK_GOODS; g++) rest += usd[g]; if (rest >= .5f) r[n - 1].what = REST, r[n - 1].usd += rest, r[n - 1].kg = 0; }
    for (int i = 0; i < n; i++) { r[i].thick = fmaxf(98 * k * r[i].usd / scale, 2 * k); r[i].high = fmaxf(60 * k, r[i].thick + 12 * k); sum += r[i].thick; tall += r[i].high; }
    const float text = way == IMPORTS ? edge : near_, tx = text + 60 * k; disc(p, text + 7 * k, y - 208 * k, 7 * k, 0, SIDE[way], 1); say(p, F_BIG, 24, text + 23 * k, y - 200 * k, LEFT, WHITE, 1, way == IMPORTS ? "Imports" : "Exports"); say(p, F_BOLD, 18, text + 23 * k, y - 176 * k, LEFT, WHITE, 1, "%s a day", cash(m, all));
    if (!n) { say(p, F_TEXT, 16, text, y + 5 * k, LEFT, WHITE, .95f, way == IMPORTS ? "Nothing bought from abroad yet" : "Nothing sold abroad yet"); return; }
    float at = y - tall / 2, in = y - sum / 2; const float x0 = way == IMPORTS ? near_ + 12 * k : hub, x1 = way == IMPORTS ? hub : near_ - 12 * k;
    for (int i = 0; i < n; i++) { const float mid = at + r[i].high / 2, join = in + r[i].thick / 2, h = r[i].thick / 2, ya = way == IMPORTS ? mid : join, yb = way == IMPORTS ? join : mid, lo = fminf(ya, yb) - h - 2 * k, hi = fmaxf(ya, yb) + h + 2 * k;
        Quad *q = quad(p, Q_STREAM, x0, lo, x1, hi, SIDE[way], .92f); q->tex[0] = ya - lo; q->tex[1] = yb - lo; q->tex[2] = q->tex[3] = h; q->p = p->u->clock; q->q = grow * 1.1f; at += r[i].high; in += r[i].thick; }
    at = y - tall / 2; in = y - sum / 2;
    for (int i = 0; i < n; i++) { const float mid = at + r[i].high / 2, join = in + r[i].thick / 2, ya = way == IMPORTS ? mid : join, yb = way == IMPORTS ? join : mid, size = (24 + 16 * fminf(r[i].thick / (40 * k), 1)) * k; const int many = 2;
        for (int j = 0; j < many; j++) { float u = p->u->clock * .11f + (float)j / (float)many + (float)i * .37f + (float)way * .2f; u -= floorf(u); const float e = u * u * (3 - 2 * u); good(p, r[i].what, mixf(x0, x1, u), mixf(ya, yb, e) - size * .12f, size * (1 + .06f * sinf(p->u->clock * 3 + (float)(i * 2 + j))), ramp(.02f, .12f, u) * ramp(.98f, .86f, u) * ramp(u - .1f, u + .1f, grow)); }
        good(p, r[i].what, text + 25 * k, mid - k, 54 * k * (.6f + .4f * grow), 1); char name[48]; snprintf(name, sizeof name, "%s", r[i].what == REST ? "Everything else" : r[i].what == VISITORS ? "Cloves and visitors" : r[i].what == SHOPS ? "Things for the shops" : !c && way == IMPORTS && r[i].what == G_MACH ? "Machines and parts" : GOOD_NAME[r[i].what]); if (name[0] >= 'a' && name[0] <= 'z') name[0] -= 32;
        say(p, F_BOLD, 17, tx, mid - 4 * k, LEFT, WHITE, 1, "%s", name); if (!c && r[i].kg >= 1) say(p, F_TEXT, 16, tx, mid + 16 * k, LEFT, WHITE, .95f, "%s \xc2\xb7 %s", cash(m, r[i].usd), weight(t, r[i].kg)); else say(p, F_TEXT, 16, tx, mid + 16 * k, LEFT, WHITE, .95f, "%s", cash(m, r[i].usd)); at += r[i].high; in += r[i].thick; }
}
static void with(Pen *p, float x, float y, float w, int c, int way, int live) { // who it trades with. A click takes you to their books
    const Nations *n = &p->s->world.earth.n; float v[NATIONS] = {0}, all = 0; const float k = p->k; for (int j = 1; j < NATIONS; j++) if (j != c) for (int g = 0; g < GOODS; g++) v[j] += (way == IMPORTS ? n->flow[j][c][g] : n->flow[c][j][g]) * (float)nations_price(g); for (int j = 1; j < NATIONS; j++) all += v[j];
    say(p, F_BIG, 20, x, y, LEFT, WHITE, 1, way == IMPORTS ? "Buys the most from" : "Sells the most to"); y += 38 * k; if (all <= 0) { say(p, F_TEXT, 16, x, y, LEFT, WHITE, .95f, "Nobody"); return; } float first = 0;
    for (int i = 0; i < 4; i++) { const int j = most(v, NATIONS); if (v[j] < all * .005f) break; if (!i) first = v[j]; const float at = y + (float)i * 38 * k; const int in = live && over(p, x - 8 * k, at - 23 * k, x + w, at + 14 * k); const float g = warm(p, B_WITH + way * 4 + i, in), X = x + 46 * k, l = (w - 46 * k) * v[j] / first * p->u->warm[B_GROW];
        flag(p, j, x + 17 * k, at - 5 * k, (34 + 4 * g) * k, 1); say(p, F_BOLD, 16, X, at, LEFT, WHITE, 1, "%s", COUNTRY[j].name); say(p, F_BOLD, 16, x + w, at, RIGHT, WHITE, 1, "%.0f%%", (double)(v[j] / all * 100)); round_box(p, X, at + 7 * k, x + w, at + 11 * k, 2 * k, 0, WHITE, .16f + .2f * g); round_box(p, X, at + 7 * k, X + fmaxf(l, 4 * k), at + 11 * k, 2 * k, 0, SIDE[way], 1); if (in && p->f->click) p->u->trade = (uint32_t)j; v[j] = 0; }
}
static float smooth(const Books *b, uint32_t d, uint32_t from, int way) { float all = 0; int n = 0; for (uint32_t e = d; n < 5 && e >= from; e--, n++) all += b->line[e % BOOK_LINE][way]; return fmaxf(all / (float)(n ? n : 1), 0); } // over five days: ships pay all at once, and then nothing for a day or two
static void graph(Pen *p, float x0, float y0, float x1, float y1) { // your days, one by one: what came in from the world and what went out to it
    const Books *b = &p->s->world.earth.books; const Face *f = p->f; const float k = p->k, grow = p->u->warm[B_GROW]; char m[32]; const uint32_t to = b->day, from = to >= b->first + BOOK_LINE - 1 ? to - BOOK_LINE + 2 : b->first; // today is not over, so it is not in yet
    say(p, F_BIG, 20, x0 - 62 * k, y0 - 24 * k, LEFT, WHITE, 1, "Over time");  if (!b->day || to < from + 2) { say(p, F_TEXT, 16, x0 - 62 * k, y0 + 10 * k, LEFT, WHITE, .95f, "The graph starts here after two full days"); return; }
    const uint32_t n = to - from; float top = 0; for (uint32_t d = from; d < to; d++) top = fmaxf(top, fmaxf(smooth(b, d, from, 0), smooth(b, d, from, 1))); top = fmaxf(top, 100) * 1.02f; const float step = round_up(top / 3.4f), sx = (x1 - x0) / (float)(n - 1), sy = (y1 - y0) / top;
    for (float v = 0; v <= top; v += step) { const float y = y1 - v * sy; round_box(p, x0, y - .5f * k, x1, y + .5f * k, 0, 0, WHITE, v > 0 ? .16f : .45f); say(p, F_TEXT, 14, x0 - 10 * k, y + 5 * k, RIGHT, WHITE, .9f, "%s", cash(m, v)); }
    say(p, F_TEXT, 14, x0, y1 + 22 * k, LEFT, WHITE, .95f, "Day %u", from); say(p, F_TEXT, 14, x1, y1 + 22 * k, RIGHT, WHITE, .95f, "Day %u", to - 1);
    int at = -1; if (p->a > .5f && f->x > x0 - 8 * k && f->x < x1 + 8 * k && f->y > y0 && f->y < y1) at = (int)clampf(roundf((f->x - x0) / sx), 0, (float)(n - 1));
    if (at >= 0) { const float x = x0 + (float)at * sx; round_box(p, x - .5f * k, y0, x + .5f * k, y1, 0, 0, WHITE, .7f); say(p, F_BOLD, 15, clampf(x, x0 + 24 * k, x1 - 24 * k), y0 - 8 * k, MIDDLE, WHITE, 1, "Day %u", from + (uint32_t)at); }
    float end[2], val[2]; for (int w = 1; w >= 0; w--) { float px = 0, py = 0; for (uint32_t i = 0; i < n; i++) { const float x = x0 + (float)i * sx, y = y1 - smooth(b, from + i, from, w) * sy; if (x > x0 + (x1 - x0) * grow * 1.05f) break; if (i) { Quad *q = quad(p, Q_AREA, px, fminf(py, y) - k, x, y1, SIDE[w], w ? .42f : .62f); q->tex[0] = py - fminf(py, y) + k; q->tex[1] = y - fminf(py, y) + k; q->p = y1 - y0; line(p, px, py, x, y, 3 * k, SIDE[w], 1); } px = x; py = y; }
        end[w] = y1 - smooth(b, to - 1, from, w) * sy; const uint32_t i = at >= 0 ? (uint32_t)at : n - 1; val[w] = smooth(b, from + i, from, w); if (grow < .9f) continue; const float x = x0 + (float)i * sx, y = y1 - fmaxf(val[w], 0) * sy; disc(p, x, y, 6.5f * k, 0, NAVY, 1); disc(p, x, y, 4.5f * k, 0, SIDE[w], 1); }
    const float gap = 38 * k; if (fabsf(end[0] - end[1]) < gap) { const float mid = (end[0] + end[1]) / 2, up = end[0] <= end[1] ? -1 : 1; end[0] = mid + up * gap / 2; end[1] = mid - up * gap / 2; } const float low = fmaxf(end[0], end[1]) - (y1 - 14 * k), high = y0 + 4 * k - fminf(end[0], end[1]), move = low > 0 ? -low : high > 0 ? high : 0; // the names: next to where the lines end, never on top of each other
    for (int w = 0; w < 2; w++) { const float y = end[w] + move; say(p, F_BOLD, 15, x1 + 14 * k, y, LEFT, WHITE, 1, w == IMPORTS ? "Imports" : "Exports"); say(p, F_TEXT, 14, x1 + 14 * k, y + 17 * k, LEFT, WHITE, .95f, "%s", cash(m, fmaxf(val[w], 0))); }
}
void books(void *pen, float in) {
    Pen *p = pen; const State *s = p->s; Ui *u = p->u; const Face *f = p->f; const float k = p->k, W = f->w, H = f->h, was = p->a; if (in < .01f || !s->world.play.made) { u->warm[B_GROW] = 0; return; }
    p->a = 1; { Quad *q = quad(p, Q_BLUR, 0, 0, W, H, NAVY, in); q->p = 1; q->q = .35f; } p->a = in; const int live = u->tool == TOOL_TRADE, c = (int)(u->trade % NATIONS); if (live) p->d->hot |= HOT_COVER; if (in > .995f) p->d->hot |= HOT_STILL;
    const float grow = ease(&u->warm[B_GROW], live, 4.5f, f->dt), x = 62 * k; float usd[BOOK_GOODS], kg[BOOK_GOODS], sells[NATIONS]; int by[NATIONS], place = 0; char m[32], o[16]; // who sells the most to the world?
    for (int i = 0; i < NATIONS; i++) { sells[i] = books_a_day(s, i, EXPORTS, usd, kg); int j = i; for (; j > 0 && sells[by[j - 1]] < sells[i]; j--) by[j] = by[j - 1]; by[j] = i; } while (by[place] != c) place++;
    const float out = books_a_day(s, c, IMPORTS, usd, kg), left = sells[c] - out, scale = fmaxf(fmaxf(sells[c], out), 1), Y = 380 * k, mid = W / 2, w = 258 * k;
    say(p, F_BIG, 56, x, 96 * k, LEFT, WHITE, 1, "%s", c ? COUNTRY[c].name : "Your trade"); say(p, F_TEXT, 17, x + 2 * k, 128 * k, LEFT, WHITE, .95f, sells[c] < .5f && out < .5f ? "Nothing has crossed the sea yet" : c ? "What it buys from the world, and what it sells to it" : "What you buy from the world, and what you sell to it. The wider, the more money");
    // The streams run into the flag from the left, and out of it to the right.
    stream(p, x, mid - 40 * k, Y, w, c, IMPORTS, scale, clampf(grow * 1.6f, 0, 1)); stream(p, W - x, mid + 40 * k, Y, w, c, EXPORTS, scale, clampf(grow * 1.6f - .6f, 0, 1));
    flag(p, c, mid, Y, (178 + 6 * sinf(u->clock * 1.4f)) * k * (.7f + .3f * grow), 1); say(p, F_BIG, 34, mid, Y + 108 * k, MIDDLE, WHITE, 1, "%s%s", left < 0 ? "-" : "+", cash(m, left)); say(p, F_BOLD, 16, mid, Y + 131 * k, MIDDLE, WHITE, 1, left < 0 ? "more bought than sold, every day" : "more sold than bought, every day");
    // Below: all the countries, the biggest seller first. A flag opens its trade.
    const float step = 45 * k, fx = W - x - 12 * step, fy = H - 178 * k, low = H - 212 * k; int hot = -1; for (int i = 0; i < NATIONS; i++) { const float cx = fx + ((float)(i % 12) + .5f) * step, cy = fy + ((float)(i / 12) + .5f) * 40 * k; if (live && over(p, cx - step / 2, cy - 20 * k, cx + step / 2 - .5f, cy + 20 * k - .5f)) hot = i; }
    const int show = hot >= 0 ? hot : place; say(p, F_BIG, 20, fx + 5 * k, low, LEFT, WHITE, 1, hot >= 0 ? "%s" : "Biggest exporters", COUNTRY[by[show]].name); say(p, F_TEXT, 16, W - x - 4 * k, low, RIGHT, WHITE, .95f, hot >= 0 ? "%s, sells %s a day" : c ? "%s of 48" : "You are %s of 48. Click a flag", nth(o, show + 1), cash(m, sells[by[show]]));
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < NATIONS; i++) { const int e = by[i]; const float g = pass ? u->warm[B_ROW + e] : warm(p, B_ROW + e, i == hot), cx = fx + ((float)(i % 12) + .5f) * step, cy = fy + ((float)(i / 12) + .5f) * 40 * k, up = ramp((float)i * .010f, (float)i * .010f + .4f, grow), r = (35 + 13 * g + (e == c ? 5 : 0)) * k; if ((g > .02f || e == c) != pass) continue;
        if (e == c) round_box(p, cx - r / 2 - 3 * k, cy - r / 3 - 3 * k, cx + r / 2 + 3 * k, cy + r / 3 + 3 * k, 5 * k, 0, WHITE, up); flag(p, e, cx, cy + (1 - up) * 14 * k, r, up); if (i == hot && f->click) { u->trade = (uint32_t)e; if (e != c) u->warm[B_GROW] = 0; } }
    const float gw = fx - 48 * k - x; if (c) with(p, x, low, (gw - 40 * k) / 2, c, IMPORTS, live), with(p, x + (gw + 40 * k) / 2, low, (gw - 40 * k) / 2, c, EXPORTS, live); else graph(p, x + 62 * k, low + 24 * k, fx - 130 * k, H - 46 * k);
    if ((int)u->trade != c) u->warm[B_GROW] = 0;
    if (c) { const float bx = W - 158 * k, y = 62 * k; const int back = live && over(p, bx - 40 * k, y - 34 * k, bx + 40 * k, y + 52 * k); knob(p, bx, y, 23, I_BACK, 21, warm(p, B_BACK, back), 0); say(p, F_BOLD, 15, bx, y + 45 * k, MIDDLE, WHITE, 1, "Your trade"); if (back && f->click) u->trade = 0, u->warm[B_GROW] = 0; }
    { const float bx = W - 58 * k, y = 62 * k; const int shut = live && over(p, bx - 34 * k, y - 34 * k, bx + 34 * k, y + 52 * k); knob(p, bx, y, 23, I_CLOSE, 20, warm(p, B_CLOSE, shut), 0); say(p, F_BOLD, 15, bx, y + 45 * k, MIDDLE, WHITE, 1, "Close"); if (live && ((shut && f->click) || f->key == KEY_ESC || f->key == KEY_TRADE)) u->tool = TOOL_NONE; }
    p->a = was;
}

// The page where you pick orders and choose who to buy from, and the list of what you have promised.
#include "pen.h"
#include "countries.h"

enum { O_CLOSE = W_ORDER, O_TAKE, O_ASK = O_TAKE + 4, O_ROW = O_ASK + 4 };
static const int ART[GOODS] = {[G_FISH] = I_FISH, [G_CAN] = I_CANNERY, [G_WHEAT] = I_WHEAT, [G_FUEL] = I_FUEL, [G_CEMENT] = I_CEMENT, [G_COTTON] = I_COTTON, [G_ORE] = I_ORE, [G_COPPER] = I_COPPER, [G_STEEL] = I_STEEL};
int good_art(int g) { return ART[g]; }
static const char *tonnes(char out[24], int64_t kg) { const double t = (double)kg / 1000; snprintf(out, 24, t < 9.95 && fabs(t - round(t)) > .04 ? "%.1f t" : "%.0f t", t); return out; }
static const char *days(char out[24], double ticks) { const double d = fmax(ticks, 0) / DAY; if (d < 9.95 && fabs(d - round(d)) > .05) snprintf(out, 24, "%.1f days", d); else snprintf(out, 24, "%.0f day%s", d, round(d) == 1 ? "" : "s"); return out; }
void orders_open(Ui *u, int deal) { u->tool = TOOL_ORDERS; u->deal = (uint32_t)(deal + 1); }
static int next_buy(const State *s, int i) { const int k = deals_step(s, i); return k == STEP_ORE ? G_ORE : k == STEP_FUEL ? G_FUEL : k == STEP_BUY || k == STEP_STEEL ? s->world.trade.deal[i].good : -1; }
static int64_t cheapest(const State *s, int g, int32_t kg) { Seller q[3]; const int n = deals_sellers(s, g, kg, q); int64_t c = 0; for (int i = 0; i < n; i++) if (!q[i].risk && (!c || q[i].cost < c)) c = q[i].cost; return c; }

// One choice: a column with a picture, a big figure, a few lines and a button. Returns 1 when it is clicked.
typedef struct { int art; const char *over, *name, *big, *line[4]; const char *button; int red, cant; } Choice;
static int column(Pen *p, int id, float x, float y, float w, const Choice *c, int live) {
    const float k = p->k, H = p->f->h; const float by = fminf(y + 306 * k, H - 96 * k); (void)w;
    disc(p, x + 27 * k, y, 27 * k, 0, WHITE, 1); icon(p, c->art, x + 27 * k, y, 34, NAVY, 1, 1);
    say(p, F_TEXT, 16, x + 70 * k, y - 8 * k, LEFT, WHITE, .95f, "%s", c->over); say(p, F_BIG, 24, x + 70 * k, y + 18 * k, LEFT, WHITE, 1, "%s", c->name);
    say(p, F_BIG, 46, x, y + 96 * k, LEFT, WHITE, 1, "%s", c->big); float ly = y + 134 * k; for (int i = 0; i < 4; i++) if (c->line[i]) { const int last = i == c->red; if (last) disc(p, x + 5 * k, ly - 5 * k, 5 * k, 0, RED, 1); say(p, last ? F_BOLD : F_TEXT, 17, x + (last ? 18 * k : 0), ly, LEFT, WHITE, 1, "%s", c->line[i]); ly += 28 * k; }
    const int in = live && over(p, x - 6 * k, by - 32 * k, x + 200 * k, by + 32 * k); const float g = warm(p, id, in && !c->cant), bx = x + 27 * k; if (c->cant) disc(p, bx, by, 26 * k, 1.8f * k, WHITE, .8f), icon(p, I_CLOSE, bx, by, 20, WHITE, .85f, 1); else knob(p, bx, by, 26, I_NEXT, 26, g, 1);
    say(p, F_BIG, 20, x + 68 * k, by + 7 * k, LEFT, WHITE, 1, "%s", c->button); return in && p->f->click && !c->cant;
}
static void send(Pen *p, uint32_t what, uint32_t who) { p->d->order = (Order){.what = what, .who = who}; }

static void offers(Pen *p, float x0, float y, float step, int live) {
    const State *s = p->s; const Trade *t = &s->world.trade; Ui *u = p->u; const float k = p->k; const uint32_t now = s->world.play.tick; const int full = deals_running(t) >= deals_most(t), mill = play_mill(&s->world.play) >= 0; int works = 0; for (int i = 0; i < WORKS; i++) works |= s->world.play.works[i].on && s->world.play.works[i].size <= BIG;
    for (int i = 0; i < OFFERS; i++) { const Deal *d = &t->offer[i]; const float x = x0 + step * (float)i; if (!d->on) { say(p, F_TEXT, 17, x, y + 18 * k, LEFT, WHITE, .9f, "The next offer is on its way"); continue; }
        char over_[64], name[48], big[32], a[32], b[24], l1[64], l2[64], l3[80], l4[64]; snprintf(over_, sizeof over_, d->war ? "%s, at war, needs" : "%s needs", COUNTRY[d->who].name); snprintf(name, sizeof name, "%s of %s", tonnes(b, d->kg), GOOD_NAME[d->good]);
        snprintf(l1, sizeof l1, "%s now, the rest with every box", dollars(a, (double)d->early)); snprintf(l2, sizeof l2, "Be ready in %s", days(b, d->days));
        const int many = d->good == G_CAN && works && deals_cans(s, d) > 0; if (d->good == G_CAN) snprintf(l3, sizeof l3, !works ? "You need a fishery for it" : many ? "Too much: you make %s a day" : "You make about %s a day", tonnes(a, play_cans(s))); else if (d->good == G_STEEL && mill) snprintf(l3, sizeof l3, "Your mill needs %s for ore and fuel", dollars(a, (double)(cheapest(s, G_ORE, d->kg * ORE_FOR) + cheapest(s, G_FUEL, d->kg)))); else if (d->good == G_STEEL) snprintf(l3, sizeof l3, "Make it in a steel mill, or buy it"); else if (d->good == G_WHEAT && play_farm(&s->world.play) >= 0) snprintf(l3, sizeof l3, "Your own farm grows it"); else snprintf(l3, sizeof l3, "Costs you %s abroad", dollars(a, (double)cheapest(s, d->good, d->kg)));
        snprintf(l4, sizeof l4, "Someone else takes it in %s", days(b, (double)d->until - now)); const int hurry = d->until < now + DAY;
        const Choice c = {.art = ART[d->good], .over = over_, .name = name, .big = dollars(big, (double)d->pay), .line = {l1, l2, l3, l4}, .red = many ? 2 : hurry ? 3 : -1, .button = full ? "You are full" : "Take it", .cant = full};
        if (column(p, O_TAKE + i, x, y, step, &c, live)) { int at = 0; while (at < DEALS && t->deal[at].on) at++; send(p, DO_TAKE, (uint32_t)i); u->deal = (uint32_t)at + 1; u->fresh = 20; }
        const float by = fminf(y + 306 * k, p->f->h - 96 * k), ax = x + 172 * k; if (!d->asked) { const int in = live && over(p, ax - 4 * k, by - 22 * k, ax + 130 * k, by + 24 * k); const float g = warm(p, O_ASK + i, in); say(p, F_BOLD, 16, ax, by, LEFT, WHITE, 1, "Ask for more"); round_box(p, ax, by + 5 * k, ax + wide(p, F_BOLD, 16, "Ask for more"), by + 6.5f * k, .7f * k, 0, WHITE, .45f + .55f * g); say(p, F_TEXT, 14, ax, by + 23 * k, LEFT, WHITE, .95f, "1 in 3 walk away"); if (in && p->f->click) send(p, DO_MORE, (uint32_t)i); } }
}
static void sellers(Pen *p, int i, int g, float x0, float y, float step, int live) {
    const State *s = p->s; const Play *c = &s->world.play; const Trade *t = &s->world.trade; const Deal *d = &t->deal[i]; Ui *u = p->u; Seller q[3]; const int32_t kg = deals_missing(s, g); const int n = deals_sellers(s, g, kg, q), make = deals_step(s, i) == STEP_STEEL, grow = g == G_WHEAT && play_farm(c) < 0; int col = 0; const double left = (double)d->until - c->tick; int64_t low = INT64_MAX; for (int j = 0; j < n; j++) if (!q[j].risk && q[j].cost < low) low = q[j].cost;
    if (make) { char a[32], b[32], l1[64], l2[64], l3[64], big[32]; const int64_t parts = cheapest(s, G_ORE, kg * ORE_FOR) + cheapest(s, G_FUEL, kg); const int poor = c->cash < COST_MILL; snprintf(l1, sizeof l1, "Ore and fuel: about %s", dollars(a, (double)parts)); snprintf(l2, sizeof l2, "This order leaves you %s", dollars(b, (double)(d->pay - parts))); snprintf(l3, sizeof l3, "The mill is yours for good");
        const Choice h = {.art = I_MILL, .over = "Make it yourself", .name = "Build a steel mill", .big = dollars(big, COST_MILL), .line = {l1, l2, l3}, .red = -1, .button = poor ? "Too dear now" : "Pick a place", .cant = poor}; if (column(p, O_TAKE + 3, x0, y, step, &h, live)) desk_plan(p, PLAN_MILL); col = 1; }
    if (grow) { char a[32], l1[64], l2[64], big[32], less[40]; const int poor = c->cash < COST_FARM; snprintf(l1, sizeof l1, "It grows %s a day", tonnes(a, FARM_DAY)); snprintf(l2, sizeof l2, "This order leaves you %s", dollars(a, (double)d->pay)); snprintf(less, sizeof less, "%s short", dollars(a, (double)(COST_FARM - c->cash)));
        const Choice h = {.art = I_FARM, .over = "Grow it yourself", .name = "Build a wheat farm", .big = dollars(big, COST_FARM), .line = {l1, l2, "And your people eat its bread"}, .red = -1, .button = poor ? less : "Pick a place", .cant = poor}; if (column(p, O_TAKE + 3, x0, y, step, &h, live)) desk_plan(p, PLAN_FARM); col = 1; }
    for (int j = 0; j < n; j++, col++) { char a[32], over_[48], l1[64], l2[64], l3[64], big[32], less[40]; const int late = q[j].ticks + (g == d->good ? .5 : 2) * DAY > left, poor = c->cash < q[j].cost; snprintf(over_, sizeof over_, "%s", q[j].risk ? "At war, so it is cheap" : j == 0 ? "The fastest" : q[j].cost == low ? "The cheapest" : "Further away");
        snprintf(l1, sizeof l1, "Here in %s", days(a, q[j].ticks)); if (q[j].risk) snprintf(l2, sizeof l2, "1 ship in 3 is sunk on the way"); else if (late) snprintf(l2, sizeof l2, "That is too late for this order"); else if (make) { const double keeps = (double)(d->pay - q[j].cost); snprintf(l2, sizeof l2, keeps < 0 ? "You lose %s on this order" : "This order leaves you %s", dollars(a, fabs(keeps))); } else snprintf(l2, sizeof l2, "$%.2f a kilo", (double)q[j].cost / 100 / kg); if (poor) snprintf(less, sizeof less, "%s short", dollars(a, (double)(q[j].cost - c->cash))); *l3 = 0;
        const Choice h = {.art = make ? I_STEEL : ART[g], .over = over_, .name = COUNTRY[q[j].who].name, .big = dollars(big, (double)q[j].cost), .line = {l1, l2, NULL}, .red = q[j].risk || late || (make && q[j].cost > d->pay) ? 1 : -1, .button = poor ? less : make ? "Buy it ready" : "Buy", .cant = poor};
        if (column(p, O_TAKE + j, x0 + step * (float)col, y, step, &h, live)) { send(p, DO_BUY, (uint32_t)(g | q[j].who << 4)); u->fresh = 20; } }
}
void orders(void *pen, float in) {
    Pen *p = pen; const State *s = p->s; Ui *u = p->u; const Face *f = p->f; const float k = p->k, W = f->w, H = f->h, was = p->a; const Trade *t = &s->world.trade; const Play *c = &s->world.play; if (in < .01f || !c->made) return; char m[32], b[24], sub[160];
    p->a = 1; { Quad *q = quad(p, Q_BLUR, 0, 0, W, H, NAVY, in); q->p = 1; q->q = .35f; } p->a = in; const int live = u->tool == TOOL_ORDERS; if (live) p->d->hot |= HOT_COVER; if (in > .995f) p->d->hot |= HOT_STILL; if (u->fresh) u->fresh--;
    int i = (int)u->deal - 1, g = -1; if (i >= 0 && i < DEALS) { if (t->deal[i].on) g = next_buy(s, i); if (g < 0 && !u->fresh) { if (live) u->tool = TOOL_NONE; } } // all is bought: back to your country
    const float x = 62 * k, room = W - 2 * x; const char *title = "Orders"; char head[80];
    if (i < 0) { const int have = deals_running(t); if (!have && !t->done && !t->missed) snprintf(sub, sizeof sub, "These countries need something. Pick one: you get part of the money right now"); else snprintf(sub, sizeof sub, "Pick what you can deliver in time. Too late, and you give the money back and a bit more. You have %d of %d running", have, deals_most(t)); }
    else if (g >= 0) { const Deal *d = &t->deal[i]; const int32_t kg = deals_missing(s, g); if (deals_step(s, i) == STEP_STEEL) snprintf(head, sizeof head, "Where do you get %s of steel?", tonnes(b, kg)); else snprintf(head, sizeof head, "Who sells you %s of %s?", tonnes(b, kg), GOOD_NAME[g]); title = head; char e[24]; snprintf(sub, sizeof sub, "%s pays %s. %s left", COUNTRY[d->who].name, dollars(m, (double)d->pay), days(e, (double)d->until - c->tick)); }
    else { title = "Deal!"; snprintf(sub, sizeof sub, " "); }
    say(p, F_BIG, 50, x, 92 * k, LEFT, WHITE, 1, "%s", title); say(p, F_TEXT, 17, x + 2 * k, 124 * k, LEFT, WHITE, .95f, "%s", sub);
    { const float bx = W - 58 * k, y = 62 * k; say(p, F_BIG, 34, bx - 62 * k, 74 * k, RIGHT, WHITE, 1, "%s", dollars(m, (double)c->cash)); say(p, F_TEXT, 15, bx - 63 * k, 97 * k, RIGHT, WHITE, .95f, "Treasury"); const int o = live && over(p, bx - 34 * k, y - 34 * k, bx + 34 * k, y + 52 * k); knob(p, bx, y, 23, I_CLOSE, 20, warm(p, O_CLOSE, o), 0); say(p, F_BOLD, 15, bx, y + 45 * k, MIDDLE, WHITE, 1, "Close"); if (live && ((o && f->click) || f->key == KEY_ESC || f->key == KEY_ORDERS)) u->tool = TOOL_NONE; }
    const float y = fmaxf(210 * k, H * .30f); if (i < 0) offers(p, x, y, room / OFFERS, live); else if (g >= 0) sellers(p, i, g, x, y, deals_step(s, i) == STEP_STEEL || (g == G_WHEAT && play_farm(c) < 0) ? room / 4 : room / 3, live); p->a = was;
}

// ---- your promises, down the right side of the screen ----
static void state_of(const State *s, int i, char out[96]) {
    const Trade *t = &s->world.trade; const Play *c = &s->world.play; const Deal *d = &t->deal[i]; const int k = deals_step(s, i), g = d->good; char a[24], b[24];
    if (k == STEP_ORE || k == STEP_FUEL || k == STEP_BUY) { snprintf(out, 96, "Buy the %s", GOOD_NAME[k == STEP_ORE ? G_ORE : k == STEP_FUEL ? G_FUEL : g]); return; } if (k == STEP_STEEL) { snprintf(out, 96, "Make it or buy it"); return; } if (k == STEP_FISHERY) { snprintf(out, 96, "Build a fishery"); return; } if (k == STEP_POWER) { snprintf(out, 96, "Give the mill power"); return; } if (k == STEP_ROAD) { snprintf(out, 96, "Link the %s to the port", g == G_STEEL ? "mill" : g == G_WHEAT ? "farm" : "fishery"); return; }
    if (c->ship.spare[1] == i + 1 || (d->sent && d->sent < d->kg && (g == G_CAN ? c->cans : t->stock[g]) > 0)) { snprintf(out, 96, "Loading: %s of %s", tonnes(a, d->sent), tonnes(b, d->kg)); return; }
    int best = -1; for (int n = 0; n < CARGOES; n++) { const Cargo *q = &t->cargo[n]; if (q->on && (q->good == g || (g == G_STEEL && (q->good == G_ORE || q->good == G_FUEL))) && (best < 0 || q->at > t->cargo[best].at)) best = n; }
    if (best >= 0) { const Cargo *q = &t->cargo[best]; if (q->at > c->tick) snprintf(out, 96, "%c%s lands in %s", GOOD_NAME[q->good][0] - 32, GOOD_NAME[q->good] + 1, days(a, (double)q->at - c->tick)); else snprintf(out, 96, "%c%s waits for the quay", GOOD_NAME[q->good][0] - 32, GOOD_NAME[q->good] + 1); return; }
    const int m = play_mill(c); if (g == G_STEEL && m >= 0 && t->stock[G_STEEL] < d->kg - d->sent) { const Works *w = &c->works[m]; if (w->short_of == 3) snprintf(out, 96, "No money for wages at the mill"); else snprintf(out, 96, "Making steel: %s of %s", tonnes(a, d->sent + t->stock[G_STEEL] + w->cans), tonnes(b, d->kg)); return; }
    if (g == G_WHEAT && t->stock[g] < d->kg - d->sent) { snprintf(out, 96, "Growing: %s of %s", tonnes(a, d->sent + t->stock[g]), tonnes(b, d->kg)); return; }
    if (g == G_CAN && c->cans < d->kg - d->sent) { snprintf(out, 96, "Canning: %s of %s", tonnes(a, d->sent + c->cans), tonnes(b, d->kg)); return; } snprintf(out, 96, "Waiting for the ship");
}
void orders_list(void *pen) {
    Pen *p = pen; const State *s = p->s; const Trade *t = &s->world.trade; const Play *c = &s->world.play; Ui *u = p->u; const float k = p->k, x = p->f->w - 44 * k; float y = 132 * k; char m[96], a[24], b[24], name[80], line[128];
    for (int n = 0; n < DEALS; n++) { int i = -1; for (int q = 0; q < DEALS; q++) { if (!t->deal[q].on) continue; int before = 0; for (int r = 0; r < DEALS; r++) before += t->deal[r].on && (t->deal[r].until < t->deal[q].until || (t->deal[r].until == t->deal[q].until && r < q)); if (before == n) i = q; } if (i < 0) break; // the most urgent on top
        const Deal *d = &t->deal[i]; const double left = (double)d->until - c->tick; const int step = deals_step(s, i), act = step > STEP_WAIT, late = left < 1.2 * DAY; state_of(s, i, m); snprintf(name, sizeof name, "%s of %s for %s", tonnes(a, d->kg), GOOD_NAME[d->good], COUNTRY[d->who].name); snprintf(line, sizeof line, "%s · %s left", m, days(b, left));
        const float w = fmaxf(wide(p, F_BOLD, 16, name), wide(p, F_TEXT, 15, line)); const int in = over(p, x - 34 * k - w, y - 24 * k, x + 24 * k, y + 27 * k); knob(p, x, y, 17, ART[d->good], 20, warm(p, O_ROW + i, in), act); keep_clear(p, x - 40 * k - w, y - 28 * k, p->f->w, y + 32 * k, 1);
        say(p, F_BOLD, 16, x - 28 * k, y - 3 * k, RIGHT, WHITE, 1, "%s", name); say(p, F_TEXT, 15, x - 28 * k, y + 16 * k, RIGHT, WHITE, .97f, "%s", line); const float x1 = x - 28 * k, x0 = x1 - 150 * k, part = clampf((float)(left / d->days), 0, 1); round_box(p, x0, y + 23 * k, x1, y + 25.5f * k, 1.2f * k, 0, WHITE, .35f); round_box(p, x1 - (x1 - x0) * part, y + 23 * k, x1, y + 25.5f * k, 1.2f * k, 0, late ? RED : WHITE, 1);
        if (in && p->f->click) desk_step(p, i); y += 64 * k; }
    (void)u;
}

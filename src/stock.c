// The inventory: everything your country has, how many, what it is worth, and where it lies.
#include "flags.h"
#include "countries.h"
#include <string.h>

enum { W_CARD = W_GOODS + 1, ACROSS = 5, KINDS = 10 }; // the page itself and its cards take the free numbers between those of the trade page
static const struct { uint8_t good; const char *from; } KIND[KINDS] = {{G_FISH, "Your boats catch it"}, {G_CAN, "A fishery makes it"}, {G_WHEAT, "A wheat farm grows it"}, {G_CEMENT, "A cement works makes it"}, {G_STEEL, "A steel mill makes it"},
    {G_MACH, "Machine works make it"}, {G_ORE, "Steel mills buy it"}, {G_FUEL, "Steel mills buy it"}, {G_COPPER, "Machine works buy it"}, {G_COTTON, "You can buy it in Sell"}};

static double inside(int size, int g, int32_t raw, int32_t cans) { // what a yard or a truck of that kind of building has of one good, in kilos
    const double r = raw, c = cans; if (size <= BIG) return g == G_FISH ? r : g == G_CAN ? c : 0; if (size == FARM) return g == G_WHEAT ? c : 0; if (size == KILN) return g == G_CEMENT ? c : 0;
    if (size == MILL) return g == G_ORE ? r * ORE_FOR / MIX : g == G_FUEL ? r * FUEL_FOR / MIX : g == G_STEEL ? c : 0; if (size == FORGE) return g == G_STEEL ? r * FORGE_STEEL / FORGE_MIX : g == G_COPPER ? r * FORGE_COPPER / FORGE_MIX : g == G_MACH ? c : 0; return 0;
}
double goods_have(const State *s, int g, double at[PLACES]) { // kilos of one good in every place. What is still at sea is on its way but not here, so it does not count
    const Play *p = &s->world.play; const Trade *t = &s->world.trade; for (int i = 0; i < PLACES; i++) at[i] = 0; at[AT_THE_PORT] = g == G_FISH ? p->raw : g == G_CAN ? p->cans : t->stock[g]; if (g == G_WHEAT) at[AT_HOME] = p->wheat; if (g == G_FISH) for (int i = 0; i < BOATS; i++) if (p->boat[i].on) at[ON_BOATS] += p->boat[i].fish;
    for (int k = 0; k < WORKS; k++) if (p->works[k].on) at[IN_YARDS] += inside(p->works[k].size, g, p->works[k].raw, p->works[k].cans), at[ON_TRUCKS] += inside(p->works[k].size, g, t->rail.raw[k], t->rail.cans[k]);
    for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on) at[ON_TRUCKS] += inside(p->works[p->lorry[i].works].size, g, p->lorry[i].raw, p->lorry[i].cans);
    for (int i = 0; i < CARGOES; i++) if (t->cargo[i].on && t->cargo[i].good == g) at[AT_SEA] += t->cargo[i].kg; double all = 0; for (int i = 0; i < AT_SEA; i++) all += at[i] = fmax(at[i], 0); return all;
}
static double worth(const State *s, int g, double kg) { return kg * (g == G_FISH ? s->world.play.fish_price : (double)market_was(s, g, 0)); } // cents, at today's price

void goods(void *pen, float in) {
    Pen *p = pen; const State *s = p->s; Ui *u = p->u; const Face *f = p->f; const float k = p->k, was = p->a; if (in < .01f || !s->world.play.made) return; const int live = u->tool == TOOL_GOODS, plain = p->plain; p->plain = 1; p->a = in; if (live) p->d->hot |= HOT_COVER;
    static const char *const TAB[] = {"Inventory"}; float x, y, x1; int shut; const float y1 = fminf(94 * k + 582 * k, f->h - 118 * k); sheet(p, in, &x, &y, &x1, y1, W_TABS, TAB, 1, 0, live, &shut); if (live && (shut || f->key == KEY_ESC || f->key == KEY_GOODS)) u->tool = TOOL_NONE;
    double at[KINDS][PLACES], all[KINDS], many = 0, cents = 0; for (int i = 0; i < KINDS; i++) { all[i] = goods_have(s, KIND[i].good, at[i]); many += floor(all[i] / ITEM + .5); cents += worth(s, KIND[i].good, all[i]); }
    char a[32], b[32]; const float lx = x + 18 * k, each = (x1 - x - 24 * k) / ACROSS; y += 22 * k; if (many < 1) say(p, F_TEXT, 16, lx, y, LEFT, TEXT, 1, "Nothing yet. What your boats, farms and factories bring in shows up here."); else say(p, F_TEXT, 16, lx, y, LEFT, TEXT, 1, "Your country has %s items, worth about %s at today's prices.", commas(a, many), dollars(b, cents)); y += 22 * k;
    const float high = (y1 - y) / (float)(KINDS / ACROSS); const int sells = s->world.play.sold > 0 || deals_open(s);
    for (int i = 0; i < KINDS; i++) { const int g = KIND[i].good, some = all[i] >= ITEM / 2, goes = sells && g != G_FISH; const float cx = x + 12 * k + each * (float)(i % ACROSS), cy = y + high * (float)(i / ACROSS), r = cx + each - 10 * k, tx = cx + 14 * k;
        const int on = live && goes && over(p, cx, cy, r, cy + high - 10 * k); const float w = warm(p, W_CARD + i, on); if (w > .01f) round_box(p, cx, cy, r, cy + high - 10 * k, 14 * k, 0, INSET, .8f * w); if (on && f->click) u->tool = TOOL_ORDERS, u->page = 1, u->goods = (uint32_t)g, u->bid = 0, u->buying = !some && (g == G_FUEL || g == G_ORE || g == G_COPPER || g == G_COTTON);
        good(p, g, cx + 50 * k, cy + 50 * k, (84 + 6 * w) * k, some ? 1 : .35f); const float nx = cx + 98 * k; say(p, F_TEXT, 15, nx, cy + 34 * k, LEFT, some ? TEXT : FAINT, 1, "%c%s", GOOD_NAME[g][0] & ~32, GOOD_NAME[g] + 1); if (some) items(a, all[i]); else snprintf(a, sizeof a, "None"); say(p, F_BIG, fit(p, F_BIG, some ? 28 : 20, r - nx - 6 * k, a), nx, cy + 64 * k, LEFT, some ? TEXT : FAINT, 1, "%s", a);
        float ly = cy + 122 * k; if (some) { const double c = worth(s, g, all[i]); if (c >= 100) say(p, F_BOLD, 15, tx, cy + 116 * k, LEFT, GAIN, 1, "Worth %s", dollars(b, c)), ly += 18 * k; } else say(p, F_TEXT, 14, tx, cy + 116 * k, LEFT, FAINT, 1, "%s", KIND[i].from), ly += 18 * k;
        static const char *const PLACE[PLACES] = {"At the port", "For your people", "On your boats", "At the factories", "On trucks", "Coming by ship"}; for (int j = 0; j < PLACES; j++) { if (at[i][j] < ITEM / 2) continue; if (ly > cy + high - 16 * k) break; say(p, F_TEXT, 14, tx, ly, LEFT, FAINT, 1, "%s", j == IN_YARDS && g == G_WHEAT ? "At the farms" : j == ON_TRUCKS && s->world.trade.rail.on ? "On trucks and trains" : PLACE[j]); say(p, F_BOLD, 14, r - 14 * k, ly, RIGHT, TEXT, 1, "%s", items(a, at[i][j])); ly += 21 * k; }
    }
    p->plain = plain; p->a = was;
}

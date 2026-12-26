// What the ranking counts: money, people, power, goods and armies of every country, all worked out from what the game already keeps.
#include "stats.h"
#include "countries.h"
#include <math.h>

#define MEN_SHARE .005 // how many of all people are soldiers, in a country with an army of the usual size
double stats_soldiers(const Nation *x, double people) { return people * MEN_SHARE * fmin(fmax(x->guns / fmax(x->income * 60, 1e-9), .3), 3); } // the same size of army that nations.c feeds: two months of all they earn is usual
static double item_kwh(int g) { // electricity for one item: what your own factories take for it. For goods you can't make: a fair guess
    static const int LIKE[GOODS] = {[G_CAN] = BIG, [G_WHEAT] = FARM, [G_CEMENT] = KILN, [G_STEEL] = MILL, [G_MACH] = FORGE, [G_AMMO] = SHELLS}; static const float ELSE[GOODS] = {[G_FISH] = 1, [G_BREAD] = 4, [G_FUEL] = 6, [G_COTTON] = 1, [G_CLOTHES] = 12, [G_ORE] = 4, [G_COPPER] = 30, [G_CARS] = 400, [G_ELEC] = 500};
    return LIKE[g] ? power_wants(LIKE[g]) * 24 * ITEM / flow_one(LIKE[g]) : ELSE[g];
}
int stats_war(const State *s, int c) { const Nations *n = &s->world.earth.n; if (!c) { const int e = war_enemy(s); return e ? e : -1; } if (deals_hunts(s, c)) return 0; for (int i = 0; i < WARS; i++) if (n->war[i].on && (n->war[i].by == c || n->war[i].at == c)) return n->war[i].by == c ? n->war[i].at : n->war[i].by; return -1; }
static double your_power(const State *s) { // kilowatts, right now
    Supply u; power_supply(s, &u); double kw = u.town; for (int e = 0; e < ENDS; e++) kw += fminf(u.need[e], u.made[e]); for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; if (w->on && !w->rise && s->world.trade.power.own >> k & 1) kw += power_wants(w->size) * play_wants(play_level(s, k)); } return kw;
}
void stats_all(const State *s, int each, float has[STATS][NATIONS]) {
    const Nations *n = &s->world.earth.n; float usd[BOOK_GOODS], kg[BOOK_GOODS]; world_measure(s, BY_EACH, has[ST_EACH]); world_measure(s, BY_ALL, has[ST_GDP]); world_measure(s, BY_PEOPLE, has[ST_PEOPLE]); world_measure(s, BY_SKILL, has[ST_SKILL]);
    float men, guns; war_coming(&s->world.siege, &men, &guns); guns += s->world.siege.guns[OURS];
    for (int c = 0; c < NATIONS; c++) { const Nation *x = &n->of[c]; const double people = has[ST_PEOPLE][c], rate = c && x->income > 0 ? has[ST_GDP][c] / 365. / x->income : 0; double made[GOODS] = {0}, kw = 0; // rate: their money in dollars, as in the books
        if (c) for (int g = 0; g < GOODS; g++) made[g] = x->q[g] * rate / ITEM; else for (int k = 0; k < WORKS; k++) { const int z = s->world.play.works[k].size, g = flow_makes(z); if (!s->world.play.works[k].on || g < 0) continue; const double q = flow_day(s, k) / ITEM; int in[2]; float part[2]; made[g] += q; if (g == G_CAN && flow_uses(z, in, part)) made[G_FISH] += q * part[0]; }
        for (int g = 0; g < GOODS; g++) has[ST_MAKES + g][c] = (float)made[g], kw += made[g] * item_kwh(g) / 24;
        has[ST_POWER][c] = (float)(c ? kw + people * HOME_KW * fmax(has[ST_EACH][c] / 4000, .2) : your_power(s)); // richer people have more things to plug in
        has[ST_SELLS][c] = 365 * books_a_day(s, c, EXPORTS, usd, kg); has[ST_BUYS][c] = 365 * books_a_day(s, c, IMPORTS, usd, kg); has[ST_LEFT][c] = has[ST_SELLS][c] - has[ST_BUYS][c];
        has[ST_STATE][c] = (float)(c ? fmax(x->state, 0) * rate : (double)s->world.play.cash / 100); has[ST_ARMS][c] = (float)(c ? x->guns * rate : guns * (GUN_MACH * nations_price(G_MACH) + GUN_STEEL * nations_price(G_STEEL)));
        has[ST_MEN][c] = (float)(c ? stats_soldiers(x, people) : war_men(s)); has[ST_WARS][c] = stats_war(s, c) >= 0;
        if (each && people > 0) for (int i = 0; i < STATS; i++) if (i != ST_EACH && i != ST_PEOPLE && i != ST_SKILL && i != ST_WARS) has[i][c] = (float)(has[i][c] * (i >= ST_MEN ? 1000 : 1) / people); }
}

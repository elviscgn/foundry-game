// The market: you name a good, how much and your price. Countries that sell for less, or pay more, fill it at once, the best one first. The rest waits until somebody comes to your price.
#include "game.h"
#include "noise.h"
#include <math.h>
#include <string.h>
const uint8_t MARKET_GOODS[MARKET_MANY] = {G_FISH, G_CAN, G_WHEAT, G_BREAD, G_CEMENT, G_STEEL, G_MACH, G_FUEL, G_ORE, G_COPPER, G_COTTON, G_AMMO};
#define OPEN .06      // this much of what a country really makes, or uses, in a day is open to you
#define PRESSES .5f   // buy as much as the whole world makes in a day, and the price goes up by half
#define PRESS_MOST .15f
#define A_DAY (1000. * DAYS_IN_ONE) // from tonnes in a day of theirs to kilos in a day of yours
#define ARMY_PAYS 1.2 // what a country at war pays more for food and supplies
static uint32_t mix(uint32_t a, uint32_t b, uint32_t c) { uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; return h ^ h >> 15; }
static int fights(const Nations *n, int i) { for (int w = 0; w < WARS; w++) if (n->war[w].on && (n->war[w].by == i || n->war[w].at == i)) return 1; return 0; }
int market_war(const State *s, int who) { return s->world.earth.n.made && fights(&s->world.earth.n, who); }
static double plain(const State *s, int g, double usual) { return g == G_CAN ? s->world.play.can_price : g == G_WHEAT || g == G_STEEL || g == G_CEMENT || g == G_MACH ? deals_price(s, g) : usual * 65; } // cents: what a ship pays when you leave it to the captain
static double world_makes(const State *s, int g) { double t = 0; for (int i = 1; i < NATIONS; i++) t += s->world.earth.n.of[i].K[g]; return fmax(t * A_DAY, 1e5); } // kilos in a day of yours
static int32_t lot(const State *s, int g, int who, int buy, double size) { // what they have, or want, today, less what you traded with them since this morning
    const uint32_t day = s->world.play.tick / DAY; const Nation *c = &s->world.earth.n.of[who]; const double some = .7 + .6 * (mix((uint32_t)(who + 64 * buy), day, (uint32_t)g) % 100) / 100; double kg = 1000 * floor(fmin(fmax(3 + 15 * size, (buy ? c->K[g] : c->lng[g]) * A_DAY / 1000 * OPEN) * some, 1e6)); const Market *m = &s->world.trade.market;
    for (int i = 0; i < EATEN; i++) if (m->eaten[i].kg && m->eaten[i].day == day && m->eaten[i].good == g && m->eaten[i].who == who && m->eaten[i].buy == buy) kg -= m->eaten[i].kg; return kg < 100 ? 0 : (int32_t)kg;
}
int market_rows(const State *s, int g, int buy, Row *out, int most) { // buy: who sells it to you, the cheapest first. Otherwise who buys it from you, the one who pays most first
    const Nations *n = &s->world.earth.n; const uint32_t day = s->world.play.tick / DAY; double K = 0, cans = 1e-9, /* raw fish is only for who has fisheries */ usual = 0, ask[NATIONS], pay[NATIONS], low = 1e18, top = 0; if (!n->made) return 0;
    for (int i = 1; i < NATIONS; i++) K = fmax(K, n->of[i].K[g]), cans = fmax(cans, n->of[i].K[G_CAN]), usual += nations_pays(n, i, g) / (NATIONS - 1); const double base = plain(s, g, usual), push = 1 + s->world.trade.market.push[g];
    for (int i = 1; i < NATIONS; i++) { const Nation *c = &n->of[i]; const double stir = 1 + .03 * ((mix((uint32_t)i, day / 2, (uint32_t)g + 32) % 200) / 100. - 1); const int out_ = c->K[g] < K * .03 || fights(n, i);
        ask[i] = out_ ? 0 : nations_asks(n, i, g) * 100 * (1 + .5 * (1 - sqrt(c->K[g] / K))) * stir * push; pay[i] = base * (.85 + .3 * fmin(fmax(nations_pays(n, i, g) / usual, .5), 1.6)) * stir * push; if (g == G_CAN && fights(n, i)) pay[i] *= ARMY_PAYS; if (ask[i] > 0) low = fmin(low, ask[i]); top = fmax(top, pay[i]); }
    if (g == G_CAN && low < top * 1.06) { const double up = top * 1.06 / low; for (int i = 1; i < NATIONS; i++) ask[i] *= up; } else if (top > low * .97) { const double down = low * .97 / top; for (int i = 1; i < NATIONS; i++) pay[i] *= down; } // nobody pays more than it costs elsewhere
    if (g != G_CAN && nations_eats_war(g)) for (int i = 1; i < NATIONS; i++) if (fights(n, i)) pay[i] = fmax(pay[i], fmin(pay[i] * ARMY_PAYS, low * .97)); // an army can't wait
    for (int i = 1; i < NATIONS; i++) if (deals_hunts(s, i)) pay[i] = ask[i] = 0; // you help the other side: they don't trade with you
    int m = 0; for (int i = 1; i < NATIONS; i++) { const double v = buy ? ask[i] : pay[i]; if (v <= 0) continue; const int32_t kg = lot(s, g, i, buy, buy ? sqrt(n->of[i].K[g] / K) : sqrt(n->of[i].people / 3500) * (g == G_FISH ? .2 + 2 * n->of[i].K[G_CAN] / cans : nations_eats_war(g) && fights(n, i) ? 3 : 1)); if (!kg) continue;
        const Row r = {.who = (uint8_t)i, .kg = kg, .price = (float)v}; int at = m; while (at > 0 && (buy ? out[at - 1].price > r.price : out[at - 1].price < r.price)) at--; if (at >= most) continue; if (m < most) m++; memmove(out + at + 1, out + at, sizeof(Row) * (size_t)(m - 1 - at)); out[at] = r; }
    return m;
}
int32_t market_rests(const State *s, int g) { int64_t n = 0; for (int i = 0; i < s->world.nbid; i++) { const Bid *b = &s->world.bid[i]; if (b->on && !b->buy && b->good == g) n += b->kg - b->done; } return (int32_t)(n > INT32_MAX ? INT32_MAX : n); } // yours, waiting for your price: the ship leaves it alone
int32_t market_sold(const State *s, int g) { int64_t n = 0; for (int i = 0; i < s->world.nbid; i++) { const Bid *b = &s->world.bid[i]; if (b->on && !b->buy && b->good == g) n += b->done - b->sent; } return (int32_t)(n > INT32_MAX ? INT32_MAX : n); } // somebody took it, and it still has to go on the ship
int32_t market_free(const State *s, int g) { const int32_t n = deals_lies(s, g) - market_sold(s, g); return n > 0 ? n : 0; } // what you have that nobody has bought yet: you can only sell that
static void close_(State *s, Bid *b) { if (b->kg > b->done || (!b->buy && b->sent < b->done)) return; const int i = (int)(b - s->world.bid); play_news(&s->world.play, NEWS_FILLED, i); b->on = 0; }
int64_t market_paid(State *s, int g, int32_t kg, double other) { // a box went into the ship: what it brings in, sold ones first
    double c = 0; for (;;) { Bid *b = NULL; for (int i = 0; i < s->world.nbid; i++) { Bid *q = &s->world.bid[i]; if (q->on && !q->buy && q->good == g && q->done > q->sent && (!b || q->since < b->since)) b = q; } if (!b || kg <= 0) break; const int32_t n = kg < b->done - b->sent ? kg : b->done - b->sent; c += n * (double)b->mean; b->sent += n; kg -= n; close_(s, b); }
    return (int64_t)(c + kg * other);
}
static int32_t trade(State *s, Bid *b, const Row *r, float price) { // with one country. Returns the kilos
    Trade *t = &s->world.trade; Play *p = &s->world.play; Market *m = &t->market; int32_t kg = b->kg - b->done; if (kg > r->kg) kg = r->kg; const int g = b->good; if (!b->buy) { const int32_t can = market_free(s, g) / 100 * 100; if (kg > can) kg = can; if (kg <= 0) return 0; }
    if (b->buy) { if (kg * (double)price > (double)p->cash) kg = (int32_t)((double)p->cash / price) / 100 * 100; if (kg < 100 && kg < b->kg - b->done) return 0; int k = 0, used = 0; for (int i = 0; i < CARGOES; i++) used += t->cargo[i].on; if (used >= CARGOES - 2) return 0; while (t->cargo[k].on) k++;
        const int64_t cost = (int64_t)(kg * (double)price); if (kg <= 0 || !play_afford(p, cost)) return 0; book(s, IMPORTS, g, kg, (double)play_spend(p, cost)); t->cargo[k] = (Cargo){.on = 1, .from = r->who, .good = (uint8_t)g, .kg = kg, .cost = cost, .since = p->tick, .at = p->tick + deals_sea(r->who)}; t->bought[g] += kg; t->kept[g] += kg; }
    b->mean = (float)((b->mean * (double)b->done + (double)price * kg) / (b->done + kg)); b->done += kg; b->who = r->who; if (!b->buy) nations_supply(&s->world.earth.n, r->who, g, kg); m->push[g] = clampf(m->push[g] + (b->buy ? PRESSES : -PRESSES) * (float)(kg / world_makes(s, g)), -PRESS_MOST, PRESS_MOST);
    m->eaten[m->next % EATEN] = (Eaten){.good = (uint8_t)g, .who = r->who, .buy = b->buy, .kg = kg, .day = p->tick / DAY}; m->next++; close_(s, b); return kg;
}
static void match(State *s, Bid *b, int hour) {
    for (int turn = 0; turn < 8 && b->on && b->done < b->kg; turn++) { Row r; if (!market_rows(s, b->good, b->buy, &r, 1)) return; const int fits = b->buy ? r.price <= b->price * 1.0005f : r.price >= b->price * .9995f; if (fits) { if (!trade(s, b, &r, r.price)) return; continue; }
        if (!hour) return; Row all[12]; const int n = market_rows(s, b->good, !b->buy, all, 12); int ahead = 0; for (int i = 0; i < n; i++) ahead += b->buy ? all[i].price > b->price : all[i].price < b->price; // others who offer a better price than you are served first
        const float gap = fabsf(r.price / b->price - 1), luck = .4f * expf(-gap / .04f) / (1 + .4f * (float)ahead); if ((float)(mix(s->world.play.tick, (uint32_t)(b - s->world.bid), s->world.seed) % 10000) / 10000 < luck) { if (r.kg > 4000) r.kg = 4000; trade(s, b, &r, b->price); } return; }
}
static uint16_t squeeze(double cents) { return (uint16_t)(fmin(fmax(log(fmax(cents, 1)) / 14, 0), 1) * 65535); }
float market_was(const State *s, int g, int ago) { const Prices *h = &s->world.earth.prices; return ago >= PRICE_DAYS || (uint32_t)ago >= h->n || !h->v[g][(h->n - 1 - (uint32_t)ago) % PRICE_DAYS] ? 0 : (float)exp(h->v[g][(h->n - 1 - (uint32_t)ago) % PRICE_DAYS] / 65535. * 14); } // cents a kilo that many days ago, 0: nobody wrote it down
void market_deeper(State *s) { // a save from when the market was thin: prices were pushed far up, and orders that waited would all fill at once and take all the money. They go on waiting, a little below what it costs now
    if (!s->world.earth.n.made) return; memset(s->world.trade.market.push, 0, sizeof s->world.trade.market.push);
    for (int i = 0; i < s->world.nbid; i++) { Bid *b = &s->world.bid[i]; Row r; if (b->on && b->buy && b->done < b->kg && market_rows(s, b->good, 1, &r, 1) && b->price > r.price * .95f) b->price = floorf(r.price * .95f); }
}
void market_hour(State *s) {
    Market *m = &s->world.trade.market; if (!s->world.earth.n.made) return; for (int g = 0; g < GOODS; g++) m->push[g] = clampf(m->push[g] * (1 - .6f / 24), -PRESS_MOST, PRESS_MOST); for (int i = 0; i < s->world.nbid; i++) if (s->world.bid[i].on) match(s, &s->world.bid[i], 1);
    Prices *h = &s->world.earth.prices; if (!h->n || s->world.play.tick % DAY < HOUR) { for (int i = 0; i < MARKET_MANY; i++) { Row r; const int g = MARKET_GOODS[i]; h->v[g][h->n % PRICE_DAYS] = market_rows(s, g, 0, &r, 1) ? squeeze(r.price) : 0; } h->n++; }
}
int market_order(State *s, const Order *o) {
    if (o->what == DO_UNBID) { if (o->who < (uint32_t)s->world.nbid && s->world.bid[o->who].on) { Bid *b = &s->world.bid[o->who]; b->kg = b->done; if (b->buy || b->sent >= b->done) b->on = 0; } return 1; } if (o->what != DO_BID) return 0;
    const int g = (int)(o->who & 15), buy = (int)(o->who >> 4 & 1); if (!(o->x >= 100 && o->x <= BID_MOST)) return 1; const int32_t kg = (int32_t)round((double)o->x / 100) * 100; int known = 0; for (int i = 0; i < MARKET_MANY; i++) known |= MARKET_GOODS[i] == g; if (!known || kg < 100 || kg > BID_MOST || !(o->z >= 1 && o->z < 1e6f)) return 1;
    Bid *b = NULL; for (int i = 0; i < s->world.nbid; i++) { Bid *q = &s->world.bid[i]; if (q->on && q->good == g && q->buy == buy && q->done < q->kg && q->kg <= BID_MOST - kg && fabsf(q->price - o->z) < .005f) { q->kg += kg; b = q; break; } } // the same again: one bigger order
    if (!b) for (int i = 0; i < BIDS && !b; i++) if (!s->world.bid[i].on) { if (i >= s->world.nbid) s->world.nbid = i + 1; b = &s->world.bid[i]; *b = (Bid){.on = 1, .buy = (uint8_t)buy, .good = (uint8_t)g, .kg = kg, .price = o->z, .since = s->world.play.tick}; } if (b) match(s, b, 0); return 1;
}

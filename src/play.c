// The country, one step at a time: 120 steps a second, more when time runs faster. Nothing here knows about pictures.
// Every kilogram is in one place and every cent belongs to someone. A price only moves for a reason you can see.
#include <stddef.h>
#include "game.h"
#include "home.h"
#include "noise.h"
#include <string.h>

static const float BERTH[BOATS] = {34, -30, 45, -41, 56, -52}; // metres along the quay: the ship lies between them
enum { CREW = 10, HANDS = 80, MORE_HANDS = 170, MILL_HANDS = 100, FARM_HANDS = 30, TEACHERS = 60, WAY_IN = SHIP_IN, DERRICK = 260, CRANE = PORT_CRANE, BOX = 2000 }; // ticks for one box: by hand on a rope, or with a crane

static uint32_t dice(const State *s, uint32_t what) { return hash2((int)(s->world.play.tick / HOUR), (int)what, s->world.seed * 31 + 7); }
static void news(Play *p, uint32_t what, int64_t how) { p->news = what; p->news_what = how; p->news_at = p->tick; p->news_n++; }
static State *of(Play *p) { return (State *)((char *)p - offsetof(State, world.play)); }
static int64_t earn(Play *p, int64_t *from, int64_t c) { if (c > *from) c = *from; *from -= c; p->cash += c; p->today[0] += c; tally(of(p), from == &p->pocket ? L_TAX : L_SOLD, c); return c; }
static int64_t spend(Play *p, int64_t *to, int64_t c) { if (c > p->cash) c = p->cash; if (c < 0) c = 0; p->cash -= c; *to += c; p->today[1] += c; tally(of(p), to == &p->pocket ? L_WAGES : L_GOODS, c); return c; }
static int afford(Play *p, int64_t c) { if (p->cash >= c) return 1; news(p, NEWS_POOR, c - p->cash); return 0; }
static void pop(State *s, float x, float y, float z, int64_t c) { s->pops[s->npop++ % 8] = (Pop){x, y, z, c, s->world.play.tick}; }
// GDP: what the whole country makes in a year. Fish count for what they fetch, cans for what they are worth more than the fish and tin inside.
enum { MAKES_DAYS = 20 }; // GDP looks back this far: one good day is no richer country
static void makes(Play *p, double cents) { p->makes += (float)(cents / MAKES_DAYS); }
void play_makes(Play *p, double cents) { makes(p, cents); }
int64_t play_earn(Play *p, int64_t c) { return earn(p, &p->abroad, c); }
int64_t play_tax(Play *p, int64_t c) { return earn(p, &p->pocket, c); } // from your own people
int64_t play_wages(Play *p, int64_t c) { return spend(p, &p->pocket, c); }
int64_t play_spend(Play *p, int64_t c) { return spend(p, &p->abroad, c); }
int play_afford(Play *p, int64_t c) { return afford(p, c); }
void play_pay(Play *p, int64_t c) { const int64_t was = p->today[1], a = spend(p, &p->pocket, c / 2), b = spend(p, &p->abroad, c - c / 2); book(of(p), IMPORTS, G_MACH, 0, (double)b); p->today[1] = was; tally_as(of(p), L_WAGES, L_BUILD, a); tally_as(of(p), L_GOODS, L_BUILD, b); } // what you build is no daily cost: the treasury tells how the country itself is doing
static void pay_road(Play *p, int64_t c) { play_pay(p, c); tally_as(of(p), L_BUILD, L_ROAD, c); }
static void ship_in(Play *p, int64_t c) { const int64_t was = p->today[1], b = spend(p, &p->abroad, c); book(of(p), IMPORTS, G_MACH, 0, (double)b); p->today[1] = was; tally_as(of(p), L_GOODS, L_BUILD, b); } // the same for what comes ready-made from abroad
static void fuel(State *s, int64_t c) { const float kilo = s->world.trade.power.fuel; const double paid = (double)spend(&s->world.play, &s->world.play.abroad, c); book(s, IMPORTS, G_FUEL, paid / (double)(kilo > 1 ? kilo : 145), paid); tally_as(s, L_GOODS, L_FUEL, (int64_t)paid); } // for the boats and the trucks
static int64_t per_head(const State *s, int64_t c) { return c * s->town.homes / HOME_PEOPLE; } // a sum that was set for the people of the first day
uint32_t play_opens(const State *s) { // the cards of the Build menu that make sense by now. A few at first, one more whenever you have a use for it
    const Play *p = &s->world.play; int linked = 0, big = 0, mill = 0, boats = 0, zones = 0, deal; for (int k = 0; k < WORKS; k++) if (p->works[k].on && !on_foot(p->works[k].size)) linked += p->works[k].linked, big += p->works[k].size == BIG, mill += p->works[k].size == MILL; for (int k = 0; k < BOATS; k++) boats += p->boat[k].on; for (int k = 0; k < ZONES; k++) zones += p->zone[k].on;
    const int aim = deals_aim(s, &deal); const uint32_t done = s->world.trade.done; uint32_t o = 1u << T_FISHERY | 1u << T_FARM | 1u << T_GENERATOR | 1u << T_SOLAR | 1u << T_LINE | 1u << T_ROAD;
    if (p->sold || boats > 1 || aim == AIM_BOAT) o |= 1u << T_BOAT; if (big || (p->sold && boats > 1) || aim == AIM_BIGGER) o |= 1u << T_BIGGER; if (p->ship.crane || big || mill || zones || done || aim == AIM_CRANE) o |= 1u << T_CRANE; if (mill || done || aim == AIM_MILL || play_has(p, SCHOOL)) o |= 1u << T_MILL; if (s->world.railway.count || p->nlaid || linked || s->world.trade.rail.on) o |= 1u << T_RAIL; if (play_kiln(p) >= 0 || (p->sold && linked > 1) || aim == AIM_KILN) o |= 1u << T_KILN; if (play_has(p, SCHOOL) || p->sold >= SCHOOL_AIM || aim == AIM_SCHOOL) o |= 1u << T_SCHOOL; if (play_has(p, FORGE) || s->world.food.skill >= MILL_SKILL) o |= 1u << T_FORGE; if (play_has(p, SHELLS) || s->world.food.skill >= MILL_SKILL) o |= 1u << T_SHELLS; if (play_has(p, BASE) || s->world.food.skill >= MILL_SKILL || s->world.siege.stage || war_men(s) || war_enemy(s)) o |= 1u << T_BASE; return o;
}
float play_gdp(const State *s) { // dollars a year for each person
    const Play *p = &s->world.play; const float people = (float)s->town.homes; if (people < 1) return 0;
    return ((float)per_head(s, 24 * CLOVES + COST_COUNTRY) + (float)per_head(s, 24 * CLOVES) * BRIGHT * s->world.trade.power.lit + people * PEOPLE_EAT / 3 * (float)p->fish_price + fmaxf(p->makes, 0)) * 3.65f / people; // the people's own work, the schools and nurses, and yours
}
float play_gdp_first(const State *s) { const float people = (float)s->town.homes; return people < 1 ? 0 : ((float)per_head(s, 24 * CLOVES + COST_COUNTRY) + people * PEOPLE_EAT / 3 * 78) * 3.65f / people; } // before you came
void play_news(Play *p, int what, int64_t much) { news(p, (uint32_t)what, much); }
int play_ship_wants(const Play *p) { return p->sold ? 3000 : 1000; } // kilos of cans that a ship comes for. The first one is not so picky
int play_box_time(const Play *p) { return (p->ship.crane == 1 ? CRANE : DERRICK) * (of((Play *)p)->world.raid.hurt[PLACE_PORT] > 0 ? 3 : 1); } // a bombed port loads by hand between the ruins
int play_aim(const State *s) { // the next step, read off what you have. Nothing to keep, so it can't go wrong
    const Play *p = &s->world.play; int on = 0, loose = 0, big = 0, boats = 0, all = 0; const int farm = play_farm(p); for (int k = 0; k < WORKS; k++) if (p->works[k].on) { const Works *w = &p->works[k]; all++; if (on_foot(w->size)) continue; on += w->size <= BIG; loose += !w->linked; big += w->size == BIG; } for (int k = 0; k < BOATS; k++) boats += p->boat[k].on;
    Supply u; power_supply(s, &u); int lack, a, b; const int k = power_first(s, &u, &lack); if (k >= 0 && p->works[k].size == FARM && !(lack == LACK_PLANT && p->sold && !on) && (lack != LACK_LINE || power_link(s, &u, k, &a, &b) * COST_WIRE > 800000)) lack = LACK_NONE; // a farm goes on by hand, so a dear line is up to you
    if (!all) return AIM_START; /* fish or wheat, as you like */ if (loose && (k < 0 || p->works[k].size == FARM)) return AIM_ROAD; /* a farm works by hand: what is made has to get away first */ if (lack == LACK_PLANT) return AIM_POWER; if (lack == LACK_LINE) return AIM_LINE; if (loose) return AIM_ROAD; if (lack == LACK_MORE) return AIM_MORE;
    if (!on) return farm < 0 ? AIM_FISHERY : !p->works[farm].made ? AIM_CANS : !p->sold ? AIM_SHIP : AIM_FISHERY;
    if (!p->tinned) return AIM_CANS; if (!p->sold) return AIM_SHIP; if (boats < 2) return AIM_BOAT; /* one boat keeps a fishery busy for half a day */ if (farm < 0 && all < WORKS) return AIM_FARM; if (power_plants(s) && (power_light(s, &u, &a) > 0 || u.plan[TOWN] == TOWN)) return AIM_LIGHT;
    if (p->sold >= SCHOOL_AIM && play_seats(s, 0) < .5f && play_has(p, SCHOOL) < 6 && all < WORKS) return AIM_SCHOOL; /* people take the longest, so they come first */
    return !big ? AIM_BIGGER : !p->ship.crane ? AIM_CRANE : p->sold >= 3000000 && s->world.food.skill >= KILN_SKILL && play_kiln(p) < 0 && all < WORKS ? AIM_KILN : s->world.food.skill >= FORGE_SKILL && !play_has(p, FORGE) && all < WORKS ? AIM_FORGE : p->sold < SELL_AIM ? AIM_SELL : AIMS;
}
_Static_assert(FLEET + 1 == 49, "nations.h has room for so many");
static uint8_t *extra_of(State *s, int e) { return e == QUAY ? &s->world.earth.quay : e == FLEET ? &s->world.earth.fleet : &s->world.trade.extra[e]; }
static uint8_t *lift_of(State *s, int e) { return e == QUAY ? &s->world.earth.quay_lift : e == FLEET ? &s->world.earth.fleet_lift : &s->world.trade.lift[e]; }
static uint8_t *ahead_of(State *s, int e) { return e == QUAY ? &s->world.earth.quay_ahead : &s->world.earth.ahead[e]; }
int play_level(const State *s, int e) { return 1 + *extra_of((State *)s, e); } // e: a building, or WORKS and then the power plants, or FLEET, or QUAY
int play_lift(const State *s, int e) { return *lift_of((State *)s, e); } // hours until the next level is ready. 0: nobody is building
int play_booked(const State *s, int e) { return play_level(s, e) + (play_lift(s, e) > 0) + *ahead_of((State *)s, e); } // the level it will have once all you paid for is built
float play_gives(int level) { const float n = (float)(level - 1); return 1 + LEVEL_MORE * n + LEVEL_BETTER * n * n; }
float play_wants(int level) { return 1 + LEVEL_MORE * (float)(level - 1); } // power and people, of what it took when it was new
float play_times(const State *s, int e) { return play_gives(play_level(s, e)); } // how much more it does than when it was new
float play_lifts(const State *s) { return BOX_BIG * play_times(s, QUAY); } // what hangs on the crane at once
int play_boats(const Play *p) { int n = 0; for (int k = 0; k < BOATS; k++) n += p->boat[k].on; return n; }
float play_boat_size(const State *s) { return 1 + .045f * (float)(play_level(s, FLEET) - 1); } // how much longer a boat is than a new one
int32_t play_hold(const State *s) { return (int32_t)(HOLD * play_times(s, FLEET)); }
static double step_up(int level) { double c = .6; for (int i = 1; i < level; i++) c *= LEVEL_DEARER; return c; } // what the level after this one costs, of the price of a new one
static int64_t round_up(double c) { return (int64_t)(c / 10000 + .5) * 10000; }
int64_t play_boat_cost(const State *s) { double c = 1; for (int l = 1; l < play_booked(s, FLEET); l++) c += step_up(l); return round_up(COST_BOAT * c); } // a new boat is as big as the others, and costs what they did
static int64_t new_cost(const State *s, int e) { if (e == QUAY) return COST_CRANE; if (e == FLEET) return (int64_t)COST_BOAT * play_boats(&s->world.play); if (e >= WORKS) return s->world.trade.power.plant[e - WORKS].kind == SOLAR ? COST_SOLAR : COST_GENERATOR; switch (s->world.play.works[e].size) { case FARM: return COST_FARM; case MILL: return COST_MILL; case KILN: return COST_KILN; case SCHOOL: return COST_SCHOOL; case FORGE: return COST_FORGE; case SHELLS: return COST_SHELLS; case BASE: return COST_BASE; default: return COST_BIGGER; } }
int64_t play_levels_cost(const State *s, int e, int n) { int64_t all = 0; const int from = play_booked(s, e); for (int i = 0; i < n; i++) all += round_up((double)new_cost(s, e) * step_up(from + i)); return all; } // the next n levels you have not paid for
int64_t play_level_cost(const State *s, int e) { return play_levels_cost(s, e, 1); }
float play_level_skill(int level) { return level <= LEVEL_SKILL ? 0 : .1f * (float)(level - LEVEL_SKILL); } // how much of the country must have been to school to build it
int play_level_why(const State *s, int e) { // what keeps you from paying for one more level. While one is being built the next can wait in line
    const Play *p = &s->world.play; const Trade *t = &s->world.trade; if (e < 0 || e > QUAY) return LEVEL_GONE; if (e == QUAY ? p->ship.crane != 1 : e == FLEET ? !play_boats(p) : e < WORKS ? !p->works[e].on || p->works[e].rise : !t->power.plant[e - WORKS].on || t->power.plant[e - WORKS].rise) return LEVEL_GONE;
    if (e < WORKS && p->works[e].size == SMALL) return LEVEL_GONE; /* it becomes a big one first */ const int next = play_booked(s, e) + 1; return next > LEVELS_MOST ? LEVEL_TOP : s->world.food.skill < play_level_skill(next) ? LEVEL_SCHOOL : p->cash < play_level_cost(s, e) ? LEVEL_MONEY : LEVEL_OK;
}
int play_levels_can(const State *s, int e, int most) { // how many levels you can pay for at once, up to so many
    if (play_level_why(s, e) != LEVEL_OK) return 0; const int from = play_booked(s, e); int n = 1; while (n < most && from + n + 1 <= LEVELS_MOST && s->world.food.skill >= play_level_skill(from + n + 1) && s->world.play.cash >= play_levels_cost(s, e, n + 1)) n++; return n;
}
static void levels(State *s) { for (int e = 0; e <= QUAY; e++) { uint8_t *lift = lift_of(s, e); if (!*lift || --*lift) continue; ++*extra_of(s, e); news(&s->world.play, NEWS_LEVEL, e); if (*ahead_of(s, e)) --*ahead_of(s, e), *lift = (uint8_t)(LEVEL_HOURS * play_level(s, e)); } } // once an hour. The next one in line starts right away
int play_room(const Play *p, int k) { const Works *w = &p->works[k]; return only_sends(w->size) ? 0 : (int)(w->size == MILL ? MILL_ROOM : is_shop(w->size) ? FORGE_ROOM : w->size == BIG ? 40000 : 16000) * fmaxf(play_times(of((Play *)p), k), (float)play_level(of((Play *)p), k)) * (rail_serves(of((Play *)p), k) ? RAIL_ROOM : 1) + (of((Play *)p)->world.railway.count && rail_serves(of((Play *)p), k) ? (w->size == MILL ? 50 : 1) * WAGONS * WAGON : 0) /* a whole train load fits on top, so it never comes back for what it could have taken. Ore is of use nowhere else: the mill has room for all you order */ - w->raw - w->coming; } // how much more fish it can take in
static int hands(const Play *p, int k) { const Works *w = &p->works[k]; return (int)(play_wants(play_level(of((Play *)p), k)) * (float)(w->size == FARM ? FARM_HANDS : w->size == BASE ? 0 : w->size == SCHOOL ? TEACHERS : is_shop(w->size) ? MORE_HANDS : w->size == MILL || w->size == KILN ? MILL_HANDS : w->size == BIG ? MORE_HANDS : HANDS)); }
int play_staff(const State *s, int k) { return hands(&s->world.play, k); }
float play_wheat_days(const State *s) { return s->world.play.wheat * 1.3f / (s->town.homes * PEOPLE_EAT * .667f * .4f); }

int play_has(const Play *p, int size) { int n = 0; for (int k = 0; k < WORKS; k++) n += p->works[k].on && p->works[k].size == size; return n; }
int play_loose(const Play *p, int size) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == size && !zone_at(p, p->works[k].x, p->works[k].z, NULL)) return 1; return 0; } // is there one outside the zones?
int play_first(const Play *p, int size) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == size) return k; return -1; }
float play_seats(const State *s, int ready) { float n = 0; for (int k = 0; k < WORKS; k++) { const Works *w = &s->world.play.works[k]; n += w->on && w->size == SCHOOL && !(ready && (w->rise || w->short_of == 2 || w->short_of == 3)) ? play_times(s, k) : 0; } return clampf((float)(n * SCHOOL_SEATS) / fmaxf((float)s->town.homes, 1), 0, 1); } // the part of your people there is room for. ready: only where they teach today
float play_skill_for(int size) { return size == KILN ? KILN_SKILL : size == MILL ? MILL_SKILL : size == FORGE ? FORGE_SKILL : size == SHELLS ? SHELLS_SKILL : 0; } // the harder it is to make, the more of your people must have been to school first
float play_faster(const State *s) { return 1 + SCHOOL_GIVES * s->world.food.skill; } // how much more a factory makes because of the schools
static void learn(State *s) { // reading comes in weeks, engineers take years: the more know, the longer the next one takes. With room for all, 1 in 10 after ten days, 3 in 10 after six weeks, half after four months, 9 in 10 after ten years
    float *skill = &s->world.food.skill; const float was = *skill, to = play_seats(s, 1); *skill += (to - was) * (to > was ? .0005f * (1 - was) * (1 - was) : .0009f); static const uint8_t WALL[] = {KILN, MILL, SHELLS, FORGE}; for (int i = 0; i < 4; i++) if (was < play_skill_for(WALL[i]) && *skill >= play_skill_for(WALL[i])) news(&s->world.play, NEWS_SKILL, WALL[i]);
}
int play_farm(const Play *p) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == FARM) return k; return -1; }
int play_hands(const Play *p) { int n = 0, boats = -1; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].linked && !p->works[k].rise) n += hands(p, k); for (int k = 0; k < BOATS; k++) boats += p->boat[k].on; for (int i = 0; i < LORRIES; i++) n += p->lorry[i].on; return n + (boats > 0 ? boats * CREW : 0); } // the jobs you brought. The first boat was there before you
int play_missing(const State *s) { const int n = play_hands(&s->world.play) - (int)fmaxf((float)s->town.homes / HANDS_IN - (float)war_men(s), 0); return n > 0 ? n : 0; } // workers your buildings could use and the town does not have. A soldier does not work
int32_t play_waits(const State *s) { const int32_t over = s->world.play.cans - play_keeps(s); return (over > 0 ? over : 0) + deals_loose(s); } // kilos on the quay that nobody has ordered: cans and wheat, for any ship

// ---- the start ----
static void berth(const State *s, int k, float back, float *x, float *z) { quay_at(s, BERTH[k], back, x, z); }
static float deep(const State *s, float x, float z) { return ground_at(s, x, z); }
static void find_shoals(State *s) { // four places over deep water that a boat can reach in a straight line
    Play *p = &s->world.play; static const float FAR[SHOALS] = {250, 390, 560, 760};
    for (int k = 0; k < SHOALS; k++) { float best = -1e9f; Shoal *o = &p->shoal[k]; o->fish = o->most = 150000 + 30000 * k; quay_at(s, 0, -FAR[k], &o->x, &o->z);
        for (int a = -11; a <= 11; a++) { const float t = a * .085f; float x, z, mx, mz, worst = -99; quay_at(s, sinf(t) * FAR[k], -cosf(t) * FAR[k], &x, &z); if (fabsf(x) > WORLD / 2 - 60 || fabsf(z) > WORLD / 2 - 60) continue; quay_at(s, 0, -45, &mx, &mz); for (int i = 0; i <= 40; i++) worst = fmaxf(worst, deep(s, mixf(mx, x, i / 40.f), mixf(mz, z, i / 40.f)));
            for (int i = 0; i < 12; i++) worst = fmaxf(worst, deep(s, x + cosf(i * .5236f) * 45, z + sinf(i * .5236f) * 45)); float near = 1e9f; for (int q = 0; q < k; q++) near = fminf(near, hyp(p->shoal[q].x - x, p->shoal[q].z - z));
            const float v = fminf(-worst, 4) * 3 + fminf(near, 260) * .02f - fabsf(t) * .8f + (k & 1 ? t : -t) * 1.5f; if (v > best) { best = v; o->x = x; o->z = z; } } }
}
static void begin(State *s) {
    Play *p = &s->world.play; memset(p, 0, sizeof *p); p->made = 1; p->speed = 1; p->cash = CASH_FIRST; p->pocket = s->world.food.village ? 600000 : 6000000; p->abroad = 100000000000; p->wheat = s->world.food.village ? 1000 : 11000; p->fish_price = 78; p->bread_price = 45; p->can_price = 320; find_shoals(s);
    // Something runs already when you arrive: a boat full of fish comes in, some fish lies on the ice, and a ship waits at the quay for the first thing you make.
    Boat *b = &p->boat[0]; b->on = 1; b->doing = HOMEWARD; b->fish = HOLD; p->raw = 5000; p->landed = b->fish + p->raw; p->hunger = .1f; { float x, z; quay_at(s, 0, -45, &x, &z); const Shoal *q = &p->shoal[0]; const float far = hyp(q->x - x, q->z - z), t = clampf(150 / far, 0, 1); b->x = mixf(x, q->x, t); b->z = mixf(z, q->z, t); b->turn = atan2f(z - b->z, x - b->x); } /* on the way home from the nearest fish: that water is deep */ b->speed = 16; p->ship = (Ship){.doing = AT_QUAY, .t = 10 * 120};
}
static void old_times(State *s) { // a game from when there were villages and a warehouse that fed them: the fish goes back to the harbour and the money for the warehouse to you
    Play *p = &s->world.play; Food *f = &s->world.food; Power *q = &s->world.trade.power; for (int v = 0; v < VILLAGES; v++) { p->raw += f->stock[v] + f->van[v].fish; f->stock[v] = 0; f->hunger[v] = 0; f->van[v] = (Van){0}; }
    for (int k = 0; k < WORKS; k++) { Works *w = &p->works[k]; if (!w->on || w->size != STORE) continue; p->raw += w->raw; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->lorry[i].works == k) p->raw += p->lorry[i].raw, p->lorry[i].on = 0; *w = (Works){0}; p->abroad -= COST_STORE; p->cash += COST_STORE;
        int to = -1; for (int i = 0; i < WIRES; i++) { Wire *e = &q->wire[i]; if (!e->on || (e->a != k && e->b != k)) continue; const int far = e->a == k ? e->b : e->a; if (to < 0) { to = far; e->on = 0; } else if (e->a == k) e->a = (uint8_t)to; else e->b = (uint8_t)to; } // what hung on it hangs on what it hung on
        for (uint32_t i = 0; i < p->nlaid; i++) if (p->laid[i] == k) { for (uint32_t e = i; e + 1 < p->nlaid; e++) p->laid[e] = p->laid[e + 1]; p->nlaid--; for (int e = 0; e < PLANTS; e++) if (q->plant[e].on && q->plant[e].after > i) q->plant[e].after--; break; } }
}
static void rejoin(State *s, const uint8_t *was) { // the roads to the villages are gone. Who used one gets a new one for nothing
    Play *p = &s->world.play; const Yard *y = &s->town.port; for (int k = 0; k < WORKS; k++) { if (!p->works[k].on || !was[k] || p->works[k].linked || p->nroad >= ROADS || s->town.nway >= WAYS || p->nlaid >= sizeof p->laid) continue; float m; const Order o = {.what = DO_ROAD, .who = (uint32_t)k, .x = y->x - y->ox * 53 - y->ax * 8, .z = y->z - y->oz * 53 - y->az * 8}; Road *r = &p->road[p->nroad]; if (lay_find(s, &o, r, &m) != SITE_OK) { r->n = 0; continue; }
        p->laid[p->nlaid++] = (uint8_t)(100 + p->nroad); lay_road(s, (int)p->nroad++); lay_loops(s); lay_cables(s); }
}
void play_ready(State *s) { // after loading or making a world
    Play *p = &s->world.play; if (s->world.kind != LAND_ZANZIBAR || s->town.port.half <= 0) { p->made = 0; return; } if (!p->made) begin(s); power_ready(s); if (p->boat[0].on && p->boat[0].doing == IDLE) p->boat[0].doing = READY; /* it used to wait for your word */ const int old = !s->world.food.grown; uint8_t was[WORKS]; for (int k = 0; k < WORKS; k++) was[k] = p->works[k].linked; if (old) old_times(s); grow_wake(s); if (old) rejoin(s, was); live_ready(s); s->nbuilt = 0; memset(s->pops, 0, sizeof s->pops);
}

// ---- boats ----
static float round_(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
static void steer(const State *s, Boat *b, float x, float z, float want, float agile) { // towards a spot, round the dhows and other boats
    const Play *p = &s->world.play; float to = atan2f(z - b->z, x - b->x); const float c = cosf(b->turn), n = sinf(b->turn); float push = 0;
    for (int k = 0; k < BOATS; k++) { const Boat *q = &p->boat[k]; if (q == b || !q->on) continue; const float dx = q->x - b->x, dz = q->z - b->z, f = dx * c + dz * n, l = -dx * n + dz * c; if (f > 2 && f < 34 && fabsf(l) < 11) push += (l > 0 ? -1 : 1) * (1 - f / 34) * .9f; }
    if (p->ship.doing != AWAY) { float sx, sz; quay_at(s, 2, -14, &sx, &sz); const float dx = sx - b->x, dz = sz - b->z, f = dx * c + dz * n; if (f > 0 && f < 60 && fabsf(-dx * n + dz * c) < 26 && b->doing == SAILING) push += (-dx * n + dz * c > 0 ? -1 : 1) * .5f; }
    to += push; const float d = round_(to - b->turn), most = agile / 120; b->turn = round_(b->turn + clampf(d * .03f, -most, most)); const float go = want * clampf(1.25f - fabsf(d) * .55f, .25f, 1); b->speed += clampf(go - b->speed, -5.f / 120, 4.f / 120); b->x += cosf(b->turn) * b->speed / 120; b->z += sinf(b->turn) * b->speed / 120;
}
static int pick_shoal(const Play *p, const Boat *me) { // the most fish for the time it takes, not where everyone is already
    int best = 0; float most = -1; for (int k = 0; k < SHOALS; k++) { int there = 0; for (int i = 0; i < BOATS; i++) there += p->boat[i].on && &p->boat[i] != me && p->boat[i].shoal == k && (p->boat[i].doing == SAILING || p->boat[i].doing == FISHING); const float full = (float)p->shoal[k].fish / 150000, away = 24 + k * 14, v = 1 / (away + 24 / fmaxf(full, .05f) + there * 9); if (v > most) { most = v; best = k; } } return best;
}
static void boats(State *s) {
    Play *p = &s->world.play; const Yard *y = &s->town.port; const float in = atan2f(-y->oz, -y->ox), big = play_times(s, FLEET), longer = play_boat_size(s); const int rough = p->storm < 0; const int32_t hold = play_hold(s);
    for (int k = 0; k < BOATS; k++) { Boat *b = &p->boat[k]; if (!b->on) continue; Shoal *h = &p->shoal[b->shoal]; float x, z; const float back = -((b->x - y->x) * -y->ox + (b->z - y->z) * -y->oz) * 1; // metres from the quay, over the water
        switch (b->doing) {
        case IDLE: break;
        case READY: if (b->wait > 0) { b->wait--; break; } if (rough || (float)p->raw > 100000 * big) break; /* a mountain of fish: no need to burn fuel */ fuel(s, (int64_t)(35000 * big)); makes(p, -(int64_t)(35000 * big)); b->shoal = (uint8_t)pick_shoal(p, b); b->doing = LEAVING; b->speed = 0; break; // fuel for one trip
        case LEAVING: b->speed += clampf(-5.5f - b->speed, -3.f / 120, 3.f / 120); b->x += cosf(b->turn) * b->speed / 120; b->z += sinf(b->turn) * b->speed / 120; if (back > 27) b->doing = SAILING; break;
        case SAILING: steer(s, b, h->x, h->z, 21, .9f); if (hyp(h->x - b->x, h->z - b->z) < 34) { b->doing = FISHING; b->wait = 0; } if (rough) b->doing = HOMEWARD; break;
        case FISHING: { const float a = atan2f(b->z - h->z, b->x - h->x) + .7f; steer(s, b, h->x + cosf(a) * 26, h->z + sinf(a) * 26, 6.5f, .7f); if (++b->wait % 12 == 0) { int32_t kg = (int32_t)(44.f * big * (float)h->fish / 150000 + .5f); if (kg > hold - b->fish) kg = hold - b->fish; if (kg < 0) kg = 0; if ((float)kg > (float)h->fish * big) kg = (int32_t)((float)h->fish * big); h->fish -= (int32_t)((float)kg / big); /* a bigger boat fishes deeper, where there is more */ b->fish += kg; p->landed += kg; } // counted when it leaves the sea
            if (b->fish >= hold || b->wait > 45 * 120 || rough) { b->doing = HOMEWARD; if (b->fish < hold / 2 && !rough) news(p, NEWS_THIN, b->fish); } break; }
        case HOMEWARD: berth(s, k, -46, &x, &z); steer(s, b, x, z, fminf(21, 5 + hyp(x - b->x, z - b->z) * .22f), 1.0f); if (hyp(x - b->x, z - b->z) < 9) b->doing = DOCKING; break;
        case DOCKING: { const float left = back - 7.6f * longer; berth(s, k, -fmaxf(back - 9, 7), &x, &z); const float want = fmaxf(fminf(left * .42f, 9), .6f), to = atan2f(z - b->z, x - b->x), d = round_((left > 5 ? to : in) - b->turn); b->turn = round_(b->turn + clampf(d * .03f, -.011f, .011f)); b->speed += clampf(want - b->speed, -6.f / 120, 3.f / 120); b->x += cosf(b->turn) * b->speed / 120; b->z += sinf(b->turn) * b->speed / 120; berth(s, k, -back, &x, &z); b->x += (x - b->x) * .012f; b->z += (z - b->z) * .012f;
            if (left < .15f) { b->fresh = 0; b->doing = UNLOADING; b->speed = 0; b->wait = 0; } break; }
        case UNLOADING: { b->turn = round_(b->turn + clampf(round_(in - b->turn), -.004f, .004f)); if (++b->wait % 12) break; const int32_t most = (int32_t)(200 * big), kg = b->fish < most ? b->fish : most; b->fish -= kg; p->raw += kg; makes(p, kg * p->fish_price); if (b->wait == 12 && kg && !p->eaten) news(p, NEWS_LANDED, b->fish + kg); if (!b->fish) { b->doing = READY; b->wait = 120; } break; }
        } }
}

// ---- lorries ----
static int32_t keeps(const State *s) { return (int32_t)(CANS_A_DAY(s->town.homes) * KEEP_DAYS); } // the people eat first: this much fish stays at the harbour
int32_t play_keeps(const State *s) { return keeps(s); }
static void lorry(Play *p, int works) { int n = 0; for (int i = 0; i < LORRIES; i++) n += p->lorry[i].on && p->lorry[i].works == works; if (n < (p->works[works].size == MILL || is_shop(p->works[works].size) ? 10 : 6)) for (int i = 0; i < LORRIES; i++) /* heavy goods take more trips */ if (!p->lorry[i].on) { p->lorry[i] = (Lorry){.on = 1, .works = (uint8_t)works, .spare = 240}; return; } }
int32_t play_cans(const State *s) { // kilos of cans a day: what the boats bring less what the people eat, and never more than the factories can take
    const Play *p = &s->world.play; float fish = 0, most = 0; for (int k = 0; k < BOATS; k++) fish += p->boat[k].on ? BOAT_A_DAY * play_times(s, FLEET) : 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].linked && p->works[k].size <= BIG) most += (p->works[k].size == BIG ? 24000 : 9000) * play_times(s, k); return (int32_t)(fmaxf(fminf(fish, most), 0) * .6f);
}
static int from_port(State *s, int k) { // the first load of ore starts at the harbour: a hired truck need not drive all the way there empty
    Play *p = &s->world.play; Works *w = &p->works[k]; const Loop *o = &s->loop[k]; if ((w->size != MILL && !is_shop(w->size)) || !o->n) return 0; int32_t kg = (w->size == MILL ? deals_mix(s) : deals_parts(s, w->size)) - w->coming; const int32_t room = play_room(p, k); if (kg > room) kg = room; if (kg > LOAD) kg = LOAD; if (kg < 900) return 0;
    int n = 0, at = -1; for (int i = 0; i < LORRIES; i++) { const Lorry *l = &p->lorry[i]; if (!l->on) { if (at < 0) at = i; continue; } if (l->works != k) continue; n++; if (l->doing != AT_WORKS && fabsf(l->at - o->port) < 14) return 1; } if (n >= 10 || at < 0) return 0; // one at a time at the crane
    p->lorry[at] = (Lorry){.on = 1, .works = (uint8_t)k, .doing = AT_PORT, .at = o->port, .space = kg, .wait = 300}; w->coming += kg; return 1;
}
static void more_lorries(State *s) { // nobody buys them: one more comes when all are on the road and a full load still waits
    Play *p = &s->world.play; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (!w->on || !w->linked || w->rise || on_foot(w->size) || p->strike || rail_serves(s, k)) continue; int idle = 0, n = 0; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->lorry[i].works == k) n++, idle |= p->lorry[i].doing == AT_WORKS; const int hungry = n < 3 && w->size <= BIG && w->raw < 1000; if (!idle && ((w->size == MILL ? deals_mix(s) - w->coming > LOAD : is_shop(w->size) ? deals_parts(s, w->size) - w->coming > LOAD / 2 && play_room(p, k) > LOAD / 2 : p->raw > (hungry ? 3000 : LOAD) && play_room(p, k) > LOAD / 2) || w->cans > (w->size == FARM ? FARM_DAY / 2 : LOAD)) && !from_port(s, k)) lorry(p, k); }
}
static void harvest(State *s, int32_t kg) { // wheat from your farm: first what you promised, unless the bread runs out, then ten days of bread, and the rest waits on the quay for an order
    Play *p = &s->world.play; Trade *t = &s->world.trade; Food *f = &s->world.food; int32_t out = play_wheat_days(s) < 3 ? 0 : deals_missing(s, G_WHEAT); if (out > kg) out = kg; if (play_wheat_days(s) >= 10) out = kg;
    t->stock[G_WHEAT] += out; f->quay += out; kg -= out; p->wheat += kg; f->own += kg; f->bread += kg; makes(p, (double)kg * WHEAT_COST);
}
void play_harvest(State *s, int32_t kg) { harvest(s, kg); }
static int trains_near(const State *s, float at[][2], int most) { // where trains are, and where they will be in a moment
    int n = 0; float d[CARS];
    for (int k = 0; k < WORKS && s->world.railway.count; k++) {
        const typeof(s->world.railway.train[0]) *f = &s->world.railway.train[k];
        if (f->speed < .1f || !rail_cars(s,k,0,d)) continue; // one that stands at a factory or waits its turn keeps nobody waiting
        const float ahead = f->speed*2, lo = f->at-(f->returning ? ahead : 0), hi = f->at+53+(f->returning ? 0 : ahead);
        for (float q = fmaxf(lo,0); q < hi && n < most; q += 6) if (rail_lane(s,k,q,!f->returning,&at[n][0],&at[n][1])) n++;
    }
    return n;
}
static float train_gap(const Loop *o, float at, float train[][2], int n) { // metres a lorry can drive before a train is in its way
    for (int a = 0; a <= 30 && n; a += 3) {
        const float m = at+(float)a; const int i = (int)(m/2);
        if (i >= o->n) break;
        for (int q = 0; q < n; q++) if (hyp(o->x[i]-train[q][0],o->z[i]-train[q][1]) < 5.5f) return a < 6 ? 1e9f : fmaxf((float)a-9,0); // on the rails already: drive on
    }
    return 1e9f;
}
static void lorries(State *s) {
    float train[256][2]; const int trains = trains_near(s,train,256);
    Play *p = &s->world.play; int32_t promised = 0;
    for (int i = 0; i < LORRIES; i++) if (p->works[p->lorry[i].works].size <= BIG) promised += p->lorry[i].space;
    for (int i = 0; i < LORRIES; i++) { Lorry *l = &p->lorry[i]; if (!l->on) continue; Works *w = &p->works[l->works]; const Loop *o = &s->loop[l->works]; if ((s->world.trade.rail_link[l->works] || (s->world.railway.count && s->rails.gate[l->works] >= 0)) && l->doing == AT_WORKS && !l->raw && !l->cans && !l->space) { l->on = 0; continue; }
        if (!w->linked || !o->n) continue;
        // How far to the lorry in front, on the same round.
        float gap = 1e9f; for (int q = 0; q < LORRIES; q++) { const Lorry *f = &p->lorry[q]; if (q == i || !f->on || f->works != l->works || (f->doing == AT_WORKS && f->spare >= 200)) continue; float d = f->at - l->at; if (d <= 0) d += o->len; gap = fminf(gap, d); }
        if (l->doing == AT_WORKS) { if (l->wait > 0) { l->wait--; continue; } if (p->strike || w->rise) { if (l->spare < 240) l->spare++; continue; }
            if (l->raw) { w->raw += l->raw; w->coming -= l->raw; l->raw = 0; }
            if ((s->world.trade.rail_link[l->works] || (s->world.railway.count && s->rails.gate[l->works] >= 0))) { l->on = 0; continue; }
            const int mill = w->size == MILL || is_shop(w->size); int32_t fish = only_sends(w->size) ? 0 : mill ? (w->size == MILL ? deals_mix(s) : deals_parts(s, w->size)) - w->coming : p->raw - promised; const int32_t room = play_room(p, (int)(w - p->works)); if (fish > room) fish = room; if (fish > LOAD) fish = LOAD; if (fish < 0) fish = 0; const int32_t cans = w->cans > LOAD ? LOAD : w->cans;
            const int early = !p->sold && w->size <= BIG && w->raw > 0 && cans < 900; /* the first load ever is worth waiting for */ const int go = (!early && fish >= (mill ? 900 : 2500)) || cans >= (w->size == FARM ? 1500 : p->sold ? 2500 : 900) || (cans >= 200 && !w->raw && (!w->coming || !p->sold) && w->size != FARM); int busy = 0; for (int q = 0; q < LORRIES; q++) { const Lorry *f = &p->lorry[q]; busy |= q != i && f->on && f->works == l->works && ((f->doing == AT_WORKS && f->spare < 200) || (f->doing == TO_WORKS && f->at > o->len - 26) || (f->doing == TO_PORT && f->at < 9)); }
            if (l->spare && go && !busy) { l->spare = (uint8_t)(l->spare > 2 ? l->spare - 2 : 0); if (l->spare) continue; } // out of its parking place, to the door
            if (!go || (l->spare && busy)) { if (l->spare < 240) l->spare += 2; continue; }
            w->cans -= cans; l->cans = cans; l->space = fish; w->coming += fish; if (!mill) promised += fish; l->doing = TO_PORT; l->at = 0; l->speed = 0; l->wait = 90; continue; }
        if (l->wait > 0) { l->wait--; continue; }
        if (l->doing == AT_PORT && w->size == MILL) { const int32_t kg = l->cans; l->cans = 0; deals_steel(s, kg); l->raw = deals_load(s, l->space); w->coming -= l->space - l->raw; l->space = 0; l->doing = TO_WORKS; continue; }
        if (l->doing == AT_PORT && is_shop(w->size)) { deals_shop(s, w->size, l->cans); l->cans = 0; l->raw = deals_fit(s, w->size, l->space); w->coming -= l->space - l->raw; l->space = 0; l->doing = TO_WORKS; continue; }
        if (l->doing == AT_PORT && w->size == KILN) { deals_cement(s, l->cans); l->cans = 0; l->space = 0; l->doing = TO_WORKS; continue; }
        if (l->doing == AT_PORT && w->size == FARM) { harvest(s, l->cans); l->cans = 0; l->space = 0; l->doing = TO_WORKS; continue; }
        if (l->doing == AT_PORT) { p->cans += l->cans; l->cans = 0; int32_t kg = l->space < p->raw ? l->space : p->raw; p->raw -= kg; w->coming -= l->space - kg; promised -= l->space; l->raw = kg; l->space = 0; l->doing = TO_WORKS; continue; }
        const float stop = (l->doing == TO_PORT ? o->port : o->len) - l->at; const Rail *rail = &s->world.trade.rail; // it waits where the train comes past
        if (rail->speed > 0) for (int q = 0; q < s->track.ngate; q++) { const float to = s->track.gate[q].at - 8 - l->at, at = s->track.gate[q].s; if (s->track.gate[q].works == l->works && to > -1.5f && at > rail->at - (rail->doing == TO_QUAY ? 95 : 6) && at < rail->at + TRAIN_LONG + (rail->doing == TO_STATION ? 95 : 6)) gap = fminf(gap, to + 9.5f); }
        if (trains) gap = fminf(gap, train_gap(o, l->at, train, trains) + 9.5f);
        const float room = fminf(stop, gap - 9.5f), v = fminf(o->v[(int)clampf(l->at / 2, 0, (float)o->n - 1)], sqrtf(2 * 4 * fmaxf(room, 0))); l->speed += clampf(v - l->speed, -6.f / 120, 3.5f / 120); if (l->speed < 0) l->speed = 0; if (l->speed < .3f && room > .4f) l->speed = .3f; l->at += l->speed / 120;
        if (stop < .35f) { l->speed = 0; if (l->doing == TO_PORT) { l->doing = AT_PORT; l->wait = 300; } else { l->doing = AT_WORKS; l->at = 0; l->spare = 0; l->wait = l->raw ? 260 : 30; } } }
}

// ---- the ship ----
static int cans_out(State *s) { // a box of cans for whoever wants them
    Play *p = &s->world.play; Ship *h = &p->ship;
    int kept = 0; for (int i = 0; i < DEALS; i++) kept |= s->world.trade.deal[i].on && s->world.trade.deal[i].good == G_CAN; // cans you promised are not sold to anyone else
    const int32_t gone = market_sold(s, G_CAN), over = p->cans - keeps(s) - market_rests(s, G_CAN) - deals_kept(s, G_CAN), free = over > gone ? over : gone < p->cans ? gone : p->cans; /* what is sold always goes, what waits for your price stays */ if (kept) ; else if (free >= 400 || (free > 0 && h->t > 1200)) { const int32_t box = h->crane == 1 ? (int32_t)play_lifts(s) : BOX, kg = free < box ? free : box; /* a crane lifts whole containers */ p->cans -= kg; h->box = kg; return 1; } return 0;
}
static void ship(State *s) {
    Play *p = &s->world.play; Ship *h = &p->ship; h->t++;
    if (h->doing == AWAY) { const int trade = deals_due(s, WAY_IN), due = trade || play_waits(s) >= play_ship_wants(p) || h->wheat || (play_waits(s) > 0 && h->t > 2 * DAY); if (due && h->t > (trade ? 240 : 1200) && p->storm >= 0) { h->doing = ARRIVING; h->t = 0; h->paid = 0; h->cans = 0; } return; }
    if (h->doing == ARRIVING) { if (h->t >= WAY_IN) { h->doing = AT_QUAY; h->t = 0; } return; }
    if (h->doing == DEPARTING) { if (h->t >= WAY_IN) { h->doing = AWAY; h->t = 0; } return; }
    int back = 0; /* it just set something down on the quay: it does not swing back empty */ if (h->hold > 0) { if (--h->hold) return; back = h->box < 0; float x, z; quay_at(s, 2, -7, &x, &z); if (h->spare[0]) { const int64_t c = deals_land(s); h->paid += c; if (c) pop(s, x, 16, z, c); } else if (h->box < 0) { p->wheat -= h->box; if (!h->wheat) news(p, NEWS_WHEAT, WHEAT_LOAD); } else { h->cans += h->box; p->shipped += h->box; const int64_t c = earn(p, &p->abroad, market_paid(s, G_CAN, h->box, p->can_price)); p->sold += c; h->paid += c; book(s, EXPORTS, G_CAN, h->box, (double)c); pop(s, x, 16, z, c); } h->box = 0; }
    if (h->wheat > 0) { const int32_t kg = h->wheat < 5000 ? h->wheat : 5000; h->wheat -= kg; h->box = -kg; h->hold = play_box_time(p); return; }
    if (back && (deals_out(s) || deals_sell(s, 400) || cans_out(s))) { h->hold = play_box_time(p); return; }
    if (deals_lift(s)) { h->hold = play_box_time(p); return; }
    if (cans_out(s)) { h->hold = play_box_time(p); return; }
    if (deals_sell(s, h->t > 1200 ? 1 : 400)) { h->hold = play_box_time(p); return; }
    if (h->t > 600 && deals_wait(s)) return;
    if (h->t > 1000 && p->sold) { h->doing = DEPARTING; h->t = 0; if (h->paid) news(p, NEWS_PAID, h->paid); } // the first one stays until you have something for it
}

// ---- once an hour: eating, canning, wages, prices ----
static float eat(State *s, float people, int hours, int32_t *stock) { // returns how much of what they need they did not get. A third they grow and dry at home, the rest they buy: canned fish from the port, and bread from the bakeries. Nobody eats raw fish
    Play *p = &s->world.play; const float need = people * PEOPLE_EAT / 24 * hours; if (need < 1) return 0;
    const int32_t small = (int32_t)(need / 3); p->caught_small += small; int32_t want = (int32_t)need - small, fish = (int32_t)(want * (p->wheat > 0 ? .6f : 1)); if (fish > *stock / CAN_FROM) fish = (int32_t)(*stock / CAN_FROM); /* fish: what went into the cans */
    if (fish * p->fish_price > p->pocket) fish = (int32_t)(p->pocket / p->fish_price); const int32_t cans = (int32_t)ceilf(fish * CAN_FROM); *stock -= cans; tally_as(s, L_TAX, L_FOOD, earn(p, &p->pocket, (int64_t)(fish * p->fish_price))); int32_t bread = want - fish; if (bread > want * BREAD_MOST) bread = (int32_t)(want * BREAD_MOST); Trade *t = &s->world.trade; int32_t loaf = t->stock[G_BREAD] - market_sold(s, G_BREAD); if (loaf > bread) loaf = bread; if (loaf * p->bread_price > p->pocket) loaf = (int32_t)(p->pocket / p->bread_price); // bread you bought abroad goes first
    if (loaf > 0) { t->worth[G_BREAD] -= t->worth[G_BREAD] * loaf / t->stock[G_BREAD]; t->stock[G_BREAD] -= loaf; t->used[G_BREAD] += loaf; tally_as(s, L_TAX, L_FOOD, earn(p, &p->pocket, (int64_t)(loaf * p->bread_price))); bread -= loaf; want -= loaf; }
    int32_t wheat = (int32_t)ceilf(bread / 1.3f); if (wheat > p->wheat) { wheat = p->wheat; bread = (int32_t)(wheat * 1.3f); }
    if (bread * p->bread_price > p->pocket) { bread = (int32_t)(p->pocket / p->bread_price); wheat = (int32_t)ceilf(bread / 1.3f); } p->wheat -= wheat; p->baked += wheat; tally_as(s, L_TAX, L_FOOD, earn(p, &p->pocket, (int64_t)(bread * p->bread_price))); p->eaten += cans; { int32_t *kept = &s->world.trade.kept[G_CAN]; *kept -= *kept < cans ? *kept : cans; } /* the ones you bought go first */ int32_t *own = &s->world.food.own; const int32_t home = *own < wheat ? *own : wheat; *own -= home; if (wheat > home) book(s, IMPORTS, G_WHEAT, wheat - home, (double)spend(p, &p->abroad, (int64_t)(wheat - home) * WHEAT_COST));
    return (float)(want - fish - bread) / need;
}
static void hour(State *s) {
    Play *p = &s->world.play; const uint32_t day = p->tick / DAY; const float people = (float)s->town.homes;
    const int every = people < 3000 ? 8 : 1, meal = p->tick / HOUR % (uint32_t)every == 0; const float short_ = meal ? eat(s, people, every, &p->cans) : 0; // the town buys at the port. A village shops three times a day: in one hour it eats less than a can
    if (play_wheat_days(s) < 9) { Trade *t = &s->world.trade; int32_t kg = deals_kept(s, G_WHEAT) - market_sold(s, G_WHEAT); if (kg > 1000) kg = 1000; if (kg > 0) { t->worth[G_WHEAT] -= t->worth[G_WHEAT] * kg / t->stock[G_WHEAT]; t->stock[G_WHEAT] -= kg; t->kept[G_WHEAT] -= kg; t->used[G_WHEAT] += kg; p->wheat += kg; s->world.food.own += kg; s->world.food.bread += kg; } } // the wheat you bought feeds your people before any new load is ordered
    if (!p->ship.wheat && play_wheat_days(s) < 6) { const int32_t kg = (int32_t)clampf(people * (PEOPLE_EAT * .667f * .4f / 1.3f) * 20, 1000, WHEAT_LOAD); p->ship.wheat += kg; p->bought += kg; } // the next load, before the bread runs out: for twenty days, or as much as the ship takes
    more_lorries(s);
    if (meal) p->hunger += (short_ - p->hunger) * .03f * (float)every; Supply power; power_supply(s, &power);
    if (p->hunger > .30f && !p->strike) { p->strike = 1; news(p, NEWS_STRIKE, 0); } else if (p->strike && p->hunger < .12f) { p->strike = 0; news(p, NEWS_FED, 0); } else if (p->hunger > .10f && !p->strike && short_ > .1f && p->tick / HOUR % 24 == 0) news(p, NEWS_HUNGRY, 0);
    /* nothing rots: what you have stays until somebody eats, uses or buys it */ p->makes *= 1 - 1.f / (24 * MAKES_DAYS); deals_keep(s);
    // Fisheries.
    const float staff = fminf(1, fmaxf((float)s->town.homes / HANDS_IN - (float)war_men(s), 0) / fmaxf((float)play_hands(p), 1)); // too few people for all that work: everything goes slower
    { const uint32_t now = p->open | play_opens(s), more = now & ~p->open; if (more && p->open) { p->fresh |= more; for (int i = 0; i < TRAY; i++) if (more >> i & 1) { news(p, NEWS_OPEN, i); break; } } p->open = now; }
    for (int k = 0; k < WORKS; k++) { Works *w = &p->works[k]; if (!w->on || w->rise) continue; w->short_of = 0; if (war_taken(s, w->x, w->z)) { w->short_of = 7; continue; } if (s->world.raid.hurt[k] > 0) { w->short_of = 8; continue; } const float has = power.share[k]; const int64_t pay = (int64_t)(hands(p, k) * WAGE / 24 * ((w->raw > 0 || w->size == SCHOOL) && !p->strike && has > 0 ? 1 : WAGE_IDLE)); const int64_t got = p->strike ? 0 : spend(p, &p->pocket, pay); if (p->strike) { w->short_of = 2; continue; } const float paid = got < pay ? .5f : 1, will = paid * staff * play_faster(s) * play_times(s, k); const int full = (int)fmaxf(30000 * (float)play_level(s, k), 10 * flow_full(s, k)); /* the yard has room for ten days of what it makes */ if (staff < .98f && hands(p, k)) w->short_of = 6; if (paid < 1) { w->short_of = 3; if (p->news != NEWS_BROKE && p->tick / HOUR % 24 == 0) news(p, NEWS_BROKE, 0); } // unpaid, they go on at half speed: that is how the money comes back
        if (on_foot(w->size)) continue; if (has <= 0) w->short_of = 5; if (w->size == FARM) { const int32_t grows = (int32_t)(FARM_DAY / 24 * (BY_HAND + (1 - BY_HAND) * has) * will); if (w->cans >= LOAD || (s->world.trade.stock[G_WHEAT] >= FARM_FULL && play_wheat_days(s) >= 9)) w->short_of = 4; else w->cans += grows, w->made += grows; continue; } if (has <= 0) continue; if (w->size == KILN) { const int32_t kg = (int32_t)(KILN_DAY / 24 * has * will); if (w->cans > full || s->world.trade.stock[G_CEMENT] >= KILN_FULL) { w->short_of = 4; continue; } fuel(s, (int64_t)(kg * KILN_FUEL * (s->world.trade.power.fuel > 1 ? s->world.trade.power.fuel : 145))); w->cans += kg; w->made += kg; continue; } if (w->size == MILL) { if (w->raw < MIX) w->short_of = 1; else deals_smelt(s, w, has * will); continue; } if (is_shop(w->size)) { if (w->cans > full) w->short_of = 4; else if (w->raw < shop_mix(w->size)) w->short_of = 1; else deals_forge(s, w, has * will); continue; } int32_t kg = (int32_t)((w->size == BIG ? 24000 : 9000) / 24 * has * will); if (kg > w->raw) kg = w->raw; if (!kg) { w->short_of = 1; continue; } if (w->cans > full) { w->short_of = 4; continue; } book(s, IMPORTS, G_MACH, 0, (double)spend(p, &p->abroad, kg * 9)); /* tins and spare parts */ w->raw -= kg; const int32_t cans = kg * 6 / 10; w->cans += cans; w->made += cans; p->canned += kg; p->tinned += cans; makes(p, cans * p->can_price - kg * (p->fish_price + 9)); }
    levels(s); market_hour(s); war_hour(s); learn(s); int64_t pay = 0; for (int k = 0; k < BOATS; k++) pay += p->boat[k].on && p->boat[k].doing ? (int64_t)(CREW * WAGE / 24) : 0; for (int k = 0; k < LORRIES; k++) pay += p->lorry[k].on ? (int64_t)(WAGE / 24) : 0; spend(p, &p->pocket, pay); for (int k = 0; k < LORRIES; k++) if (p->lorry[k].on && p->lorry[k].speed > 0) fuel(s, 90); if (s->world.trade.rail.on && !s->world.trade.rail.rise) { spend(p, &p->pocket, CREW * WAGE / 24); if (s->world.trade.rail.speed > 0) fuel(s, 700); } for (int k = 0; k < WORKS && s->world.railway.count; k++) if (rail_serves(s,k)) {
        spend(p, &p->pocket, CREW * WAGE / 24);
        if (s->world.railway.train[k].speed > 0) fuel(s,700);
    }
    power_hour(s, &power); // wages first, then fuel, then everything else
    // Cloves and visitors bring people a little money of their own. They spend it in shops: part goes abroad for what the shops sell, part comes to you as tax.
    int64_t c = (int64_t)((float)per_head(s, CLOVES) * (1 + BRIGHT * s->world.trade.power.lit)); if (c > p->abroad) c = p->abroad; p->abroad -= c; p->pocket += c; book(s, EXPORTS, BOOK_GOODS - 1, 0, (double)c); c = p->pocket * 72 / 100000; p->pocket -= c; p->abroad += c; book(s, IMPORTS, BOOK_GOODS - 1, 0, (double)c); earn(p, &p->pocket, (int64_t)((double)p->pocket * .00056 * (1 - p->hunger))); // the hungry work less
    tally_as(s, L_WAGES, L_COUNTRY, spend(p, &p->pocket, per_head(s, COST_COUNTRY) / 24)); tally_hour(s); grow_hour(s);
    // Prices: what a thing costs to make and a little more, times how scarce it is.
    // Shopkeepers go by the last two weeks, not by this morning's boat: then one landing is no crash.
    const float days = p->cans / CANS_A_DAY(people), loaves = play_wheat_days(s); p->fish_price += (78 * sqrtf(1.35f / (days + .4f)) - p->fish_price) * .003f; p->bread_price += (45 * powf(9 / (loaves + 1.5f), .3f) - p->bread_price) * .05f;
    const float sway = ((int)(dice(s, 3) % 2001) - 1000) / 1000.f; p->can_price += (320 * s->world.earth.cans * (p->boom > 0 ? p->boom_by : 1) - p->can_price) * .035f + sway * 1.6f;
    // The sea fills up again, fastest when it is half full.
    for (int k = 0; k < SHOALS; k++) { Shoal *h = &p->shoal[k]; h->fish += (int32_t)(.16f / 24 * h->fish * (1 - (float)h->fish / h->most)) + 15; if (h->fish > h->most) h->fish = h->most; }
    // Weather, and what happens far away.
    if (p->tick % DAY == 0) { p->day[0] = p->today[0]; p->day[1] = p->today[1]; p->today[0] = p->today[1] = 0; if (!p->storm && day > 6 && dice(s, 5) % 100 < 7) { p->storm = DAY; news(p, NEWS_STORM_SOON, 0); }
        if (p->boom <= 0 && day > 11 && dice(s, 6) % 100 < 12) { const int up = dice(s, 7) % 3 > 0; p->boom = 6 * DAY; p->boom_by = up ? 1.4f : .74f; news(p, up ? NEWS_BOOM : NEWS_SLUMP, 0); } }
}
static void step(State *s) {
    Play *p = &s->world.play; p->tick++; deals_tick(s); power_tick(s); boats(s); lorries(s); rail_tick(s); ship(s);
    for (int k = 0; k < WORKS; k++) { Works *w = &p->works[k]; if (w->on && w->rise > 0 && !--w->rise) { news(p, NEWS_BUILT, k); } }
    if (p->storm > 0) { if (!--p->storm) { p->storm = -DAY; news(p, NEWS_STORM, 0); } } else if (p->storm < 0 && !++p->storm) news(p, NEWS_CALM, 0);
    if (p->boom > 0) p->boom--; if (p->ship.crane > 1 && p->tick % 120 == 0 && --p->ship.crane == 1) news(p, NEWS_CRANE, 0); if (p->tick % HOUR == 0) hour(s);
}

// ---- what you order ----
static void opened(State *s, float m, int64_t c) { // the road in the next free place is paid for and built. Where it gave a building its way out, the first truck waits at the port for it, and takes fish along
    Play *p = &s->world.play; uint8_t had[WORKS]; for (int k = 0; k < WORKS; k++) had[k] = p->works[k].linked; pay_road(p, c); p->laid[p->nlaid++] = (uint8_t)(100 + p->nroad); float port[WORKS], len[WORKS]; for (int k = 0; k < WORKS; k++) port[k] = s->loop[k].port, len[k] = s->loop[k].len;
    lay_road(s, (int)p->nroad++); lay_loops(s); grow_follow(s, port, len); lay_cables(s); news(p, NEWS_ROAD, (int64_t)m);
    for (int k = 0; k < WORKS; k++) if (!had[k] && p->works[k].linked && p->works[k].size <= BIG) for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->lorry[i].works == k) { Lorry *l = &p->lorry[i]; const int32_t over = p->raw; l->doing = AT_PORT; l->spare = 0; l->at = s->loop[k].port; l->wait = 90; l->space = over < 0 ? 0 : over < LOAD ? over : LOAD; p->works[k].coming += l->space; break; }
}
static void unlaid(State *s, uint32_t at) { // out of the list of what was built, and everything that came after it moves up
    Play *p = &s->world.play; Power *w = &s->world.trade.power; Rail *r = &s->world.trade.rail; Food *f = &s->world.food; uint32_t done = at; // how many things were built before it
    for (int k = 0; k < PLANTS; k++) if (w->plant[k].on) { if (w->plant[k].after <= at) done++; else w->plant[k].after--; } if (r->on) { if (r->after <= done) done++; else r->after--; } for (int i = 0; i < HOMES; i++) if (f->after[i] > done) f->after[i]--;
    if (at < p->nlaid) { memmove(&p->laid[at], &p->laid[at + 1], p->nlaid - at - 1); p->nlaid--; }
}
static float level_of(const State *s, float x, float z, float turn) { // how high a yard lies: the middle of the ground under it
    float y = 0; int n = 0; for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { const float c = cosf(turn), q = sinf(turn), lx = i * 11.f, lz = j * 8.5f; y += ground_at(s, x + lx * c - lz * q, z + lx * q + lz * c); n++; } return fmaxf(y / n, 1.9f);
}
static int64_t dropped(State *s, uint32_t n) { // a road goes: all the money comes back, and the land lies as if it had never been there
    Play *p = &s->world.play; if (n >= p->nroad) return -1; for (int k = 0; k < ZONES; k++) if (p->zone[k].on && p->zone[k].road == n) return -1; const int64_t c = (int64_t)(lay_long(&p->road[n]) * COST_ROAD), a = c / 2 < p->pocket ? c / 2 : p->pocket; p->pocket -= a; p->abroad -= c - a; p->cash += c; book(s, IMPORTS, G_MACH, 0, -(double)(c - a)); tally(s, L_BACK, c);
    uint32_t at = 0; while (at < p->nlaid && p->laid[at] != 100 + n) at++; unlaid(s, at); for (uint32_t i = 0; i < p->nlaid; i++) if (p->laid[i] != CRANE_LAID && p->laid[i] > 100 + n) p->laid[i]--; for (int k = 0; k < ZONES; k++) if (p->zone[k].on && p->zone[k].road > n) p->zone[k].road--;
    memmove(&p->road[n], &p->road[n + 1], (p->nroad - n - 1) * sizeof p->road[0]); p->nroad--; memset(&p->road[p->nroad], 0, (ROADS - p->nroad) * sizeof p->road[0]);
    return c;
}
void play_unroad(State *s, uint32_t n) { // with all that goes on from it
    Play *p = &s->world.play;    float port[WORKS], len[WORKS]; uint8_t had[WORKS]; for (int k = 0; k < WORKS; k++) port[k] = s->loop[k].port, len[k] = s->loop[k].len, had[k] = p->works[k].linked; int64_t c = 0, one; while (n < p->nroad) { const int tail = lay_tail(p, (int)n); if ((one = dropped(s, n)) < 0) break; c += one; if (tail < 0) break; n = (uint32_t)(tail > (int)n ? tail - 1 : tail); } if (!c) return; game_wake(s); grow_follow(s, port, len);
    for (int i = 0; i < LORRIES; i++) { Lorry *l = &p->lorry[i]; Works *v = &p->works[l->works]; if (!l->on || !had[l->works] || s->loop[l->works].n) continue; v->cans += l->cans; v->raw += l->raw; v->coming -= l->raw + l->space; if (v->coming < 0) v->coming = 0; l->cans = l->raw = l->space = 0; l->doing = AT_WORKS; l->at = l->speed = 0; l->wait = 0; l->spare = 240; } // no way left: the trucks are home, with what they had on board
    news(p, NEWS_UNROAD, c);
}
int64_t play_move_cost(const State *s, int k) { return new_cost(s, k) / 10; }
int play_move_why(const State *s, int k, float x, float z, float *turn) { // can this building stand there instead? It keeps clear of its old yard, as that is still in use until it goes
    const Works *w = &s->world.play.works[k]; if (!w->on || w->rise || s->world.raid.hurt[k] > 0 || war_taken(s, w->x, w->z) || war_taken(s, x, z)) return SITE_TAKEN; if ((w->size == FARM || on_foot(w->size)) && zone_at(&s->world.play, x, z, NULL)) return SITE_TAKEN; return lay_site(s, x, z, turn);
}
static void moved(State *s, const Order *o) { // a building goes somewhere else, with all that lies in it. The old land lies as if it had never been there
    Play *p = &s->world.play; const int k = (int)o->who; float turn; if (o->who >= WORKS || play_move_why(s, k, o->x, o->z, &turn) != SITE_OK || !afford(p, play_move_cost(s, k))) return; uint32_t at = 0; while (at < p->nlaid && p->laid[at] != k) at++; if (at == p->nlaid) return;
    play_pay(p, play_move_cost(s, k)); Works *w = &p->works[k]; float port[WORKS], len[WORKS]; for (int i = 0; i < WORKS; i++) port[i] = s->loop[i].port, len[i] = s->loop[i].len;
    w->y = level_of(s, o->x, o->z, turn); w->x = o->x; w->z = o->z; w->turn = turn; w->rise = 4 * 120; unlaid(s, at); p->laid[p->nlaid++] = (uint8_t)k; s->world.trade.rail_link[k] = 0;
    for (uint32_t i = 0; i < p->nroad; i++) if (p->road[i].works == k) p->road[i].works = WORKS; Railway *net = &s->world.railway; for (uint32_t i = 0; i < net->count; i++) { Road *r = &net->line[i]; if (r->works == k) r->works = FREE_END; if (r->joined == k) r->joined = FREE_END; } net->revision++; // roads and track stay: they end where they end
    for (int i = 0; i < LORRIES; i++) { Lorry *l = &p->lorry[i]; if (!l->on || l->works != k) continue; w->cans += l->cans; w->raw += l->raw; w->coming -= l->raw + l->space; l->cans = l->raw = l->space = 0; l->doing = AT_WORKS; l->at = l->speed = 0; l->wait = 0; l->spare = 240; } if (w->coming < 0) w->coming = 0; // its trucks come along
    game_wake(s); grow_follow(s, port, len); if (net->count) rail_home(s);
    int any = on_foot(w->size); for (int i = 0; i < LORRIES; i++) any |= p->lorry[i].on && p->lorry[i].works == k; if (!any) lorry(p, k);
}
static void obey(State *s, const Order *o) {
    Play *p = &s->world.play; float turn, m; if (market_order(s, o) || deals_order(s, o) || power_order(s, o)) return;
    switch (o->what) {
    case DO_SPEED: p->speed = o->who > 4 ? 4 : o->who; break;
    case DO_SEND: if (p->boat[0].on && p->boat[0].doing == IDLE) p->boat[0].doing = READY, p->boat[0].wait = 0; break;
    case DO_SEEN: s->world.trade.seen = p->tick; break; // the page with orders came up by itself
    case DO_LOOKED: p->fresh &= ~o->who; break; // you have seen these new cards
    case DO_ZONE: { int k = 0; while (k < ZONES && p->zone[k].on) k++; if (k == ZONES || p->nroad >= ROADS || s->town.nway >= WAYS) return; Zone z; Road *r = &p->road[p->nroad]; if (lay_street_of(s, o, &z, r, &m) != SITE_OK) { r->n = 0; return; } const int64_t c = (int64_t)(m * COST_STREET); if (!afford(p, c)) { r->n = 0; return; } pay_road(p, c);
        z.road = (uint8_t)p->nroad; p->zone[k] = z; p->laid[p->nlaid++] = (uint8_t)(100 + p->nroad); lay_road(s, (int)p->nroad++); lay_zone(s, z.road); lay_loops(s); lay_cables(s); news(p, NEWS_ZONE, zone_free(p, k, NULL)); break; }
    case DO_RAIL_LINK: {
        if (o->who >= WORKS) return;
        const int k = (int)o->who, i = rail_nearest(s, k);
        if (i < 0 || s->world.trade.rail_link[k] || rail_serves(s, k)) return;
        s->world.trade.rail_link[k] = (uint16_t)(i + 1);
        p->works[k].linked = 1;
        lay_branch(s, k);
        break;
    }
    case DO_RAIL: { if (s->world.railway.count) return; static Rail r; float turn; if (lay_station(s, o->x, o->z, &turn) != SITE_OK || lay_track(s, o->x, o->z, turn, &r, &m) != SITE_OK) return; const int64_t c = COST_STATION + (int64_t)(m * COST_TRACK); if (!afford(p, c)) return; pay_road(p, c); r.on = 1; r.rise = RAIL_RISE; r.after = (uint8_t)(p->nlaid + (uint32_t)power_plants(s)); s->world.trade.rail = r; lay_rail(s, 1); lay_loops(s); lay_cables(s); s->world.trade.rail.at = fmaxf(s->track.len - TRAIN_LONG - 2, 2); break; }
    case DO_SHORT: afford(p, o->who); break; // you clicked something you can't pay: say how much is missing
    case DO_CRANE: if (p->ship.crane || !afford(p, COST_CRANE)) return; ship_in(p, COST_CRANE); p->ship.crane = 9; if (p->nlaid < sizeof p->laid) p->laid[p->nlaid++] = CRANE_LAID; lay_crane(s); break;
    case DO_BOAT: for (int k = 0; k < BOATS; k++) if (!p->boat[k].on) { const int64_t cost = play_boat_cost(s); if (!afford(p, cost)) return; ship_in(p, cost); Boat *b = &p->boat[k]; *b = (Boat){.on = 1, .doing = HOMEWARD, .fresh = 1}; news(p, NEWS_BOAT, k + 1); quay_at(s, BERTH[k] * 1.6f, -420, &b->x, &b->z); b->turn = atan2f(-s->town.port.oz, -s->town.port.ox); b->speed = 14; return; } news(p, NEWS_FULL, 0); break; // it comes in from the sea
    case DO_CANNERY: case DO_MILL: case DO_FARM: case DO_KILN: case DO_SCHOOL: case DO_FORGE: case DO_SHELLS: case DO_BASE: { const int base = o->what == DO_BASE, farm = o->what == DO_FARM, kiln = o->what == DO_KILN, mill = o->what == DO_MILL, school = o->what == DO_SCHOOL, forge = o->what == DO_FORGE, shells = o->what == DO_SHELLS; const int64_t cost = base ? COST_BASE : shells ? COST_SHELLS : school ? COST_SCHOOL : forge ? COST_FORGE : farm ? COST_FARM : kiln ? COST_KILN : mill ? COST_MILL : COST_CANNERY; const int zone = zone_at(p, o->x, o->z, NULL); int k = 0; while (k < WORKS && p->works[k].on) k++; if (k == WORKS || (farm && play_farm(p) >= 0) || (kiln && play_kiln(p) >= 0) || (base && play_has(p, BASE)) || ((farm || school || base) && zone) || s->world.food.skill < play_skill_for(shells ? SHELLS : forge ? FORGE : mill ? MILL : kiln ? KILN : 0) || lay_site(s, o->x, o->z, &turn) != SITE_OK || !afford(p, cost)) return; play_pay(p, cost); // half goes to the builders
        Works *w = &p->works[k]; *w = (Works){.on = 1, .size = base ? BASE : shells ? SHELLS : school ? SCHOOL : forge ? FORGE : farm ? FARM : kiln ? KILN : mill ? MILL : SMALL, .x = o->x, .z = o->z, .turn = turn, .rise = 8 * 120}; w->y = level_of(s, o->x, o->z, turn);
        p->laid[p->nlaid++] = (uint8_t)k; lay_works(s, k); if (zone) lay_loops(s); lay_cables(s); if (school || base) p->works[k].linked = 1; else lorry(p, k); if (base) war_wake(s); break; }
    case DO_MOVE: moved(s, o); break;
    case DO_ROAD: { if (p->nroad >= ROADS || s->town.nway >= WAYS) return; Road *r = &p->road[p->nroad]; if (lay_find(s, o, r, &m) != SITE_OK) { r->n = 0; return; } const int64_t c = (int64_t)(m * COST_ROAD); if (!afford(p, c)) { r->n = 0; return; } if (o->who < WORKS) for (uint32_t i = 0; i < p->nroad; i++) if (p->road[i].works == o->who) p->road[i].joined |= ROAD_JOINED; // a road that went on from here is no loose end any more
        opened(s, m, c); break; }
    case DO_UNTRACK: {
        Railway *net = &s->world.railway;
        if (o->who >= net->count + !!s->world.trade.rail.on) return;
        track_import(s);
        if (o->who >= net->count) return;
        const uint32_t j = o->who;
        const int64_t refund = net->paid[j], local = p->pocket < refund/2 ? p->pocket : refund/2;
        p->cash += refund; p->pocket -= local; p->abroad -= refund-local;
        book(s, IMPORTS, G_MACH, 0, -(double)(refund-local)); tally(s,L_BACK,refund);
        net->count--; net->revision++;
        memmove(net->line+j,net->line+j+1,(net->count-j)*sizeof(Road));
        memmove(net->paid+j,net->paid+j+1,(net->count-j)*sizeof(int64_t));
        game_wake(s);
        rail_home(s);
        for (int k = 0; k < WORKS; k++) if (p->works[k].linked && s->rails.gate[k] < 0 && s->loop[k].n) {
            int any = 0;
            for (int i = 0; i < LORRIES; i++) any |= p->lorry[i].on && p->lorry[i].works == k;
            if (!any) lorry(p,k);
        }
        break;
    }
    case DO_TRACK: case DO_DRAW: {
        const int track = o->what == DO_TRACK;
        Railway *net = &s->world.railway;
        if (track ? net->count >= SECTIONS : p->nroad >= ROADS || s->town.nway >= WAYS) return;
        Road *r = track ? &net->hand : &p->road[p->nroad]; const uint32_t at = o->who & 0xffff, n = o->who >> 16 & 0xff; if (!at) r->n = 0; if (r->n != at || n > 4 || at + n > ROADP / 2) return; // the line you drew comes in pieces of four points
        const float q[4] = {o->x, o->z, o->u, o->v}; for (uint32_t i = 0; i < n; i++) { const uint32_t v = q[i] >= 0 && q[i] < 16777216 ? (uint32_t)q[i] : 0; r->x[at + i] = (float)(v >> 12) - 2048; r->z[at + i] = (float)(v & 4095) - 2048; } r->n = (uint16_t)(at + n); if (!(o->who >> 31)) return;
        static Road made; static uint8_t bad[ROADP]; uint8_t ends[2]; if (track) {
            net->revision++;
            const int why = track_draw(s,r,&made,&m,bad,ends);
            r->n = 0;
            if (why != SITE_OK || !afford(p,(int64_t)(m*COST_TRACK))) return;
            const int fresh = s->world.trade.rail.on;
            track_import(s);
            net->paid[net->count] = (int64_t)(m*COST_TRACK);
            pay_road(p,net->paid[net->count]);
            net->line[net->count++] = made;
            if (!fresh) s->world.earth.rounded = 1;
            if (fresh) game_wake(s); else lay_bed(s,(int)net->count-1), track_routes(s);
            return;
        }
        if (lay_draw(s, r, &made, &m, bad, ends) != SITE_OK) { r->n = 0; return; } const int64_t c = (int64_t)(m * COST_ROAD); if (!afford(p, c)) { r->n = 0; return; } *r = made; opened(s, m, c); break; }
    case DO_LEVEL: { const int e = (int)o->who, n = play_levels_can(s, e, o->x > 1 ? (int)o->x : 1); if (!n) return; play_pay(p, play_levels_cost(s, e, n)); uint8_t *lift = lift_of(s, e); *ahead_of(s, e) += (uint8_t)n; if (!*lift) --*ahead_of(s, e), *lift = (uint8_t)(LEVEL_HOURS * play_level(s, e)); break; } // x: how many levels. All paid now, built one after the other
    case DO_BIGGER: if (o->who < WORKS && p->works[o->who].on && p->works[o->who].size == SMALL && !p->works[o->who].rise && afford(p, COST_BIGGER)) { play_pay(p, COST_BIGGER); p->works[o->who].size = BIG; p->works[o->who].rise = 8 * 120; } break;
    }
}
void play_tick(State *s, const Order *o) { Play *p = &s->world.play; if (!p->made) return; if (o->what && !war_obey(s, o)) obey(s, o); for (uint32_t i = 0; i < p->speed && i < 4; i++) step(s); }

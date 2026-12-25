// The country, one step at a time: 120 steps a second, more when time runs faster. Nothing here knows about pictures.
// Every kilogram is in one place and every cent belongs to someone. A price only moves for a reason you can see.
#include "game.h"
#include "noise.h"
#include <string.h>

static const float BERTH[BOATS] = {34, -30, 45, -41, 56, -52}; // metres along the quay: the ship lies between them
static const float WAGE = 1400;                               // cents a day, for everyone who works for you
enum { CREW = 10, HANDS = 80, MORE_HANDS = 170, STORE_HANDS = 8, MILL_HANDS = 100, FARM_HANDS = 30, WAY_IN = SHIP_IN, DERRICK = 260, CRANE = 90, BOX = 2000 }; // ticks for one box: by hand on a rope, or with a crane

static uint32_t dice(const State *s, uint32_t what) { return hash2((int)(s->world.play.tick / HOUR), (int)what, s->world.seed * 31 + 7); }
static void news(Play *p, uint32_t what, int64_t how) { p->news = what; p->news_what = how; p->news_at = p->tick; p->news_n++; }
static int64_t earn(Play *p, int64_t *from, int64_t c) { if (c > *from) c = *from; *from -= c; p->cash += c; p->today[0] += c; return c; }
static int64_t spend(Play *p, int64_t *to, int64_t c) { if (c > p->cash) c = p->cash; if (c < 0) c = 0; p->cash -= c; *to += c; p->today[1] += c; return c; }
static int afford(Play *p, int64_t c) { if (p->cash >= c) return 1; news(p, NEWS_POOR, c - p->cash); return 0; }
static void pop(State *s, float x, float y, float z, int64_t c) { s->pops[s->npop++ % 8] = (Pop){x, y, z, c, s->world.play.tick}; }
// GDP: what the whole country makes in a year. Fish count for what they fetch, cans for what they are worth more than the fish and tin inside.
enum { MAKES_DAYS = 5 };
static void makes(Play *p, double cents) { p->makes += (float)(cents / MAKES_DAYS); }
void play_makes(Play *p, double cents) { makes(p, cents); }
int64_t play_earn(Play *p, int64_t c) { return earn(p, &p->abroad, c); }
int64_t play_spend(Play *p, int64_t c) { return spend(p, &p->abroad, c); }
int play_afford(Play *p, int64_t c) { return afford(p, c); }
void play_pay(Play *p, int64_t c) { const int64_t was = p->today[1]; spend(p, &p->pocket, c / 2); spend(p, &p->abroad, c - c / 2); p->today[1] = was; } // what you build is no daily cost: the treasury tells how the country itself is doing
static void ship_in(Play *p, int64_t c) { const int64_t was = p->today[1]; spend(p, &p->abroad, c); p->today[1] = was; } // the same for what comes ready-made from abroad
float play_gdp(const State *s) { // dollars a year for each person
    const Play *p = &s->world.play; const float people = (float)s->town.homes; if (people < 1) return 0;
    return (24.f * CLOVES + people * PEOPLE_EAT / 3 * (float)p->fish_price + COST_COUNTRY + fmaxf(p->makes, 0)) * 3.65f / people; // the people's own work, the schools and nurses, and yours
}
float play_gdp_first(const State *s) { const float people = (float)s->town.homes; return people < 1 ? 0 : (24.f * CLOVES + people * PEOPLE_EAT / 3 * 78 + COST_COUNTRY) * 3.65f / people; } // before you came
void play_news(Play *p, int what, int64_t much) { news(p, (uint32_t)what, much); }
int play_ship_wants(const Play *p) { return p->sold ? 3000 : 1000; } // kilos of cans that a ship comes for. The first one is not so picky
int play_box_time(const Play *p) { return p->ship.crane == 1 ? CRANE : DERRICK; }
int play_aim(const State *s) { // the next step, read off what you have. Nothing to keep, so it can't go wrong
    const Play *p = &s->world.play; int on = 0, loose = 0, big = 0, boats = 0, store = 0, all = 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on) { const Works *w = &p->works[k]; all++; on += w->size <= BIG; store += w->size == STORE; loose += !w->linked; big += w->size == BIG; } for (int k = 0; k < BOATS; k++) boats += p->boat[k].on;
    Supply u; power_supply(s, &u); int lack, a, b; const int k = power_first(s, &u, &lack); if (k >= 0 && (p->works[k].size == STORE || p->works[k].size == FARM) && (lack != LACK_LINE || power_link(s, &u, k, &a, &b) * COST_WIRE > 800000)) lack = LACK_NONE; // those two go on by hand, so a dear line is up to you
    if (!on && !all) return AIM_FISHERY; if (lack == LACK_PLANT) return AIM_POWER; if (lack == LACK_LINE) return AIM_LINE; if (loose) return AIM_ROAD; if (lack == LACK_MORE) return AIM_MORE;
    if (!on) return AIM_FISHERY; if (!store && all < WORKS && !p->sold && p->cash >= COST_STORE + 200000) return AIM_STORE; /* something to do while the first cans are made */ if (!p->tinned) return AIM_CANS; if (!p->sold) return AIM_SHIP; if (!store && all < WORKS) return AIM_STORE; if (boats < 2) return AIM_BOAT; /* one boat keeps a fishery busy for half a day */ if (play_farm(p) < 0 && all < WORKS) return AIM_FARM;
    return !big ? AIM_BIGGER : !p->ship.crane ? AIM_CRANE : p->sold < SELL_AIM ? AIM_SELL : AIMS;
}
int play_room(const Works *w) { return w->size == FARM ? 0 : (int)(w->size == MILL ? MILL_ROOM : w->size == STORE ? (w->short_of == 5 ? STORE_ROOM * BY_HAND : STORE_ROOM) : w->size == BIG ? 40000 : 16000) - w->raw - w->coming; } // how much more fish it can take in
static int hands(const Works *w) { return w->size == FARM ? FARM_HANDS : w->size == MILL ? MILL_HANDS : w->size == STORE ? STORE_HANDS : w->size == BIG ? MORE_HANDS : HANDS; }
int play_hands(const Play *p) { int n = 0; for (int i = 0; i < BOATS; i++) n += p->boat[i].on * CREW; for (int i = 0; i < WORKS; i++) n += p->works[i].on && !p->works[i].rise ? hands(&p->works[i]) : 0; for (int i = 0; i < LORRIES; i++) n += p->lorry[i].on; return n; }
float play_wheat_days(const State *s) { return s->world.play.wheat * 1.3f / (s->town.homes * PEOPLE_EAT * .667f * .4f); }

int play_farm(const Play *p) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == FARM) return k; return -1; }
int play_store(const Play *p) { for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size == STORE) return k; return -1; }
float play_live(const State *s, int v) { const Pt q = s->town.village[v]; return q.x || q.z ? s->town.homes * VILLAGE_PART : 0; } // how many people live in a village
static float in_town(const State *s) { float n = (float)s->town.homes; for (int v = 0; v < VILLAGES; v++) n -= play_live(s, v); return n; }
int play_fed(const State *s, int *all) { int n = 0; *all = 0; for (int v = 0; v < VILLAGES; v++) if (play_live(s, v) > 0) { (*all)++; n += s->world.food.stock[v] > 0; } return n; } // villages with fish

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
    Play *p = &s->world.play; memset(p, 0, sizeof *p); p->made = 1; p->speed = 1; p->cash = CASH_FIRST; p->pocket = 6000000; p->abroad = 100000000000; p->wheat = 11000; p->fish_price = 78; p->bread_price = 45; p->can_price = 320; find_shoals(s);
    // Something runs already when you arrive: a boat full of fish comes in, some fish lies on the ice, and a ship waits at the quay for the first thing you make.
    Boat *b = &p->boat[0]; b->on = 1; b->doing = HOMEWARD; b->fish = HOLD; p->raw = 5000; p->landed = b->fish + p->raw; p->hunger = .1f; berth(s, 0, -190, &b->x, &b->z); const Yard *y = &s->town.port; b->turn = atan2f(-y->oz, -y->ox); b->speed = 16; p->ship = (Ship){.doing = AT_QUAY, .t = 10 * 120};
}
void play_ready(State *s) { // after loading or making a world
    Play *p = &s->world.play; if (s->world.kind != LAND_ZANZIBAR || s->town.port.half <= 0) { p->made = 0; return; } if (!p->made) begin(s); power_ready(s); if (p->boat[0].on && p->boat[0].doing == IDLE) p->boat[0].doing = READY; /* it used to wait for your word */ lay_wake(s); live_ready(s); s->nbuilt = 0; memset(s->pops, 0, sizeof s->pops);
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
    Play *p = &s->world.play; const Yard *y = &s->town.port; const float in = atan2f(-y->oz, -y->ox); const int rough = p->storm < 0;
    for (int k = 0; k < BOATS; k++) { Boat *b = &p->boat[k]; if (!b->on) continue; Shoal *h = &p->shoal[b->shoal]; float x, z; const float back = -((b->x - y->x) * -y->ox + (b->z - y->z) * -y->oz) * 1; // metres from the quay, over the water
        switch (b->doing) {
        case IDLE: break;
        case READY: if (b->wait > 0) { b->wait--; break; } if (rough || p->raw > 34000) break; spend(p, &p->abroad, 35000); makes(p, -35000); b->shoal = (uint8_t)pick_shoal(p, b); b->doing = LEAVING; b->speed = 0; break; // fuel for one trip
        case LEAVING: b->speed += clampf(-5.5f - b->speed, -3.f / 120, 3.f / 120); b->x += cosf(b->turn) * b->speed / 120; b->z += sinf(b->turn) * b->speed / 120; if (back > 27) b->doing = SAILING; break;
        case SAILING: steer(s, b, h->x, h->z, 21, .9f); if (hyp(h->x - b->x, h->z - b->z) < 34) { b->doing = FISHING; b->wait = 0; } if (rough) b->doing = HOMEWARD; break;
        case FISHING: { const float a = atan2f(b->z - h->z, b->x - h->x) + .7f; steer(s, b, h->x + cosf(a) * 26, h->z + sinf(a) * 26, 6.5f, .7f); if (++b->wait % 12 == 0) { int32_t kg = (int32_t)(44.f * (float)h->fish / 150000 + .5f); if (kg > HOLD - b->fish) kg = HOLD - b->fish; if (kg > h->fish) kg = h->fish; h->fish -= kg; b->fish += kg; p->landed += kg; } // counted when it leaves the sea
            if (b->fish >= HOLD || b->wait > 45 * 120 || rough) { b->doing = HOMEWARD; if (b->fish < HOLD / 2 && !rough) news(p, NEWS_THIN, b->fish); } break; }
        case HOMEWARD: berth(s, k, -46, &x, &z); steer(s, b, x, z, fminf(21, 5 + hyp(x - b->x, z - b->z) * .22f), 1.0f); if (hyp(x - b->x, z - b->z) < 9) b->doing = DOCKING; break;
        case DOCKING: { const float left = back - 7.6f; berth(s, k, -fmaxf(back - 9, 7), &x, &z); const float want = fmaxf(fminf(left * .42f, 9), .6f), to = atan2f(z - b->z, x - b->x), d = round_((left > 5 ? to : in) - b->turn); b->turn = round_(b->turn + clampf(d * .03f, -.011f, .011f)); b->speed += clampf(want - b->speed, -6.f / 120, 3.f / 120); b->x += cosf(b->turn) * b->speed / 120; b->z += sinf(b->turn) * b->speed / 120; berth(s, k, -back, &x, &z); b->x += (x - b->x) * .012f; b->z += (z - b->z) * .012f;
            if (left < .15f) { b->fresh = 0; b->doing = UNLOADING; b->speed = 0; b->wait = 0; } break; }
        case UNLOADING: { b->turn = round_(b->turn + clampf(round_(in - b->turn), -.004f, .004f)); if (++b->wait % 12) break; const int32_t kg = b->fish < 200 ? b->fish : 200; b->fish -= kg; p->raw += kg; makes(p, kg * p->fish_price); if (b->wait == 12 && kg && !p->eaten) news(p, NEWS_LANDED, b->fish + kg); if (!b->fish) { b->doing = READY; b->wait = 120; } break; }
        } }
}

// ---- lorries ----
static int32_t keeps(const State *s) { return (int32_t)(FISH_A_DAY(in_town(s)) * KEEP_DAYS); } // the people eat first: this much fish stays at the harbour
static void lorry(Play *p, int works) { int n = 0; for (int i = 0; i < LORRIES; i++) n += p->lorry[i].on && p->lorry[i].works == works; if (n < 6) for (int i = 0; i < LORRIES; i++) if (!p->lorry[i].on) { p->lorry[i] = (Lorry){.on = 1, .works = (uint8_t)works, .spare = 240}; return; } }
int32_t play_cans(const State *s) { // kilos of cans a day: what the boats bring less what the people eat, and never more than the factories can take
    const Play *p = &s->world.play; float fish = -FISH_A_DAY(in_town(s)), most = 0; for (int k = 0; k < BOATS; k++) fish += p->boat[k].on ? BOAT_A_DAY : 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].linked && p->works[k].size <= BIG) most += p->works[k].size == BIG ? 24000 : 9000; for (int v = 0; v < VILLAGES; v++) if (play_store(p) >= 0) fish -= FISH_A_DAY(play_live(s, v)); return (int32_t)(fmaxf(fminf(fish, most), 0) * .6f);
}
static void more_lorries(State *s) { // nobody buys them: one more comes when all are on the road and a full load still waits
    Play *p = &s->world.play; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (!w->on || !w->linked || w->rise || p->strike) continue; int idle = 0, n = 0; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->lorry[i].works == k) n++, idle |= p->lorry[i].doing == AT_WORKS; const int hungry = n < 3 && w->size <= BIG && w->raw < 1000; if (!idle && ((w->size == MILL ? deals_mix(s) - w->coming > LOAD : p->raw - keeps(s) > (hungry ? 3000 : LOAD) && play_room(w) > LOAD / 2) || w->cans > (w->size == FARM ? FARM_DAY / 2 : LOAD))) lorry(p, k); }
}
static void harvest(State *s, int32_t kg) { // wheat from your farm: first what you promised, unless the bread runs out, then ten days of bread, and the rest waits on the quay for an order
    Play *p = &s->world.play; Trade *t = &s->world.trade; Food *f = &s->world.food; int32_t out = play_wheat_days(s) < 3 ? 0 : deals_missing(s, G_WHEAT); if (out > kg) out = kg; if (play_wheat_days(s) >= 10) out = kg;
    t->stock[G_WHEAT] += out; f->quay += out; kg -= out; p->wheat += kg; f->own += kg; f->bread += kg; makes(p, (double)kg * WHEAT_COST);
}
static void lorries(State *s) {
    Play *p = &s->world.play; const int32_t keep = keeps(s); const int store = play_store(p), first = store >= 0 && p->works[store].linked && !p->works[store].rise && play_room(&p->works[store]) > 0 ? play_room(&p->works[store]) : 0; int32_t promised = 0; // first: what the warehouse still wants. Fisheries get only what is over
    for (int i = 0; i < LORRIES; i++) if (p->works[p->lorry[i].works].size != MILL) promised += p->lorry[i].space;
    for (int i = 0; i < LORRIES; i++) { Lorry *l = &p->lorry[i]; if (!l->on) continue; Works *w = &p->works[l->works]; const Loop *o = &s->loop[l->works]; if (!w->linked || !o->n) continue;
        // How far to the lorry in front, on the same round.
        float gap = 1e9f; for (int q = 0; q < LORRIES; q++) { const Lorry *f = &p->lorry[q]; if (q == i || !f->on || f->works != l->works || (f->doing == AT_WORKS && f->spare >= 200)) continue; float d = f->at - l->at; if (d <= 0) d += o->len; gap = fminf(gap, d); }
        if (l->doing == AT_WORKS) { if (l->wait > 0) { l->wait--; continue; } if (p->strike || w->rise) { if (l->spare < 240) l->spare++; continue; }
            if (l->raw) { w->raw += l->raw; w->coming -= l->raw; l->raw = 0; }
            const int mill = w->size == MILL; int32_t fish = mill ? deals_mix(s) - w->coming : p->raw - keep - promised - (w->size == STORE ? 0 : first); const int32_t room = play_room(w); if (fish > room) fish = room; if (fish > LOAD) fish = LOAD; if (fish < 0) fish = 0; const int32_t cans = w->cans > LOAD ? LOAD : w->cans;
            const int early = !p->sold && w->size <= BIG && w->raw > 0 && cans < 900; /* the first load ever is worth waiting for */ const int go = (!early && fish >= (w->size == STORE || mill ? 900 : 2500)) || cans >= (w->size == FARM ? 1500 : p->sold ? 2500 : 900) || (cans >= 200 && !w->raw && (!w->coming || !p->sold) && w->size != FARM); int busy = 0; for (int q = 0; q < LORRIES; q++) { const Lorry *f = &p->lorry[q]; busy |= q != i && f->on && f->works == l->works && ((f->doing == AT_WORKS && f->spare < 200) || (f->doing == TO_WORKS && f->at > o->len - 26) || (f->doing == TO_PORT && f->at < 9)); }
            if (l->spare && go && !busy) { l->spare = (uint8_t)(l->spare > 2 ? l->spare - 2 : 0); if (l->spare) continue; } // out of its parking place, to the door
            if (!go || (l->spare && busy)) { if (l->spare < 240) l->spare += 2; continue; }
            w->cans -= cans; l->cans = cans; l->space = fish; w->coming += fish; if (!mill) promised += fish; l->doing = TO_PORT; l->at = 0; l->speed = 0; l->wait = 90; continue; }
        if (l->wait > 0) { l->wait--; continue; }
        if (l->doing == AT_PORT && w->size == MILL) { const int32_t kg = l->cans; l->cans = 0; deals_steel(s, kg); l->raw = deals_load(s, l->space); w->coming -= l->space - l->raw; l->space = 0; l->doing = TO_WORKS; continue; }
        if (l->doing == AT_PORT && w->size == FARM) { harvest(s, l->cans); l->cans = 0; l->space = 0; l->doing = TO_WORKS; continue; }
        if (l->doing == AT_PORT) { p->cans += l->cans; l->cans = 0; int32_t kg = l->space < p->raw ? l->space : p->raw; p->raw -= kg; w->coming -= l->space - kg; promised -= l->space; l->raw = kg; l->space = 0; l->doing = TO_WORKS; continue; }
        const float stop = (l->doing == TO_PORT ? o->port : o->len) - l->at, room = fminf(stop, gap - 9.5f), v = fminf(o->v[(int)clampf(l->at / 2, 0, (float)o->n - 1)], sqrtf(2 * 4 * fmaxf(room, 0))); l->speed += clampf(v - l->speed, -6.f / 120, 3.5f / 120); if (l->speed < 0) l->speed = 0; if (l->speed < .3f && room > .4f) l->speed = .3f; l->at += l->speed / 120;
        if (stop < .35f) { l->speed = 0; if (l->doing == TO_PORT) { l->doing = AT_PORT; l->wait = 300; } else { l->doing = AT_WORKS; l->at = 0; l->spare = 0; l->wait = l->raw ? 260 : 30; } } }
}

// ---- vans: from the warehouse to the villages ----
static int in_front(const State *s, int me, float x, float z, float *speed) { // another van close ahead on the same side of the road
    const Food *f = &s->world.food; const Loop *o = &s->round[me]; const int i = (int)clampf(f->van[me].at / 2, 0, (float)o->n - 2); const float dx = (o->x[i + 1] - o->x[i]) / 2, dz = (o->z[i + 1] - o->z[i]) / 2;
    for (int v = 0; v < VILLAGES; v++) { const Van *q = &f->van[v]; const Loop *r = &s->round[v]; if (v == me || q->doing == AT_STORE || !r->n) continue; const int k = (int)clampf(q->at / 2, 0, (float)r->n - 2); const float ax = r->x[k] - x, az = r->z[k] - z, d = ax * dx + az * dz; if (d > .5f && d < 12 && fabsf(ax * dz - az * dx) < 1.6f && (r->x[k + 1] - r->x[k]) * dx + (r->z[k + 1] - r->z[k]) * dz > 1) { *speed = q->speed; return 1; } }
    return 0;
}
static void vans(State *s) {
    Play *p = &s->world.play; Food *f = &s->world.food; const int k = play_store(p); if (k < 0 || !p->works[k].linked || p->works[k].rise) return; Works *w = &p->works[k];
    int order[VILLAGES]; for (int v = 0; v < VILLAGES; v++) { int i = v; while (i && s->round[order[i - 1]].len > s->round[v].len) { order[i] = order[i - 1]; i--; } order[i] = v; } // the nearest village first: it eats soonest
    for (int n_ = 0; n_ < VILLAGES; n_++) { const int v = order[n_]; Van *a = &f->van[v]; const Loop *o = &s->round[v]; if (!o->n) continue; if (a->wait > 0) { a->wait--; continue; }
        if (a->doing == AT_STORE) { const float eat = FISH_A_DAY(play_live(s, v)), days = o->len / 13 / (DAY / 120); const int32_t load = (int32_t)(eat * (days + 5)); if (p->strike || f->stock[v] > eat * (days * .6f + 1.5f) || w->raw < load) continue; // it goes in time to arrive before the last fish is eaten
            int busy = 0; for (int i = 0; i < LORRIES; i++) busy |= p->lorry[i].on && p->lorry[i].works == k && ((p->lorry[i].doing == TO_PORT && p->lorry[i].at < 30) || (p->lorry[i].doing == TO_WORKS && p->lorry[i].at > s->loop[k].len - 40)); for (int q = 0; q < VILLAGES; q++) busy |= (f->van[q].doing == TO_VILLAGE && f->van[q].at < 24) || (f->van[q].doing == TO_STORE && f->van[q].at > s->round[q].len - 30); if (busy) continue; w->raw -= load; a->fish = load; a->doing = TO_VILLAGE; a->at = 0; a->speed = 0; continue; }
        if (a->doing == AT_VILLAGE) { f->stock[v] += a->fish; a->fish = 0; a->doing = TO_STORE; if (!a->fed) { int n = 0; a->fed = 1; for (int q = 0; q < VILLAGES; q++) n += f->van[q].fed; news(p, NEWS_VILLAGE, v + 100 * n); } continue; }
        const int i = (int)clampf(a->at / 2, 0, (float)o->n - 1); const float stop = (a->doing == TO_VILLAGE ? o->port : o->len) - a->at; float u = fminf(o->v[i] > 8 ? o->v[i] * 1.3f : o->v[i], sqrtf(2 * 4 * fmaxf(stop, 0))), q; if (in_front(s, v, o->x[i], o->z[i], &q)) u = fminf(u, q * .8f); a->speed += clampf(u - a->speed, -8.f / 120, 3.5f / 120); if (a->speed < 0) a->speed = 0; if (a->speed < .3f && stop > .4f) a->speed = .3f; a->at += a->speed / 120;
        if (stop < .35f) { a->speed = 0; if (a->doing == TO_VILLAGE) a->doing = AT_VILLAGE, a->wait = 480; else a->doing = AT_STORE, a->at = 0, a->wait = 240; } }
}

// ---- the ship ----
static void ship(State *s) {
    Play *p = &s->world.play; Ship *h = &p->ship; h->t++;
    if (h->doing == AWAY) { const int trade = deals_due(s, WAY_IN), due = trade || p->cans >= play_ship_wants(p) || h->wheat || (p->cans > 0 && h->t > 2 * DAY); if (due && h->t > (trade ? 240 : 1200) && p->storm >= 0) { h->doing = ARRIVING; h->t = 0; h->paid = 0; h->cans = 0; } return; }
    if (h->doing == ARRIVING) { if (h->t >= WAY_IN) { h->doing = AT_QUAY; h->t = 0; } return; }
    if (h->doing == DEPARTING) { if (h->t >= WAY_IN) { h->doing = AWAY; h->t = 0; } return; }
    if (h->hold > 0) { if (--h->hold) return; float x, z; quay_at(s, 2, -7, &x, &z); if (h->spare[0]) { const int64_t c = deals_land(s); h->paid += c; if (c) pop(s, x, 16, z, c); } else if (h->box < 0) { p->wheat -= h->box; if (!h->wheat) news(p, NEWS_WHEAT, WHEAT_LOAD); } else { h->cans += h->box; p->shipped += h->box; const int64_t c = earn(p, &p->abroad, (int64_t)(h->box * p->can_price)); p->sold += c; h->paid += c; pop(s, x, 16, z, c); } h->box = 0; }
    if (h->wheat > 0) { const int32_t kg = h->wheat < 5000 ? h->wheat : 5000; h->wheat -= kg; h->box = -kg; h->hold = play_box_time(p); return; }
    if (deals_lift(s)) { h->hold = play_box_time(p); return; }
    int kept = 0; for (int i = 0; i < DEALS; i++) kept |= s->world.trade.deal[i].on && s->world.trade.deal[i].good == G_CAN; // cans you promised are not sold to anyone else
    if (kept) ; else if (p->cans >= 400 || (p->cans > 0 && h->t > 1200)) { const int32_t kg = p->cans < BOX ? p->cans : BOX; p->cans -= kg; h->box = kg; h->hold = play_box_time(p); return; }
    if (h->t > 600 && deals_wait(s)) return;
    if (h->t > 1000 && p->sold) { h->doing = DEPARTING; h->t = 0; if (h->paid) news(p, NEWS_PAID, h->paid); } // the first one stays until you have something for it
}

// ---- once an hour: eating, canning, wages, prices ----
static float eat(State *s, float people, int hours, int32_t *stock) { // returns how much of what they need they did not get. Their own small boats bring a third of it, the rest they buy: fish from the stock beside them, and bread from the bakeries
    Play *p = &s->world.play; const float need = people * PEOPLE_EAT / 24 * hours; if (need < 1) return 0;
    const int32_t small = (int32_t)(need / 3); p->caught_small += small; int32_t want = (int32_t)need - small, fish = (int32_t)(want * (p->wheat > 0 ? .6f : 1)); if (fish > *stock) fish = *stock;
    if (fish * p->fish_price > p->pocket) fish = (int32_t)(p->pocket / p->fish_price); *stock -= fish; earn(p, &p->pocket, (int64_t)(fish * p->fish_price)); int32_t bread = want - fish; if (bread > want * BREAD_MOST) bread = (int32_t)(want * BREAD_MOST); int32_t wheat = (int32_t)ceilf(bread / 1.3f); if (wheat > p->wheat) { wheat = p->wheat; bread = (int32_t)(wheat * 1.3f); }
    if (bread * p->bread_price > p->pocket) { bread = (int32_t)(p->pocket / p->bread_price); wheat = (int32_t)ceilf(bread / 1.3f); } p->wheat -= wheat; p->baked += wheat; earn(p, &p->pocket, (int64_t)(bread * p->bread_price)); p->eaten += fish; int32_t *own = &s->world.food.own; const int32_t home = *own < wheat ? *own : wheat; *own -= home; spend(p, &p->abroad, (int64_t)(wheat - home) * WHEAT_COST);
    return (float)(want - fish - bread) / need;
}
static void hour(State *s) {
    Play *p = &s->world.play; const uint32_t day = p->tick / DAY; const float people = (float)s->town.homes;
    // Stone Town buys at the harbour every hour. A village eats what its van brought, once a day, each at its own hour. Without fish it has only bread.
    Food *f = &s->world.food; const float town = in_town(s), short_ = eat(s, town, 1, &p->raw); float all = short_ * town;
    for (int v = 0; v < VILLAGES; v++) { const float live = play_live(s, v); if (p->tick / HOUR % 24 == (uint32_t)v * 2 + 1) f->hunger[v] = eat(s, live, 24, &f->stock[v]); all += f->hunger[v] * live; }
    if (!p->ship.wheat && play_wheat_days(s) < 6) p->ship.wheat += WHEAT_LOAD, p->bought += WHEAT_LOAD; // the next load, before the bread runs out
    more_lorries(s);
    p->hunger += (all / fmaxf(people, 1) - p->hunger) * .03f; Supply power; power_supply(s, &power);
    if (p->hunger > .30f && !p->strike) { p->strike = 1; news(p, NEWS_STRIKE, 0); } else if (p->strike && p->hunger < .12f) { p->strike = 0; news(p, NEWS_FED, 0); } else if (p->hunger > .10f && !p->strike && short_ > .1f && p->tick / HOUR % 24 == 0) news(p, NEWS_HUNGRY, 0);
    // Fish goes bad: slowly on ice, faster when there is more than the ice can cool.
    int32_t bad = (int32_t)(p->raw * .005f + fmaxf((float)p->raw - 14000, 0) * .02f); p->raw -= bad; p->rotted += bad; p->makes *= 1 - 1.f / (24 * MAKES_DAYS); makes(p, -bad * p->fish_price);
    // Fisheries.
    for (int k = 0; k < WORKS; k++) { Works *w = &p->works[k]; if (!w->on || w->rise) continue; w->short_of = 0; const float has = power.share[k]; const int64_t pay = (int64_t)(hands(w) * WAGE / 24 * (w->raw > 0 && !p->strike && has > 0 ? 1 : .35f)); const int64_t got = p->strike ? 0 : spend(p, &p->pocket, pay); if (p->strike) { w->short_of = 2; continue; } const float will = got < pay ? .5f : 1; if (will < 1) { w->short_of = 3; if (p->news != NEWS_BROKE && p->tick / HOUR % 24 == 0) news(p, NEWS_BROKE, 0); } // unpaid, they go on at half speed: that is how the money comes back
        if (has <= 0) w->short_of = 5; if (w->size == STORE) continue; if (w->size == FARM) { const int32_t grows = (int32_t)(FARM_DAY / 24 * (BY_HAND + (1 - BY_HAND) * has) * will); if (w->cans >= LOAD || (s->world.trade.stock[G_WHEAT] >= FARM_FULL && play_wheat_days(s) >= 9)) w->short_of = 4; else w->cans += grows, w->made += grows; continue; } if (has <= 0) continue; if (w->size == MILL) { if (w->raw < MIX) w->short_of = 1; else deals_smelt(s, w, has * will); continue; } int32_t kg = (int32_t)((w->size == BIG ? 24000 : 9000) / 24 * has * will); if (kg > w->raw) kg = w->raw; if (!kg) { w->short_of = 1; continue; } if (w->cans > 30000) { w->short_of = 4; continue; } spend(p, &p->abroad, kg * 9); w->raw -= kg; const int32_t cans = kg * 6 / 10; w->cans += cans; w->made += cans; p->canned += kg; p->tinned += cans; makes(p, cans * p->can_price - kg * (p->fish_price + 9)); }
    int64_t pay = 0; for (int k = 0; k < BOATS; k++) pay += p->boat[k].on && p->boat[k].doing ? (int64_t)(CREW * WAGE / 24) : 0; for (int k = 0; k < LORRIES; k++) pay += p->lorry[k].on ? (int64_t)(WAGE / 24) : 0; spend(p, &p->pocket, pay); for (int k = 0; k < LORRIES; k++) if (p->lorry[k].on && p->lorry[k].speed > 0) spend(p, &p->abroad, 90); power_hour(s, &power); // wages first, then fuel, then everything else
    // Cloves and visitors bring people a little money of their own. They spend it in shops: part goes abroad for what the shops sell, part comes to you as tax.
    int64_t c = CLOVES; if (c > p->abroad) c = p->abroad; p->abroad -= c; p->pocket += c; c = p->pocket * 72 / 100000; p->pocket -= c; p->abroad += c; earn(p, &p->pocket, (int64_t)((double)p->pocket * .00056 * (1 - p->hunger))); // the hungry work less
    spend(p, &p->pocket, COST_COUNTRY / 24);
    // Prices: what a thing costs to make and a little more, times how scarce it is.
    // Shopkeepers go by the last two weeks, not by this morning's boat: then one landing is no crash.
    const float days = p->raw / FISH_A_DAY(people), loaves = play_wheat_days(s); p->fish_price += (78 * sqrtf(1.35f / (days + .4f)) - p->fish_price) * .003f; p->bread_price += (45 * powf(9 / (loaves + 1.5f), .3f) - p->bread_price) * .05f;
    const float sway = ((int)(dice(s, 3) % 2001) - 1000) / 1000.f; p->can_price += (320 * s->world.earth.cans * (p->boom > 0 ? p->boom_by : 1) - p->can_price) * .035f + sway * 1.6f;
    // The sea fills up again, fastest when it is half full.
    for (int k = 0; k < SHOALS; k++) { Shoal *h = &p->shoal[k]; h->fish += (int32_t)(.16f / 24 * h->fish * (1 - (float)h->fish / h->most)) + 15; if (h->fish > h->most) h->fish = h->most; }
    // Weather, and what happens far away.
    if (p->tick % DAY == 0) { p->day[0] = p->today[0]; p->day[1] = p->today[1]; p->today[0] = p->today[1] = 0; if (!p->storm && day > 6 && dice(s, 5) % 100 < 7) { p->storm = DAY; news(p, NEWS_STORM_SOON, 0); }
        if (p->boom <= 0 && day > 11 && dice(s, 6) % 100 < 12) { const int up = dice(s, 7) % 3 > 0; p->boom = 6 * DAY; p->boom_by = up ? 1.4f : .74f; news(p, up ? NEWS_BOOM : NEWS_SLUMP, 0); } }
}
static void step(State *s) {
    Play *p = &s->world.play; p->tick++; deals_tick(s); power_tick(s); boats(s); lorries(s); vans(s); ship(s);
    for (int k = 0; k < WORKS; k++) { Works *w = &p->works[k]; if (w->on && w->rise > 0 && !--w->rise) { news(p, NEWS_BUILT, k); } }
    if (p->storm > 0) { if (!--p->storm) { p->storm = -DAY; news(p, NEWS_STORM, 0); } } else if (p->storm < 0 && !++p->storm) news(p, NEWS_CALM, 0);
    if (p->boom > 0) p->boom--; if (p->ship.crane > 1 && p->tick % 120 == 0 && --p->ship.crane == 1) news(p, NEWS_CRANE, 0); if (p->tick % HOUR == 0) hour(s);
}

// ---- what you order ----
static void obey(State *s, const Order *o) {
    Play *p = &s->world.play; float turn, m; if (deals_order(s, o) || power_order(s, o)) return;
    switch (o->what) {
    case DO_SPEED: p->speed = o->who > 4 ? 4 : o->who; break;
    case DO_SEND: if (p->boat[0].on && p->boat[0].doing == IDLE) p->boat[0].doing = READY, p->boat[0].wait = 0; break;
    case DO_SEEN: s->world.trade.seen = p->tick; break; // the page with orders came up by itself
    case DO_SHORT: afford(p, o->who); break; // you clicked something you can't pay: say how much is missing
    case DO_CRANE: if (p->ship.crane || !afford(p, COST_CRANE)) return; ship_in(p, COST_CRANE); p->ship.crane = 9; if (p->nlaid < sizeof p->laid) p->laid[p->nlaid++] = CRANE_LAID; lay_crane(s); break;
    case DO_BOAT: for (int k = 0; k < BOATS; k++) if (!p->boat[k].on) { if (!afford(p, COST_BOAT)) return; ship_in(p, COST_BOAT); Boat *b = &p->boat[k]; *b = (Boat){.on = 1, .doing = HOMEWARD, .fresh = 1}; news(p, NEWS_BOAT, k + 1); quay_at(s, BERTH[k] * 1.6f, -420, &b->x, &b->z); b->turn = atan2f(-s->town.port.oz, -s->town.port.ox); b->speed = 14; return; } news(p, NEWS_FULL, 0); break; // it comes in from the sea
    case DO_STORE: case DO_CANNERY: case DO_MILL: case DO_FARM: { const int farm = o->what == DO_FARM, store = o->what == DO_STORE, mill = o->what == DO_MILL; const int64_t cost = farm ? COST_FARM : mill ? COST_MILL : store ? COST_STORE : COST_CANNERY; int k = 0; while (k < WORKS && p->works[k].on) k++; if (k == WORKS || (store && play_store(p) >= 0) || (farm && play_farm(p) >= 0) || (mill && play_mill(p) >= 0) || lay_site(s, o->x, o->z, &turn) != SITE_OK || !afford(p, cost)) return; play_pay(p, cost); // half goes to the builders
        Works *w = &p->works[k]; *w = (Works){.on = 1, .size = farm ? FARM : mill ? MILL : store ? STORE : SMALL, .x = o->x, .z = o->z, .turn = turn, .rise = 8 * 120}; float y = 0; int n = 0; for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { const float c = cosf(turn), q = sinf(turn), lx = i * 11.f, lz = j * 8.5f; y += ground_at(s, o->x + lx * c - lz * q, o->z + lx * q + lz * c); n++; } w->y = fmaxf(y / n, 1.9f);
        p->laid[p->nlaid++] = (uint8_t)k; lay_works(s, k); lay_cables(s); lorry(p, k); break; }
    case DO_ROAD: { if (p->nroad >= ROADS || s->town.nway >= WAYS) return; Road *r = &p->road[p->nroad]; if (lay_find(s, o, r, &m) != SITE_OK) { r->n = 0; return; } const int64_t c = (int64_t)(m * COST_ROAD); if (!afford(p, c)) { r->n = 0; return; } play_pay(p, c); const int had = o->who < WORKS && p->works[o->who].linked; if (o->who < WORKS) for (uint32_t i = 0; i < p->nroad; i++) if (p->road[i].works == o->who) p->road[i].joined = 1; // a road that went on from here is no loose end any more
        p->laid[p->nlaid++] = (uint8_t)(100 + p->nroad); lay_road(s, (int)p->nroad++); lay_loops(s); lay_cables(s); news(p, NEWS_ROAD, (int64_t)m); if (o->who < WORKS && !had && p->works[o->who].linked) for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on && p->lorry[i].works == o->who && p->works[o->who].size <= BIG) { Lorry *l = &p->lorry[i]; const int32_t over = p->raw - keeps(s); l->doing = AT_PORT; l->spare = 0; l->at = s->loop[o->who].port; l->wait = 90; l->space = over < 0 ? 0 : over < LOAD ? over : LOAD; p->works[o->who].coming += l->space; break; } // the first truck waits at the port for the road to be there, and takes fish along
        break; }
    case DO_BIGGER: if (o->who < WORKS && p->works[o->who].on && p->works[o->who].size == SMALL && !p->works[o->who].rise && afford(p, COST_BIGGER)) { play_pay(p, COST_BIGGER); p->works[o->who].size = BIG; p->works[o->who].rise = 8 * 120; } break;
    }
}
void play_tick(State *s, const Order *o) { Play *p = &s->world.play; if (!p->made) return; if (o->what) obey(s, o); for (uint32_t i = 0; i < p->speed && i < 4; i++) step(s); }

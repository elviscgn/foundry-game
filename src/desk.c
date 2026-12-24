// Your country's part of the menus: money, the day, what to do next, the news, what lies where, and building.
#include "pen.h"
#include "countries.h"
#include "home.h"

enum { D_TRAY = W_DESK, D_GOAL = W_DESK + 10, D_PAUSE, D_FAST, D_WORKS = W_DESK + 18, D_SHIP = D_WORKS + 3 * WORKS, D_SPOT = D_SHIP + 3, D_BOAT = 349, D_ROW = D_BOAT + 3 * BOATS };
enum { T_STORE, T_CANNERY, T_ROAD, T_BOAT, T_BIGGER, T_CRANE, TRAY };

const char *dollars(char out[32], double cents) { char t[24]; const double d = floor(fabs(cents) / 100 + .5); snprintf(out, 32, "%s$%s", cents < 0 && d > 0 ? "-" : "", commas(t, d)); return out; }
static const char *weight(char out[24], int32_t kg) { if (kg < 50) snprintf(out, 24, "no"); else if (kg >= 9950) snprintf(out, 24, "%.0f t", kg / 1000.); else snprintf(out, 24, "%.1f t", kg / 1000.); return out; }
static void order(Pen *p, uint32_t what, uint32_t who, float x, float z, float u, float v) { p->d->order = (Order){what, who, x, z, u, v}; }
static void look_at(Pen *p, float x, float z, float dist) { p->d->go[0] = x; p->d->go[1] = z; p->d->go[2] = dist; }
static void look_port(Pen *p) { const Yard *y = &p->s->town.port; look_at(p, y->x + y->ox * 12, y->z + y->oz * 12, 210); }
static void look_sea(Pen *p) { const Yard *y = &p->s->town.port; look_at(p, y->x + y->ox * 170, y->z + y->oz * 170, 430); } // where a new boat comes in
static int loose(const Play *c) { for (int k = 0; k < WORKS; k++) if (c->works[k].on && !c->works[k].linked) return k; return WORKS; } // a fishery no lorry can reach yet
static void plan(Pen *p, uint32_t what) { Ui *u = p->u; u->tool = TOOL_BUILD; u->plan = u->plan == what ? PLAN_NONE : what; u->reach = 0; u->way.n = 0; u->way_long = 0; u->link = 0; u->works = (uint32_t)loose(&p->s->world.play); u->sought[0] = 1e9f; u->spots = 0; }
static int first(const Play *c, int size) { for (int k = 0; k < WORKS; k++) if (c->works[k].on && (size ? c->works[k].size == size : c->works[k].size != STORE)) return k; return -1; } // the first fishery of that size. 0: of any
static void find(Pen *p) { const uint32_t now = p->s->world.play.nlaid + 1; if (p->u->spots_for != now) p->u->spots = 0, p->u->spots_for = now; /* what you built since may be in the way */ if (!p->u->spots && !(p->u->spots = lay_spots(p->s, p->u->spot, p->u->spot_road))) p->u->spots = -1; }

// ---- along the top: the goal in the middle, the day and your money on the right ----
static void purse(Pen *p) {
    const Play *c = &p->s->world.play; Ui *u = p->u; const float k = p->k, W = p->f->w; char m[32], n[32]; const float cash = (float)(c->cash / 100.); u->cash_age += p->f->dt; if (u->open < 1 || u->cash_age > 4 || fabsf(u->shown_cash - cash) >= 1000) u->shown_cash = cash, u->cash_age = 0; // wages and shops move it every hour: small changes wait and come together, a payment shows at once
    dollars(m, u->shown_cash * 100.); const int64_t made = c->day[0] - c->day[1]; char more[64]; if (c->tick < DAY || !made) snprintf(more, sizeof more, "Treasury"); else snprintf(more, sizeof more, "Treasury · %s %s yesterday", made < 0 ? "lost" : "made", dollars(n, fabs((double)made))); const float w = fmaxf(wide(p, F_BIG, 34, m), wide(p, F_TEXT, 15, more)); say(p, F_BIG, 34, W - 30 * k, 50 * k, RIGHT, WHITE, 1, "%s", m); say(p, F_TEXT, 15, W - 31 * k, 72 * k, RIGHT, WHITE, .95f, "%s", more);
    float x = W - 30 * k - w - 52 * k; const float y = 45 * k; const int fast = over(p, x - 21 * k, y - 21 * k, x + 21 * k, y + 21 * k), stop = over(p, x - 67 * k, y - 21 * k, x - 25 * k, y + 21 * k); const float a = warm(p, D_FAST, fast), b = warm(p, D_PAUSE, stop);
    knob(p, x, y, 18, I_FASTER, 20, a, c->speed > 1); knob(p, x - 46 * k, y, 18, c->speed ? I_PAUSE : I_PLAY, 19, b, !c->speed); x -= 46 * k + 34 * k;
    say(p, F_BIG, 24, x, 48 * k, RIGHT, WHITE, 1, "Day %u", c->tick / DAY + 1); say(p, F_TEXT, 15, x, 72 * k, RIGHT, WHITE, .95f, stop ? c->speed ? "Pause: P" : "Go on: P" : fast ? "Faster: F" : !c->speed ? "Paused" : c->speed == 1 ? "Normal speed" : c->speed == 2 ? "2x faster" : "4x faster");
    if ((stop && p->f->click) || p->f->key == KEY_PAUSE) order(p, DO_SPEED, c->speed ? 0 : 1, 0, 0, 0, 0); if ((fast && p->f->click) || p->f->key == KEY_FASTER) order(p, DO_SPEED, c->speed == 1 ? 2 : c->speed == 2 ? 4 : 1, 0, 0, 0, 0);
}
static void ship_says(const Play *c, char s[64]) { // what the ship is doing, so that waiting never looks like something is broken
    const Ship *h = &c->ship; char m[32]; const int left = (SHIP_IN - h->t) / TICK_HZ / (c->speed > 1 ? (int)c->speed : 1) + 1;
    if (h->doing == ARRIVING) snprintf(s, 64, "A ship is coming in: %d second%s", left, left == 1 ? "" : "s"); else if (h->doing == DEPARTING) snprintf(s, 64, "The ship is leaving");
    else if (h->doing == AT_QUAY) { if (h->paid) snprintf(s, 64, "Loading now: %s so far", dollars(m, (double)h->paid)); else snprintf(s, 64, h->box < 0 || h->wheat ? "Unloading wheat first" : c->cans || h->box ? "Loading now" : "A ship is waiting for cans"); }
    else if (c->storm < 0) snprintf(s, 64, "No ship comes in a storm"); else if (c->cans < play_ship_wants(c)) snprintf(s, 64, "Comes when %d t of cans %s at the port", play_ship_wants(c) / 1000, c->sold ? "are" : "is"); else snprintf(s, 64, "A ship is on its way");
}
static void goal(Pen *p, float cx) { // one thing to do next. When you can afford it, a click does it
    const Play *c = &p->s->world.play; const float k = p->k; char m[32], n[32], more[96]; const int aim = play_aim(c);
    static const struct { const char *what, *why; int art; int64_t cost; } G[AIMS + 1] = {{"Feed your people", "They are hungry. Click to send your boat for fish", I_BOAT, 0}, {"Wait for your first fish", "", I_BOAT, 0}, {"Build a warehouse", "The villages are hungry: vans bring them fish", I_STORE, COST_STORE}, {"Build a fishery", "It cans the fish your people leave", I_CANNERY, COST_CANNERY}, {"Link it to the port", "Trucks need a road", I_ROAD, 0}, {"Wait for your first cans", "Nothing to do: boat and trucks work alone", I_LORRY, 0}, {"Wait for your first ship", "Nothing to do: trucks bring it the cans", I_PORT, 0},
        {"Buy a second boat", "More fish to can and sell", I_BOAT, COST_BOAT}, {"Make the fishery bigger", "It cans nearly 3 times as much", I_BIGGER, COST_BIGGER}, {"Buy a crane", "Ships load three times as fast", I_CRANE, COST_CRANE}, {"Sell $100,000 of canned fish", "", I_CANNERY, 0}, {"Your country is in business", "", I_CANNERY, 0}};
    const int saving = c->cash < G[aim].cost, now = !saving && G[aim].cost > 0; const float done = saving ? (float)((double)c->cash / (double)G[aim].cost) : aim == AIM_SELL ? clampf((float)c->sold / SELL_AIM, 0, 1) : -1;
    if (saving) snprintf(more, sizeof more, "%s of %s saved", dollars(m, p->u->shown_cash * 100.), dollars(n, (double)G[aim].cost)); else if (aim == AIM_SHIP && c->cans > 0) ship_says(c, more); else if (aim == AIM_FISH) { const int b = c->boat[0].doing; snprintf(more, sizeof more, "Nothing to do: the boat is %s", c->storm < 0 ? "waiting for the storm to end" : b <= SAILING ? "sailing out" : b == FISHING ? "fishing" : b == UNLOADING ? "unloading" : "coming home"); } else if (aim >= AIM_SELL) snprintf(more, sizeof more, "%s sold so far", dollars(m, (double)c->sold)); else if (now) snprintf(more, sizeof more, "%s. %s", dollars(m, (double)G[aim].cost), G[aim].why); else snprintf(more, sizeof more, "%s", G[aim].why);
    const float w = fmaxf(wide(p, F_BIG, 22, G[aim].what), wide(p, F_TEXT, 15, more)), x = cx - (w + 46 * k) / 2 + 46 * k, y = 47 * k; const int in = over(p, x - 50 * k, y - 26 * k, x + w + 6 * k, y + 32 * k); const float g = warm(p, D_GOAL, in); keep_clear(p, x - 56 * k, 0, x + w + 10 * k, 84 * k, 1);
    knob(p, x - 27 * k, y + 3 * k, 18, G[aim].art, 20, g, now || aim == AIM_ROAD || aim == AIM_FEED ? 1 : g); if (done >= 0) round_box(p, x, y + 37 * k, x + 190 * k, y + 40 * k, 1.5f * k, 0, WHITE, .4f), round_box(p, x, y + 37 * k, x + fmaxf(190 * done, 3) * k, y + 40 * k, 1.5f * k, 0, RED, 1);
    say(p, F_BIG, 22, x, y, LEFT, WHITE, 1, "%s", G[aim].what); say(p, F_TEXT, 15, x, y + 24 * k, LEFT, WHITE, .95f, "%s", more);
    if (!in || !p->f->click) return; const int f0 = first(c, 0), f1 = first(c, SMALL); const Works *w0 = &c->works[f0 < 0 ? 0 : f0]; int far = loose(c);
    if (aim == AIM_FEED) order(p, DO_SEND, 0, 0, 0, 0, 0), look_port(p); else if (aim == AIM_FISH) look_at(p, c->boat[0].x, c->boat[0].z, BOAT_VIEW); else if (aim == AIM_FISHERY || aim == AIM_STORE) { p->u->tool = TOOL_NONE; find(p); if (p->u->spots > 0) look_at(p, p->u->spot[0].x, p->u->spot[0].z, 230); } else if (aim == AIM_ROAD && far < WORKS) p->u->tool = TOOL_NONE, look_at(p, c->works[far].x, c->works[far].z, 230);
    else if (aim == AIM_CANS && w0->on) look_at(p, w0->x, w0->z, 130); else if (saving || !now) look_port(p); else if (aim == AIM_BOAT) order(p, DO_BOAT, 0, 0, 0, 0, 0), look_sea(p); else if (aim == AIM_BIGGER) order(p, DO_BIGGER, (uint32_t)(f1 < 0 ? 0 : f1), 0, 0, 0, 0), look_at(p, w0->x, w0->z, 150); else if (aim == AIM_CRANE) order(p, DO_CRANE, 0, 0, 0, 0, 0), look_port(p);
}
static int said(const Play *c, char s[120]) { // the last thing that happened, in words. Returns 1 when it is bad
    char m[32]; const double how = (double)c->news_what; *s = 0;
    switch (c->news) {
    case NEWS_LANDED: snprintf(s, 120, "Your first fish: %.0f tonnes", how / 1000); return 0;
    case NEWS_PAID: snprintf(s, 120, "The ship paid you %s", dollars(m, how)); return 0;
    case NEWS_WHEAT: snprintf(s, 120, "%.0f tonnes of wheat came ashore", how / 1000); return 0;
    case NEWS_STORM_SOON: snprintf(s, 120, "A storm comes tomorrow. No boat can fish in it"); return 1;
    case NEWS_STORM: snprintf(s, 120, "The storm is here. Boats stay in the harbour"); return 1;
    case NEWS_CALM: snprintf(s, 120, "The storm is over. The boats go out again"); return 0;
    case NEWS_BOOM: snprintf(s, 120, "Shops abroad are short of canned fish: they pay more for a while"); return 0;
    case NEWS_SLUMP: snprintf(s, 120, "Another country floods the shops with canned fish: they pay less for a while"); return 1;
    case NEWS_HUNGRY: snprintf(s, 120, "People are going hungry. They need fish or bread"); return 1;
    case NEWS_STRIKE: snprintf(s, 120, "Strike! Nobody works on an empty stomach"); return 1;
    case NEWS_FED: snprintf(s, 120, "Everyone eats again. Work goes on"); return 0;
    case NEWS_THIN: snprintf(s, 120, "Boats come home half empty. The sea needs time to fill up again"); return 1;
    case NEWS_BROKE: snprintf(s, 120, "You can’t pay the wages, so the fishery stands still"); return 1;
    case NEWS_BUILT: snprintf(s, 120, "Your %s is ready", c->works[(int)how % WORKS].size == STORE ? "warehouse" : "fishery"); return 0;
    case NEWS_VILLAGE: snprintf(s, 120, "%s has fish now: %d of %d villages", HOME_VILLAGE[(int)how % 100 % VILLAGES].name, (int)how / 100, VILLAGES); return 0;
    case NEWS_ROAD: snprintf(s, 120, "%.0f metres of road built", how); return 0;
    case NEWS_POOR: snprintf(s, 120, "You need %s more for that", dollars(m, how)); return 1;
    case NEWS_BOAT: snprintf(s, 120, "Boat number %.0f is yours. It is sailing in now", how); return 0;
    case NEWS_FULL: snprintf(s, 120, "Every berth in the harbour is taken"); return 1;
    case NEWS_PASSED: { char o[16]; snprintf(s, 120, "You are richer than %s now: %s of %d", COUNTRY[(int)how % 100].name, nth(o, (int)how / 100), NATIONS); return 0; }
    case NEWS_CRANE: snprintf(s, 120, "The crane is ready. Ships load three times as fast"); return 0;
    }
    return 0;
}
static void news(Pen *p, float cx) {
    const Play *c = &p->s->world.play; Ui *u = p->u; const float k = p->k, y = 118 * k; char s[120]; if (u->open < 1) u->news_n = c->news_n, u->news_age = 99; if (c->news_n != u->news_n) u->news_n = c->news_n, u->news_age = 0; u->news_age += p->f->dt; int bad = said(c, s); float a = ramp(0, .25f, u->news_age) * (1 - ramp(7.4f, 8, u->news_age));
    if (a < .01f) { *s = 0; bad = 1; a = 1; if (c->strike) snprintf(s, sizeof s, "Strike: people have too little to eat"); else if (c->storm < 0) snprintf(s, sizeof s, "Storm: boats stay in the harbour"); else if (c->hunger > .1f) snprintf(s, sizeof s, c->raw > 200 ? "The villages are hungry" : "People are hungry"); else if (c->storm > 0) snprintf(s, sizeof s, "A storm comes tomorrow"); } // what still goes on
    if (!*s) return; const float w = wide(p, F_BOLD, 17, s), b = p->a; p->a *= a; disc(p, cx - w / 2 - 8 * k, y - 6 * k, 5 * k, 0, bad ? RED : WHITE, 1); say(p, F_BOLD, 17, cx + 6 * k, y, MIDDLE, WHITE, 1, "%s", s); p->a = b; keep_clear(p, cx - w / 2 - 20 * k, y - 22 * k, cx + w / 2 + 14 * k, y + 8 * k, 1);
}

// ---- on the world ----
static void put_cannery(Pen *p, float x, float z) { // and out of the way: a sign on it offers the road
    Ui *u = p->u; order(p, u->plan == PLAN_STORE ? DO_STORE : DO_CANNERY, 0, x, z, 0, 0); u->tool = TOOL_NONE; u->plan = PLAN_NONE; u->reach = 0;
}
static Order to_port(const State *s, int k) { const Yard *y = &s->town.port; return (Order){DO_ROAD, (uint32_t)k, y->x - y->ox * 53 - y->ax * 8, y->z - y->oz * 53 - y->az * 8, 0, 0}; } // a road from fishery k to the harbour
static int link(Pen *p, int k) { // finds that road once, and again after anything was built. The dashes show it
    Ui *u = p->u; const uint32_t key = 1 + (uint32_t)k + 100 * p->s->world.play.nlaid; const Order o = to_port(p->s, k); if (u->link != key) u->way_why = lay_find(p->s, &o, &u->way, &u->way_long), u->link = key; return !u->way_why && u->way.n;
}
const char *desk_port(const State *s, char out[80]) { const Play *c = &s->world.play; if (!c->made) return NULL; char a[24], b[24]; snprintf(out, 80, "%s fish · %s cans", weight(a, c->raw), weight(b, c->cans)); return out; }
static void signs(Pen *p) {
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; char a[24], b[24], more[96]; const Yard *y = &s->town.port;
    u->show = 0; const int aim = play_aim(c), store = u->tool == TOOL_BUILD ? u->plan == PLAN_STORE : aim == AIM_STORE, art = store ? I_STORE : I_CANNERY; if (u->tool == TOOL_BUILD && (u->plan == PLAN_CANNERY || u->plan == PLAN_STORE)) for (int k = 0; k < u->spots; k++) { float turn; if (lay_site(s, u->spot[k].x, u->spot[k].z, &turn)) continue; char m[32]; snprintf(more, sizeof more, "%.0f m of road, %s", u->spot_road[k], dollars(m, (double)u->spot_road[k] * COST_ROAD)); // a sign over each good place
            if (label(p, D_SPOT + k * 3, u->spot[k].x, ground_at(s, u->spot[k].x, u->spot[k].z) + 8, u->spot[k].z, 200, RED, art, k ? "Good place" : "Best place", more, 1, 1) <= 0) continue; u->ghost[0] = u->spot[k].x; u->ghost[1] = u->spot[k].z; u->ghost[2] = turn; u->ghost_why = 0; u->reach = 2; if (p->f->click) { p->d->go[2] = 0; put_cannery(p, u->spot[k].x, u->spot[k].z); return; } }
    if (u->tool != TOOL_BUILD && (aim == AIM_FISHERY || aim == AIM_STORE)) { find(p); if (u->spots > 0) { char m[32]; const float x = u->spot[0].x, z = u->spot[0].z; if (label(p, D_SPOT, x, ground_at(s, x, z) + 8, z, 200, RED, art, store ? "Build a warehouse here" : "Build a fishery here", dollars(m, store ? COST_STORE : COST_CANNERY), 1, 1) > 0) { u->ghost[0] = x; u->ghost[1] = z; u->ghost_why = lay_site(s, x, z, &u->ghost[2]); u->show = 1; if (p->f->click) p->d->go[2] = 0, order(p, store ? DO_STORE : DO_CANNERY, 0, x, z, 0, 0); } } }
    for (int n = 0; n < 2 * WORKS; n++) { const int k = n % WORKS; const Works *w = &c->works[k]; if (!w->on || !w->linked != n < WORKS) continue; const int pick = u->tool == TOOL_BUILD && u->plan == PLAN_BIGGER && w->size == SMALL;
        if (w->rise) snprintf(more, sizeof more, "Being built"); else if (!w->linked) snprintf(more, sizeof more, "No road to the harbour yet"); else if (w->short_of == 2) snprintf(more, sizeof more, "On strike"); else if (w->short_of == 3) snprintf(more, sizeof more, "No money for wages"); else if (w->size == STORE) { int all; const int fed = play_fed(s, &all); snprintf(more, sizeof more, "%s fish · feeds %d of %d villages", weight(a, w->raw), fed, all); } else if (w->short_of == 1 && !w->raw) snprintf(more, sizeof more, "Waiting for fish · %s cans", weight(b, w->cans)); else snprintf(more, sizeof more, "%s fish · %s cans", weight(a, w->raw), weight(b, w->cans));
        if (!w->linked && u->tool != TOOL_BUILD && link(p, k)) { u->show = 2; char m[32]; snprintf(more, sizeof more, "%.0f m of road, %s", u->way_long, dollars(m, (double)u->way_long * COST_ROAD)); if (label(p, D_WORKS + k * 3, w->x, w->y + 17, w->z, 130, RED, I_ROAD, "Link it to the port", more, 1, 1) > 0 && p->f->click) p->d->go[2] = 0, p->d->order = to_port(s, k); continue; }
        if (label(p, D_WORKS + k * 3, w->x, w->y + 17, w->z, 130, pick ? RED : WHITE, w->size == STORE ? I_STORE : I_CANNERY, w->size == STORE ? "Warehouse" : w->size == BIG ? "Big fishery" : "Fishery", more, 0, 1) > 0 && p->f->click && pick) { p->d->go[2] = 0; order(p, DO_BIGGER, (uint32_t)k, 0, 0, 0, 0); u->plan = PLAN_NONE; } }
    if (c->ship.doing == AT_QUAY && (c->nroad || c->ship.wheat || c->ship.box)) { const Ship *h = &c->ship; if (h->wheat || h->box < 0) snprintf(more, sizeof more, "Unloading wheat"); else if (h->box > 0) snprintf(more, sizeof more, "Pays $%.2f a kilo", c->can_price / 100); else snprintf(more, sizeof more, c->cans > 400 ? "Ready to load" : c->sold ? "About to leave" : "Waiting for cans"); label(p, D_SHIP, y->x + y->ax * 24 + y->ox * 14, y->y + 20, y->z + y->az * 24 + y->oz * 14, 170, WHITE, I_PORT, "Ship", more, 0, 1); }
    for (int k = 0; k < BOATS; k++) { const Boat *b = &c->boat[k]; if (!b->on) continue; char name[24]; if (b->fresh) snprintf(name, sizeof name, "Your new boat"); else if (!c->boat[1].on) snprintf(name, sizeof name, "Your boat"); else snprintf(name, sizeof name, "Boat %d", k + 1); // every boat says what it is doing. A click goes along with it
        switch (b->doing) { case IDLE: snprintf(more, sizeof more, "Not out yet"); break; case READY: snprintf(more, sizeof more, c->storm < 0 ? "Waiting for the storm to end" : "Getting ready"); break; case FISHING: snprintf(more, sizeof more, b->fish > 99 ? "Fishing · %s so far" : "Fishing", weight(a, b->fish)); break; case HOMEWARD: case DOCKING: if (b->fresh) snprintf(more, sizeof more, "Sailing in"); else snprintf(more, sizeof more, "Coming home with %s", weight(a, b->fish)); break; case UNLOADING: snprintf(more, sizeof more, "Unloading fish"); break; default: snprintf(more, sizeof more, "Sailing out to fish"); }
        label(p, D_BOAT + k * 3, b->x, 9, b->z, BOAT_VIEW, b->fresh ? RED : WHITE, I_BOAT, name, more, 1, 1); }
    uint32_t before = UINT32_MAX; int last = 8; float px = -1e9f, py = 0; for (int n = 0; n < 8; n++) { int i = -1; for (int q = 0; q < 8; q++) { const uint32_t t = s->pops[q].at; if ((t < before || (t == before && q < last)) && (i < 0 || t > s->pops[i].at || (t == s->pops[i].at && q > i))) i = q; } if (i < 0) break; before = s->pops[i].at; last = i; // the newest first: older ones at the same spot make room above it
        const Pop *o = &s->pops[i]; const float age = (float)(c->tick - o->at) / 120 / (float)(c->speed > 1 ? c->speed : 1); float at[2]; if (!o->cents || age > 3.2f || !cam_point(p->v, o->x, o->y + 4 + age * 5, o->z, at)) continue; char m[32]; const float H = p->f->h, x = p->f->w / 2 + at[0] * H / 2; float y = H / 2 - at[1] * H / 2; if (fabsf(x - px) < 120 * p->k) y = fminf(y, py - 30 * p->k); px = x; py = y;
        say(p, F_BIG, 26, x, y, MIDDLE, WHITE, ramp(0, .2f, age) * (1 - ramp(2.4f, 3.2f, age)), "+%s", dollars(m, (double)o->cents)); }
}

// ---- building ----
static void tray(Pen *p, float y) {
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; const float k = p->k, W = p->f->w, a = p->a; ease(&u->build, u->tool == TOOL_BUILD, 11, p->f->dt); p->a *= ramp(.1f, .9f, u->build); if (p->a < .01f) { p->a = a; return; } y += (1 - u->build) * 16 * k;
    int works = 0, small = 0, grow = 0, boats = 0, store = 0, all = 0; char mine[40]; for (int i = 0; i < BOATS; i++) boats += c->boat[i].on; snprintf(mine, sizeof mine, boats == BOATS ? "the harbour is full" : "you have %d of %d", boats, BOATS); for (int i = 0; i < WORKS; i++) if (c->works[i].on) { all++; if (c->works[i].size == STORE) { store = 1; continue; } works++; if (c->works[i].size == SMALL && !c->works[i].rise && !small++) grow = i; }
    const struct { int art; const char *name; int64_t cost; const char *why; } T[TRAY] = {{I_STORE, "Warehouse", COST_STORE, "feeds the villages"}, {I_CANNERY, "Fishery", COST_CANNERY, "turns fish into cans"}, {I_ROAD, "Road", 0, "trucks drive on it"}, {I_BOAT, "Fishing boat", COST_BOAT, mine}, {I_BIGGER, "Bigger fishery", COST_BIGGER, "3 times the cans"}, {I_CRANE, "Crane", COST_CRANE, "loads ships faster"}};
    const float step = 150 * k, x0 = W / 2 - step * (TRAY - 1) / 2; keep_clear(p, x0 - 60 * k, y - 34 * k, x0 + step * (TRAY - 1) + 60 * k, y + 92 * k, 1);
    for (int i = 0; i < TRAY; i++) { const float x = x0 + step * (float)i; const int in = u->tool == TOOL_BUILD && over(p, x - step * .46f, y - 30 * k, x + step * .46f, y + 86 * k); const int need = (i == T_BIGGER && !small), have = (i == T_CRANE && c->ship.crane) || (i == T_BOAT && boats == BOATS) || (i == T_STORE && store) || (i == T_CANNERY && all == WORKS), poor = !have && c->cash < T[i].cost, on = (i == T_CANNERY && u->plan == PLAN_CANNERY) || (i == T_STORE && u->plan == PLAN_STORE) || (i == T_ROAD && u->plan == PLAN_ROAD) || (i == T_BIGGER && u->plan == PLAN_BIGGER);
        if (need || poor) dim(p, x - 14 * k, y - 14 * k, x + 14 * k, y + 14 * k, 22 * k, .24f, 1), disc(p, x, y, 25 * k, 1.8f * k, WHITE, .8f), p->f->icons == STYLE_TOYS && portrait(T[i].art) >= 0 ? disc(p, x, y, 25 * k, 0, NAVY, .55f), mini(p, portrait(T[i].art), x, y - 2.5f * k, 60 * k, .75f) : icon(p, T[i].art, x, y, 27, WHITE, .85f, 1); else knob(p, x, y, 25, T[i].art, 27, warm(p, D_TRAY + i, in), on); say(p, F_BOLD, 15, x, y + 48 * k, MIDDLE, WHITE, 1, "%s", T[i].name); char m[32];
        if (need) say(p, F_TEXT, 14, x, y + 67 * k, MIDDLE, WHITE, .95f, "needs a %sfishery", works ? "small " : ""); else if (poor && in) say(p, F_TEXT, 14, x, y + 67 * k, MIDDLE, WHITE, .95f, "%s to go", dollars(m, fmax((double)T[i].cost - u->shown_cash * 100., 100))); else say(p, F_TEXT, 14, x, y + 67 * k, MIDDLE, WHITE, .95f, "%s", i == T_ROAD ? "$60 a metre" : have ? "yours" : dollars(m, (double)T[i].cost)); say(p, F_TEXT, 14, x, y + 85 * k, MIDDLE, WHITE, .95f, "%s", T[i].why);
        if (!in || !p->f->click || need || have) continue; if (poor) { order(p, DO_SHORT, (uint32_t)T[i].cost, 0, 0, 0, 0); continue; }
        if (i == T_CANNERY || i == T_STORE) { plan(p, i == T_STORE ? PLAN_STORE : PLAN_CANNERY); if ((!works || i == T_STORE) && u->plan) { find(p); if (u->spots > 0) look_at(p, u->spot[0].x, u->spot[0].z, 260); } } else if (i == T_ROAD) plan(p, PLAN_ROAD); else if (i == T_BIGGER) { if (small == 1) order(p, DO_BIGGER, (uint32_t)grow, 0, 0, 0, 0); else plan(p, PLAN_BIGGER); } else if (i == T_BOAT) order(p, DO_BOAT, 0, 0, 0, 0, 0), look_sea(p); else order(p, DO_CRANE, 0, 0, 0, 0, 0), look_port(p); }
    p->a = a;
}
static void tip(Pen *p, const char *what) { const float w = wide(p, F_BOLD, 17, what) / 2 + 14 * p->k; say(p, F_BOLD, 17, clampf(p->f->x, w, p->f->w - w), fmaxf(p->f->y - 28 * p->k, 24 * p->k), MIDDLE, WHITE, 1, "%s", what); } // a few words beside the mouse, kept on the screen
static void pointing(Pen *p, float y) { // putting something down where the mouse is
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; const Face *f = p->f; const float k = p->k, H = f->h, W = f->w; if (u->tool != TOOL_BUILD) { u->plan = PLAN_NONE; return; } if (u->plan == PLAN_NONE) return;
    static const char *const WHY[] = {"", "Too close to the water", "Too steep here", "Something is in the way", "That blocks a road", "Too far from any road"}; float hit[3]; const int free = !(p->d->hot & HOT_HAND), ok = free && cam_pick(s, (f->x - W / 2) / (H / 2), (H / 2 - f->y) / (H / 2), hit) && ground_at(s, hit[0], hit[2]) > .3f; char m[32]; const char *what = "";
    if (free) p->d->hot |= HOT_AIM;
    if (u->plan == PLAN_CANNERY || u->plan == PLAN_STORE) { find(p); what = u->spots > 0 ? "Pick a sign, or click anywhere else" : u->plan == PLAN_STORE ? "Click where the warehouse should stand" : "Click where the fishery should stand"; u->reach = ok || u->reach > 1.5f; for (int i = 0; ok && i < u->spots; i++) if (hyp(u->spot[i].x - hit[0], u->spot[i].z - hit[2]) < 22) hit[0] = u->spot[i].x, hit[2] = u->spot[i].z; if (ok) { u->ghost[0] = hit[0]; u->ghost[1] = hit[2]; u->ghost_why = lay_site(s, hit[0], hit[2], &u->ghost[2]); if (u->ghost_why) tip(p, WHY[u->ghost_why]);
            else if (f->click) { put_cannery(p, hit[0], hit[2]); return; } } }
    else if (u->plan == PLAN_BIGGER) what = "Click the fishery to make bigger";
    else { if (u->works < WORKS && c->works[u->works].linked) { u->tool = TOOL_NONE; u->plan = PLAN_NONE; return; } // the lorries can go: watch them
        if (u->works == WORKS) { what = "Click where the road starts"; if (ok) { p->d->mark[0] = hit[0]; p->d->mark[1] = hit[2]; p->d->mark[2] = 3; p->d->mark[3] = 1; if (f->click) u->ghost[0] = hit[0], u->ghost[1] = hit[2], u->works = WORKS + 1, u->sought[0] = 1e9f; } }
        else { what = u->works < WORKS && c->nroad && c->road[c->nroad - 1].works == u->works ? "Go on until it meets another road" : u->works < WORKS ? "Click the harbour, or any road on the way" : "Click where the road should go"; const Order o = {DO_ROAD, u->works < WORKS ? u->works : WORKS, ok ? hit[0] : 0, ok ? hit[2] : 0, u->ghost[0], u->ghost[1]}; u->rest -= f->dt;
            if (!ok) u->way.n = 0; else if (hyp(hit[0] - u->sought[0], hit[2] - u->sought[1]) > 2 && (u->rest < 0 || f->click)) { u->rest = .05f; u->sought[0] = hit[0]; u->sought[1] = hit[2]; u->way_why = lay_find(s, &o, &u->way, &u->way_long); }
            const double cost = (double)u->way_long * COST_ROAD; if (ok && u->way_why) tip(p, u->way_why == SITE_FAR ? "Too far for one road" : WHY[u->way_why]); else if (ok && u->way.n) { char t[96]; snprintf(t, sizeof t, "%.0f m · %s%s", u->way_long, dollars(m, cost), cost > c->cash ? ", too much" : u->way.joined ? " · joins the road" : " · meets no road yet"); tip(p, t); }
            if (ok && f->click && !u->way_why && u->way.n) { p->d->order = o; u->sought[0] = 1e9f; u->way.n = 0; u->rest = .1f; if (u->works > WORKS && cost <= c->cash) u->works = WORKS; } } }
    say(p, F_BIG, 22, W / 2, y - 52 * k, MIDDLE, WHITE, 1, "%s", what);
}
static void chain(Pen *p) { // how the country earns, from the sea to the ship. Red is the step that holds up the rest
    const Play *c = &p->s->world.play; const float k = p->k, x = 45 * k; if ((p->u->tool != TOOL_NONE && p->u->tool != TOOL_BUILD) || p->f->h < 640 * k) return;
    int boats = 0, lorries = 0, works = 0, up = 0, linked = 0, why = 0, busy = 0; int32_t raw = 0, room = 0; for (int i = 0; i < BOATS; i++) boats += c->boat[i].on; for (int i = 0; i < LORRIES; i++) lorries += c->lorry[i].on;
    for (int i = 0; i < WORKS; i++) { const Works *w = &c->works[i]; if (!w->on) continue; if (w->size == STORE) continue; works++; up += !w->rise; linked += w->linked; raw += w->raw; room += play_room(w); if (w->raw && !w->short_of) busy = 1; if (w->short_of) why = w->short_of; }
    char t[6][64], a[24]; int all; const int store = play_store(c), fed = play_fed(p->s, &all); const int idle = c->boat[0].on && c->boat[0].doing == IDLE; int bad[6] = {c->storm < 0 || idle, c->hunger > .1f && (c->raw < 200 || c->wheat < 200), c->eaten && (store < 0 || !c->works[store].linked), (!works && c->eaten) || (!busy && why > 1), works && linked < works, 0};
    if (store < 0) snprintf(t[2], 64, "You have no warehouse yet"); else if (!c->works[store].linked) snprintf(t[2], 64, "It needs a road to the port"); else if (c->works[store].rise) snprintf(t[2], 64, "Being built"); else snprintf(t[2], 64, "%d of %d villages have fish", fed, all);
    if (idle) snprintf(t[0], 64, "Your boat is not out yet"); else if (bad[0]) snprintf(t[0], 64, "Storm: they wait in the harbour"); else snprintf(t[0], 64, "%d boat%s · %s fish at the port", boats, boats == 1 ? "" : "s", weight(a, c->raw));
    if (bad[1]) snprintf(t[1], 64, c->raw < 200 ? "Hungry: they need fish" : "Hungry: they need bread"); else snprintf(t[1], 64, "They eat %s of fish a day", weight(a, (int)FISH_A_DAY(p->s->town.homes)));
    snprintf(t[3], 64, "%s", !works ? "You have no fishery yet" : !up ? "Being built" : busy ? "" : why == 2 ? "On strike" : why == 3 ? "No money for wages" : why == 4 ? "Full: cans must go out first" : "Waiting for fish"); const int full = up && linked && room < 3000 && c->raw > 14000; if (full) bad[3] = 1, snprintf(t[3], 64, "Too much fish: make it bigger"); else if (up && busy) snprintf(t[3], 64, "Working · %s of fish left", weight(a, raw));
    if (!works) snprintf(t[4], 64, "They come with the fishery"); else if (bad[4]) snprintf(t[4], 64, "They need a road to the port"); else snprintf(t[4], 64, "%d truck%s · more come when needed", lorries, lorries == 1 ? "" : "s");
    if (works) ship_says(c, t[5]); else snprintf(t[5], 64, "Pays $%.2f a kilo", c->can_price / 100);
    static const struct { int art; const char *what; } R[6] = {{I_BOAT, "Boats catch fish"}, {I_PEOPLE, "Your people eat first"}, {I_STORE, "The warehouse feeds the villages"}, {I_CANNERY, "The fishery cans the rest"}, {I_LORRY, "Trucks take the cans to the port"}, {I_PORT, "Ships buy them"}};
    const float y0 = 160 * k, step = 48 * k; say(p, F_BIG, 18, 30 * k, y0 - 34 * k, LEFT, WHITE, 1, "How you make money"); float w = 0; for (int i = 0; i < 6; i++) w = fmaxf(w, fmaxf(wide(p, F_BOLD, 15, R[i].what), wide(p, F_TEXT, 14, t[i]))); keep_clear(p, 0, y0 - 54 * k, x + 26 * k + w + 12 * k, y0 + 5 * step + 24 * k, 1);
    for (int i = 0; i < 6; i++) { const float y = y0 + step * (float)i; if (i < 5) round_box(p, x - k, y + 17 * k, x + k, y + step - 17 * k, k, 0, WHITE, .8f); const int in = over(p, x - 18 * k, y - 22 * k, x + 26 * k + w, y + 24 * k); knob(p, x, y, 15, R[i].art, 17, warm(p, D_ROW + i, in), 0);
        if (in && p->f->click) { const Town *q = &p->s->town; int b = -1, f = -1; for (int n = 1; n <= BOATS && b < 0; n++) { const int m = (int)(p->s->follow + (uint32_t)n - 1) % BOATS; if (c->boat[m].on) b = m; } for (int n = 0; n < WORKS && f < 0; n++) if (c->works[n].on && c->works[n].size != STORE) f = n; // a click shows you that step. The boats one after the other
            if (i == 0 && b >= 0) look_at(p, c->boat[b].x, c->boat[b].z, BOAT_VIEW); else if (i == 1) look_at(p, q->hall.x, q->hall.z, 170); else if (i == 2 && store >= 0) look_at(p, c->works[store].x, c->works[store].z, 130); else if ((i == 3 || i == 4) && f >= 0) look_at(p, c->works[f].x, c->works[f].z, i == 3 ? 130 : 190); else look_port(p); }
        if (bad[i]) disc(p, x, y, 14 * k, 0, 0xc8381f, 1), icon(p, R[i].art, x, y, 17, WHITE, 1, 1); say(p, F_BOLD, 15, x + 26 * k, y - 2 * k, LEFT, WHITE, 1, "%s", R[i].what); say(p, F_TEXT, 14, x + 26 * k, y + 16 * k, LEFT, WHITE, .95f, "%s", t[i]); }
}
void desk(void *pen, int part, float y) { // part 0: before the names on the world, 1: those names, 2: after them. y: where the tools are
    Pen *p = pen; const float cx = p->f->w / 2 - 45 * p->k; if (!p->s->world.play.made || p->a < .01f) { if (part == 2) p->u->plan = PLAN_NONE; return; }
    if (part == 0) { purse(p); goal(p, cx); news(p, cx); tray(p, y - 138 * p->k); chain(p); } else if (part == 1) signs(p); else pointing(p, y - 138 * p->k);
}

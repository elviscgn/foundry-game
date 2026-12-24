// Your country's part of the menus: money, the day, what to do next, the news, what lies where, and building.
#include "pen.h"

enum { D_TRAY = W_DESK, D_GOAL = W_DESK + 10, D_PAUSE, D_FAST, D_ASK, D_WORKS = W_DESK + 18, D_BOAT = D_WORKS + 3 * WORKS, D_SHIP = D_BOAT + 3, D_SPOT = D_SHIP + 3 };
enum { T_CANNERY, T_ROAD, T_LORRY, T_BIGGER, T_BOAT, T_WHEAT, T_FISH, TRAY };

const char *dollars(char out[32], double cents) { char t[24]; const double d = floor(fabs(cents) / 100 + .5); snprintf(out, 32, "%s$%s", cents < 0 && d > 0 ? "-" : "", commas(t, d)); return out; }
static const char *weight(char out[24], int32_t kg) { if (kg < 50) snprintf(out, 24, "no"); else if (kg >= 9950) snprintf(out, 24, "%.0f t", kg / 1000.); else snprintf(out, 24, "%.1f t", kg / 1000.); return out; }
static void order(Pen *p, uint32_t what, uint32_t who, float x, float z, float u, float v) { p->d->order = (Order){what, who, x, z, u, v}; }
static void look_at(Pen *p, float x, float z, float dist) { p->d->go[0] = x; p->d->go[1] = z; p->d->go[2] = dist; }
static void look_port(Pen *p) { const Yard *y = &p->s->town.port; look_at(p, y->x + y->ox * 12, y->z + y->oz * 12, 210); }
static int loose(const Play *c) { for (int k = 0; k < WORKS; k++) if (c->works[k].on && !c->works[k].linked) return k; return WORKS; } // a fish factory no lorry can reach yet
static void plan(Pen *p, uint32_t what) { Ui *u = p->u; u->tool = TOOL_BUILD; u->plan = u->plan == what ? PLAN_NONE : what; u->reach = 0; u->way.n = 0; u->way_long = 0; u->works = (uint32_t)loose(&p->s->world.play); u->sought[0] = 1e9f; u->spots = 0; }
static void find(Pen *p) { if (!p->u->spots && !(p->u->spots = lay_spots(p->s, p->u->spot, p->u->spot_road))) p->u->spots = -1; }
static int pill(Pen *p, int id, float *x, float y, const char *what, int strong) { // a word you can press
    const float k = p->k, w = wide(p, F_BOLD, 18, what) + 44 * k, x0 = *x; const int in = over(p, x0, y - 21 * k, x0 + w, y + 21 * k); const float g = warm(p, id, in), red = strong ? 1 : g; *x += w + 14 * k;
    dim(p, x0 + 12 * k, y - 8 * k, x0 + w - 12 * k, y + 10 * k, 16 * k, .2f, 1); round_box(p, x0 - g * k, y - (21 + g) * k, x0 + w + g * k, y + (21 + g) * k, 22 * k, 0, WHITE, 1 - red); round_box(p, x0 - g * k, y - (21 + g) * k, x0 + w + g * k, y + (21 + g) * k, 22 * k, 0, RED, red);
    p->plain = 1; say(p, F_BOLD, 18, x0 + w / 2, y + 6 * k, MIDDLE, red > .5f ? WHITE : NAVY, 1, "%s", what); p->plain = 0; return in && p->f->click;
}

// ---- along the top: the goal in the middle, the day and your money on the right ----
static void purse(Pen *p) {
    const Play *c = &p->s->world.play; Ui *u = p->u; const float k = p->k, W = p->f->w; char m[32], n[32]; const float cash = (float)(c->cash / 100.); if (u->open < 1) u->shown_cash = cash; ease(&u->shown_cash, cash, 6, p->f->dt); if (fabsf(u->shown_cash - cash) < 1) u->shown_cash = cash;
    dollars(m, u->shown_cash * 100.); const float w = fmaxf(wide(p, F_BIG, 34, m), 128 * k); say(p, F_BIG, 34, W - 30 * k, 50 * k, RIGHT, WHITE, 1, "%s", m); const int64_t made = c->day[0] - c->day[1];
    if (c->tick < DAY) say(p, F_TEXT, 15, W - 31 * k, 72 * k, RIGHT, WHITE, .95f, "in hand"); else say(p, F_TEXT, 15, W - 31 * k, 72 * k, RIGHT, WHITE, .95f, "%s%s yesterday", made < 0 ? "" : "+", dollars(n, (double)made));
    float x = W - 30 * k - w - 52 * k; const float y = 45 * k; const int fast = over(p, x - 21 * k, y - 21 * k, x + 21 * k, y + 21 * k), stop = over(p, x - 67 * k, y - 21 * k, x - 25 * k, y + 21 * k); const float a = warm(p, D_FAST, fast), b = warm(p, D_PAUSE, stop);
    knob(p, x, y, 18, I_FASTER, 20, a, c->speed > 1); knob(p, x - 46 * k, y, 18, c->speed ? I_PAUSE : I_PLAY, 19, b, !c->speed); x -= 46 * k + 34 * k;
    say(p, F_BIG, 24, x, 48 * k, RIGHT, WHITE, 1, "Day %u", c->tick / DAY + 1); say(p, F_TEXT, 15, x, 72 * k, RIGHT, WHITE, .95f, stop ? c->speed ? "Pause: P" : "Go on: P" : fast ? "Faster: F" : !c->speed ? "Paused" : c->speed == 1 ? "Normal speed" : c->speed == 2 ? "2x faster" : "4x faster");
    if ((stop && p->f->click) || p->f->key == KEY_PAUSE) order(p, DO_SPEED, c->speed ? 0 : 1, 0, 0, 0, 0); if ((fast && p->f->click) || p->f->key == KEY_FASTER) order(p, DO_SPEED, c->speed == 1 ? 2 : c->speed == 2 ? 4 : 1, 0, 0, 0, 0);
}
static void goal(Pen *p, float cx) {
    const Play *c = &p->s->world.play; const float k = p->k; char m[32], more[96]; static const char *const WHAT[AIMS + 1] = {"Send your boat out", "Land your first fish", "Place a fish factory", "Draw a road to it", "Make your first cans", "Fill the ship", "Sell $100,000 of cans", "Your country is in business"};
    static const char *const WHY[AIMS + 1] = {"Click here and it leaves the harbour", "It finds the fish and sails home by itself", "It turns fish into cans that ships buy", "From its gate to the harbour or any road", "The lorry is on its way with the fish", "Your lorry brings the cans, a crane loads them", "", ""};
    const uint32_t aim = c->aim > AIMS ? AIMS : c->aim; if (aim >= AIM_SELL) snprintf(more, sizeof more, "%s sold so far", dollars(m, (double)c->sold)); else snprintf(more, sizeof more, "%s", WHY[aim]);
    const float w = fmaxf(wide(p, F_BIG, 22, WHAT[aim]), wide(p, F_TEXT, 15, more)), x = cx - (w + 46 * k) / 2 + 46 * k, y = 47 * k; const int in = over(p, x - 50 * k, y - 26 * k, x + w + 6 * k, y + 32 * k); const float g = warm(p, D_GOAL, in); keep_clear(p, x - 56 * k, 0, x + w + 10 * k, 84 * k, 1);
    if (aim == AIM_SELL) { const float done = clampf((float)c->sold / SELL_AIM, 0, 1), r = 19 * k, gx = x - 27 * k, gy = y + 3 * k; dim(p, gx - r * .6f, gy - r * .6f, gx + r * .6f, gy + r * .6f, r, .2f, 1); disc(p, gx, gy, r, 2 * k, WHITE, .9f); round_box(p, x, y + 37 * k, x + 190 * k, y + 40 * k, 1.5f * k, 0, WHITE, .4f); round_box(p, x, y + 37 * k, x + fmaxf(190 * done, 3) * k, y + 40 * k, 1.5f * k, 0, RED, 1); icon(p, I_CANNERY, gx, gy, 22, WHITE, 1, 1); }
    else knob(p, x - 27 * k, y + 3 * k, 18, aim == AIMS ? I_CANNERY : I_NEXT, 20, g, aim == AIM_SAIL || aim == AIM_CANNERY || aim == AIM_ROAD ? 1 : g);
    say(p, F_BIG, 22, x, y, LEFT, WHITE, 1, "%s", WHAT[aim]); say(p, F_TEXT, 15, x, y + 24 * k, LEFT, WHITE, .95f, "%s", more);
    if (in && p->f->click) { if (aim == AIM_SAIL) order(p, DO_SAIL, 0, 0, 0, 0, 0), look_port(p); else if (aim == AIM_LAND) look_at(p, c->boat[0].x, c->boat[0].z, 120); else if (aim == AIM_CANNERY) { p->u->plan = PLAN_NONE; plan(p, PLAN_CANNERY); find(p); if (p->u->spots > 0) look_at(p, p->u->spot[0].x, p->u->spot[0].z, 230); } else if (aim == AIM_ROAD) { p->u->plan = PLAN_NONE; plan(p, PLAN_ROAD); } else if (aim == AIM_CANS && c->works[0].on) look_at(p, c->works[0].x, c->works[0].z, 130); else look_port(p); }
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
    case NEWS_BOOM: snprintf(s, 120, "Shops abroad are short of cans: they pay more for a while"); return 0;
    case NEWS_SLUMP: snprintf(s, 120, "Another country floods the shops with cans: they pay less for a while"); return 1;
    case NEWS_HUNGRY: snprintf(s, 120, "People are going hungry. They need fish or bread"); return 1;
    case NEWS_STRIKE: snprintf(s, 120, "Strike! Nobody works on an empty stomach"); return 1;
    case NEWS_FED: snprintf(s, 120, "Everyone eats again. Work goes on"); return 0;
    case NEWS_THIN: snprintf(s, 120, "Boats come home half empty. The sea needs time to fill up again"); return 1;
    case NEWS_BROKE: snprintf(s, 120, "You can’t pay the wages, so the fish factory stands still"); return 1;
    case NEWS_BUILT: snprintf(s, 120, "The fish factory is ready"); return 0;
    case NEWS_ROAD: snprintf(s, 120, "%.0f metres of new road", how); return 0;
    case NEWS_POOR: snprintf(s, 120, "You need %s more for that", dollars(m, how)); return 1;
    case NEWS_FULL: snprintf(s, 120, how > 0 ? "That factory has all the lorries it can use" : "Every berth in the harbour is taken"); return 1;
    }
    return 0;
}
static void news(Pen *p, float cx) {
    const Play *c = &p->s->world.play; Ui *u = p->u; const float k = p->k, y = 118 * k; char s[120]; if (u->open < 1) u->news_n = c->news_n, u->news_age = 99; if (c->news_n != u->news_n) u->news_n = c->news_n, u->news_age = 0; u->news_age += p->f->dt; int bad = said(c, s); float a = ramp(0, .25f, u->news_age) * (1 - ramp(7.4f, 8, u->news_age));
    if (a < .01f) { *s = 0; bad = 1; a = 1; if (c->strike) snprintf(s, sizeof s, "Strike: people have too little to eat"); else if (c->storm < 0) snprintf(s, sizeof s, "Storm: boats stay in the harbour"); else if (c->hunger > .1f) snprintf(s, sizeof s, "People are hungry"); else if (c->storm > 0) snprintf(s, sizeof s, "A storm comes tomorrow"); } // what still goes on
    if (!*s) return; const float w = wide(p, F_BOLD, 17, s), b = p->a; p->a *= a; disc(p, cx - w / 2 - 8 * k, y - 6 * k, 5 * k, 0, bad ? RED : WHITE, 1); say(p, F_BOLD, 17, cx + 6 * k, y, MIDDLE, WHITE, 1, "%s", s); p->a = b; keep_clear(p, cx - w / 2 - 20 * k, y - 22 * k, cx + w / 2 + 14 * k, y + 8 * k, 1);
}

// ---- on the world ----
static void put_cannery(Pen *p, float x, float z) { // and go on with its road
    const Play *c = &p->s->world.play; Ui *u = p->u; uint32_t n = 0; while (n < WORKS && c->works[n].on) n++; order(p, DO_CANNERY, 0, x, z, 0, 0); u->plan = PLAN_ROAD; u->works = n; u->way.n = 0; u->sought[0] = 1e9f; u->reach = 0;
}
const char *desk_port(const State *s, char out[80]) { const Play *c = &s->world.play; if (!c->made) return NULL; char a[24], b[24], w[24]; snprintf(out, 80, "%s fish · %s cans · %s wheat", weight(a, c->raw), weight(b, c->cans), weight(w, c->wheat)); return out; }
static void signs(Pen *p) {
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; char a[24], b[24], more[96]; const Yard *y = &s->town.port;
    if (u->tool == TOOL_BUILD && u->plan == PLAN_CANNERY) for (int k = 0; k < u->spots; k++) { float turn; if (lay_site(s, u->spot[k].x, u->spot[k].z, &turn)) continue; char m[32]; snprintf(more, sizeof more, "%.0f m of road, %s", u->spot_road[k], dollars(m, (double)u->spot_road[k] * COST_ROAD)); // a sign over each good place
            if (label(p, D_SPOT + k * 3, u->spot[k].x, ground_at(s, u->spot[k].x, u->spot[k].z) + 8, u->spot[k].z, 200, RED, I_CANNERY, k ? "Good place" : "Best place", more, 1, 1) <= 0) continue; u->ghost[0] = u->spot[k].x; u->ghost[1] = u->spot[k].z; u->ghost[2] = turn; u->ghost_why = 0; u->reach = 2; if (p->f->click) { p->d->go[2] = 0; put_cannery(p, u->spot[k].x, u->spot[k].z); return; } }
    for (int k = 0; k < BOATS; k++) if (c->boat[k].on && c->boat[k].doing == IDLE) { if (label(p, D_BOAT, c->boat[k].x, 9, c->boat[k].z, 120, RED, I_BOAT, "Send it fishing", NULL, 1, 1) > 0 && p->f->click) p->d->go[2] = 0, order(p, DO_SAIL, 0, 0, 0, 0, 0); break; }
    for (int k = 0; k < WORKS; k++) { const Works *w = &c->works[k]; if (!w->on) continue; const int pick = u->tool == TOOL_BUILD && (u->plan == PLAN_LORRY || (u->plan == PLAN_BIGGER && w->size == 1));
        if (w->rise) snprintf(more, sizeof more, "Being built"); else if (!w->linked) snprintf(more, sizeof more, "No road to the harbour yet"); else if (w->short_of == 2) snprintf(more, sizeof more, "On strike"); else if (w->short_of == 3) snprintf(more, sizeof more, "No money for wages"); else if (w->short_of == 1 && !w->raw) snprintf(more, sizeof more, "Waiting for fish · %s cans", weight(b, w->cans)); else snprintf(more, sizeof more, "%s fish · %s cans", weight(a, w->raw), weight(b, w->cans));
        if (label(p, D_WORKS + k * 3, w->x, w->y + 17, w->z, 130, pick ? RED : WHITE, I_CANNERY, w->size > 1 ? "Big fish factory" : "Fish factory", more, 0, 1) > 0 && p->f->click && pick) { p->d->go[2] = 0; order(p, u->plan == PLAN_LORRY ? DO_LORRY : DO_BIGGER, (uint32_t)k, 0, 0, 0, 0); u->plan = PLAN_NONE; } }
    if (c->ship.doing == AT_QUAY) { const Ship *h = &c->ship; if (h->wheat || h->box < 0) snprintf(more, sizeof more, "Unloading wheat"); else if (h->box > 0) snprintf(more, sizeof more, "Pays $%.2f a kilo", c->can_price / 100); else snprintf(more, sizeof more, c->cans > 400 ? "Ready to load" : c->sold ? "About to leave" : "Waiting for cans"); label(p, D_SHIP, y->x + y->ax * 24 + y->ox * 14, y->y + 20, y->z + y->az * 24 + y->oz * 14, 170, WHITE, I_PORT, "Ship", more, 0, 1); }
    for (int i = 0; i < 8; i++) { const Pop *o = &s->pops[i]; const float age = (float)(c->tick - o->at) / 120 / (float)(c->speed > 1 ? c->speed : 1); float at[2]; if (!o->cents || age > 3.2f || !cam_point(p->v, o->x, o->y + 4 + age * 5, o->z, at)) continue; char m[32]; const float H = p->f->h; say(p, F_BIG, 26, p->f->w / 2 + at[0] * H / 2, H / 2 - at[1] * H / 2, MIDDLE, WHITE, ramp(0, .2f, age) * (1 - ramp(2.4f, 3.2f, age)), "+%s", dollars(m, (double)o->cents)); }
}

// ---- building ----
static void tray(Pen *p, float y) {
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; const float k = p->k, W = p->f->w, a = p->a; ease(&u->build, u->tool == TOOL_BUILD, 11, p->f->dt); p->a *= ramp(.1f, .9f, u->build); if (p->a < .01f) { p->a = a; return; } y += (1 - u->build) * 16 * k;
    int works = 0, small = 0, one = 0, grow = 0; for (int i = 0; i < WORKS; i++) if (c->works[i].on) { if (!works++) one = i; if (c->works[i].size == 1 && !c->works[i].rise && !small++) grow = i; }
    const struct { int art; const char *name; int64_t cost; } T[TRAY] = {{I_CANNERY, "Fish factory", COST_CANNERY}, {I_ROAD, "Road", 0}, {I_LORRY, "Lorry", COST_LORRY}, {I_BIGGER, "Bigger factory", COST_BIGGER}, {I_BOAT, "Fishing boat", COST_BOAT}, {I_WHEAT, "Wheat, 20 t", WHEAT_LOAD * 35}, {I_FISH, "Fish goes first to", 0}};
    const float step = 128 * k, x0 = W / 2 - step * (TRAY - 1) / 2; keep_clear(p, x0 - 60 * k, y - 34 * k, x0 + step * (TRAY - 1) + 60 * k, y + 74 * k, 1);
    for (int i = 0; i < TRAY; i++) { const float x = x0 + step * (float)i; const int in = u->tool == TOOL_BUILD && over(p, x - step * .46f, y - 30 * k, x + step * .46f, y + 68 * k); const int need = (i == T_LORRY && !works) || (i == T_BIGGER && !small), poor = c->cash < T[i].cost, on = (i == T_CANNERY && u->plan == PLAN_CANNERY) || (i == T_ROAD && u->plan == PLAN_ROAD) || (i == T_LORRY && u->plan == PLAN_LORRY) || (i == T_BIGGER && u->plan == PLAN_BIGGER) || (i == T_FISH && c->cannery_first);
        if (need || poor) dim(p, x - 14 * k, y - 14 * k, x + 14 * k, y + 14 * k, 22 * k, .24f, 1), disc(p, x, y, 25 * k, 1.8f * k, WHITE, .8f), icon(p, T[i].art, x, y, 27, WHITE, .85f, 1); else knob(p, x, y, 25, T[i].art, 27, warm(p, D_TRAY + i, in), on); say(p, F_BOLD, 15, x, y + 48 * k, MIDDLE, WHITE, 1, "%s", T[i].name); char m[32];
        if (need) say(p, F_TEXT, 14, x, y + 67 * k, MIDDLE, WHITE, .95f, "needs a %sfactory", works ? "small " : ""); else if (poor) say(p, F_TEXT, 14, x, y + 67 * k, MIDDLE, WHITE, .95f, "%s short", dollars(m, (double)(T[i].cost - c->cash))); else say(p, F_TEXT, 14, x, y + 67 * k, MIDDLE, WHITE, .95f, "%s", i == T_ROAD ? "$60 a metre" : i == T_FISH ? c->cannery_first ? "the fish factory" : "the people" : dollars(m, (double)T[i].cost));
        if (!in || !p->f->click || need || poor) continue;
        if (i == T_CANNERY) { plan(p, PLAN_CANNERY); if (!works && u->plan) { find(p); if (u->spots > 0) look_at(p, u->spot[0].x, u->spot[0].z, 260); } } else if (i == T_ROAD) plan(p, PLAN_ROAD); else if (i == T_LORRY) { if (works == 1) order(p, DO_LORRY, (uint32_t)one, 0, 0, 0, 0); else plan(p, PLAN_LORRY); } else if (i == T_BIGGER) { if (small == 1) order(p, DO_BIGGER, (uint32_t)grow, 0, 0, 0, 0); else plan(p, PLAN_BIGGER); } else if (i == T_BOAT) order(p, DO_BOAT, 0, 0, 0, 0, 0); else if (i == T_WHEAT) order(p, DO_WHEAT, 0, 0, 0, 0, 0); else order(p, DO_FIRST, !c->cannery_first, 0, 0, 0, 0); }
    p->a = a;
}
static void tip(Pen *p, const char *what) { const float w = wide(p, F_BOLD, 17, what) / 2 + 14 * p->k; say(p, F_BOLD, 17, clampf(p->f->x, w, p->f->w - w), fmaxf(p->f->y - 28 * p->k, 24 * p->k), MIDDLE, WHITE, 1, "%s", what); } // a few words beside the mouse, kept on the screen
static void pointing(Pen *p, float y) { // putting something down where the mouse is
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; const Face *f = p->f; const float k = p->k, H = f->h, W = f->w; if (u->tool != TOOL_BUILD) { u->plan = PLAN_NONE; return; } if (u->plan == PLAN_NONE) return;
    static const char *const WHY[] = {"", "Too close to the water", "Too steep here", "Something is in the way", "That blocks a road", "Too far from any road"}; float hit[3]; const int free = !(p->d->hot & HOT_HAND), ok = free && cam_pick(s, (f->x - W / 2) / (H / 2), (H / 2 - f->y) / (H / 2), hit) && ground_at(s, hit[0], hit[2]) > .3f; char m[32]; const char *what = "";
    if (free) p->d->hot |= HOT_AIM;
    if (u->plan == PLAN_CANNERY) { find(p); what = u->spots > 0 ? "Pick a sign, or click anywhere else" : "Click where the fish factory should stand"; u->reach = ok || u->reach > 1.5f; for (int i = 0; ok && i < u->spots; i++) if (hyp(u->spot[i].x - hit[0], u->spot[i].z - hit[2]) < 22) hit[0] = u->spot[i].x, hit[2] = u->spot[i].z; if (ok) { u->ghost[0] = hit[0]; u->ghost[1] = hit[2]; u->ghost_why = lay_site(s, hit[0], hit[2], &u->ghost[2]); if (u->ghost_why) tip(p, WHY[u->ghost_why]);
            else if (f->click) { put_cannery(p, hit[0], hit[2]); return; } } }
    else if (u->plan == PLAN_LORRY || u->plan == PLAN_BIGGER) what = u->plan == PLAN_LORRY ? "Click the factory it should drive for" : "Click the factory to make bigger";
    else { if (u->works < WORKS && c->works[u->works].linked) { u->tool = TOOL_NONE; u->plan = PLAN_NONE; return; } // the lorries can go: watch them
        if (u->works == WORKS) { what = "Click where the road starts"; if (ok) { p->d->mark[0] = hit[0]; p->d->mark[1] = hit[2]; p->d->mark[2] = 3; p->d->mark[3] = 1; if (f->click) u->ghost[0] = hit[0], u->ghost[1] = hit[2], u->works = WORKS + 1, u->sought[0] = 1e9f; } }
        else { what = u->works < WORKS && c->nroad && c->road[c->nroad - 1].works == u->works ? "Go on until it meets another road" : u->works < WORKS ? "Click the harbour, or any road on the way" : "Click where the road should go"; const Order o = {DO_ROAD, u->works < WORKS ? u->works : WORKS, ok ? hit[0] : 0, ok ? hit[2] : 0, u->ghost[0], u->ghost[1]}; u->rest -= f->dt;
            if (!ok) u->way.n = 0; else if (hyp(hit[0] - u->sought[0], hit[2] - u->sought[1]) > 2 && (u->rest < 0 || f->click)) { u->rest = .05f; u->sought[0] = hit[0]; u->sought[1] = hit[2]; u->way_why = lay_find(s, &o, &u->way, &u->way_long); }
            const double cost = (double)u->way_long * COST_ROAD; if (ok && u->way_why) tip(p, u->way_why == SITE_FAR ? "Too far for one road" : WHY[u->way_why]); else if (ok && u->way.n) { char t[96]; snprintf(t, sizeof t, "%.0f m · %s%s", u->way_long, dollars(m, cost), cost > c->cash ? ", too much" : u->way.joined ? " · joins the road" : " · meets no road yet"); tip(p, t); }
            if (ok && f->click && !u->way_why && u->way.n) { p->d->order = o; u->sought[0] = 1e9f; u->way.n = 0; u->rest = .1f; if (u->works > WORKS && cost <= c->cash) u->works = WORKS; } } }
    say(p, F_BIG, 22, W / 2, y - 52 * k, MIDDLE, WHITE, 1, "%s", what);
}
static void ask(Pen *p) { // the first hard choice
    const Play *c = &p->s->world.play; if (c->asked != 1 || p->u->tool == TOOL_BUILD) return; const float k = p->k, W = p->f->w, y = p->f->h * .34f; char m[32], w[64]; snprintf(w, sizeof w, "Buy wheat · %s", dollars(m, WHEAT_LOAD * 35.)); const int left = (int)play_wheat_days(p->s);
    dim(p, W / 2 - 230 * k, y - 20 * k, W / 2 + 230 * k, y + 80 * k, 60 * k, .30f, 1); say(p, F_BIG, 32, W / 2, y, MIDDLE, WHITE, 1, left > 0 ? "Bread for %d more day%s" : "The bread is gone", left, left == 1 ? "" : "s"); say(p, F_TEXT, 17, W / 2, y + 30 * k, MIDDLE, WHITE, 1, "Fish can feed your people or fill your cans. Who gets it first?");
    const char *const B[3] = {"The people", "The fish factory", w}; float all = 28 * k; for (int i = 0; i < 3; i++) all += wide(p, F_BOLD, 18, B[i]) + 44 * k; float x = W / 2 - all / 2; keep_clear(p, x - 10 * k, y - 34 * k, x + all + 10 * k, y + 104 * k, 1); for (int i = 0; i < 3; i++) if (pill(p, D_ASK + i, &x, y + 72 * k, B[i], i == 2)) { if (i == 2) order(p, DO_WHEAT, 0, 0, 0, 0, 0); else order(p, DO_FIRST, (uint32_t)i, 0, 0, 0, 0); }
}
void desk(void *pen, int part, float y) { // part 0: before the names on the world, 1: those names, 2: after them. y: where the tools are
    Pen *p = pen; const float cx = p->f->w / 2 - 45 * p->k; if (!p->s->world.play.made || p->a < .01f) { if (part == 2) p->u->plan = PLAN_NONE; return; }
    if (part == 0) { purse(p); goal(p, cx); news(p, cx); tray(p, y - 138 * p->k); ask(p); } else if (part == 1) signs(p); else pointing(p, y - 138 * p->k);
}

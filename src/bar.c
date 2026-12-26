// What is always there: how your country does, the day and the treasury, and six buttons for everything else. Pages open between them.
#include "flags.h"
#include "countries.h"
#include "home.h"
enum { B_BUILD, B_HAVE, B_MARKET, B_MOVE, B_TOWN, B_WORLD, BUTTONS };
enum { W_BAR = 800 }; // which numbers in Ui.warm: two for each button, then the rest
_Static_assert(W_BAR + 26 <= sizeof ((Ui *)0)->warm / sizeof(float), "too few numbers for the bar");
static void order(Pen *p, uint32_t what, uint32_t who) { p->d->order = (Order){what, who, 0, 0, 0, 0}; }

static void country(Pen *p) { // your flag, your place in the world and what each of you makes. A click opens the ranking
    const State *s = p->s; Ui *u = p->u; const float k = p->k; char place[16], each[24], more[96]; nth(place, (int)s->world.earth.n.place); commas(each, (int64_t)u->shown_gdp); snprintf(more, sizeof more, "%s of %d  ·  $%s each", place, NATIONS, each);
    const float x = 28 * k, w = 74 * k + fmaxf(wide(p, F_BIG, 30, "Zanzibar"), wide(p, F_BOLD, 17, more)); const int in = over(p, x - 8 * k, 16 * k, x + w + 10 * k, 80 * k); const float g = warm(p, W_BAR + 12, in);
    flag(p, 0, x + 28 * k, 44 * k, (56 + 3 * g) * k, 1); say(p, F_BIG, 30, x + 72 * k, 44 * k, LEFT, WHITE, 1, "Zanzibar"); const float l = say(p, F_BOLD, 17, x + 72 * k, 69 * k, LEFT, WHITE, 1, "%s", more); if (g > .01f) round_box(p, x + 72 * k, 75 * k, x + 72 * k + l * g, 77 * k, k, 0, RED, g);
    keep_clear(p, 0, 0, x + w + 14 * k, 88 * k, 1); if (in && p->f->click) u->tool = u->tool == TOOL_RANK ? TOOL_NONE : TOOL_RANK;
}
static int small(Pen *p, int id, float x, float y, int art, int on) { // a small round button
    const float k = p->k, r = 19 * k; const int in = over(p, x - r - 2 * k, y - r - 5 * k, x + r + 2 * k, y + r + 5 * k); knob(p, x, y, 18, art, 19, warm(p, id, in), (float)on); return in && p->f->click;
}
static void purse(Pen *p) { // the day, how fast it goes, and your money
    const Play *c = &p->s->world.play; Ui *u = p->u; const float k = p->k, y = 55 * k, x1 = p->f->w - 20 * k; char m[32], day[24]; const float cash = (float)(c->cash / 100.); u->cash_age += p->f->dt;
    if (u->open < 1 || u->cash_age > 4 || fabsf(u->shown_cash - cash) >= 1000) u->shown_cash = cash, u->cash_age = 0; // wages and shops move it every hour: small changes wait and come together, a payment shows at once
    dollars(m, u->shown_cash * 100.); snprintf(day, sizeof day, "%s%u", c->speed ? "Day " : "Paused · day ", c->tick / DAY + 1); const float left = x1 - fmaxf(wide(p, F_BIG, 30, m), 150 * k) - 34 * k; say(p, F_BIG, 30, x1 - 6 * k, 44 * k, RIGHT, c->cash < 0 ? LOSS : WHITE, 1, "%s", m); say(p, F_BOLD, 17, x1 - 6 * k, 69 * k, RIGHT, WHITE, 1, "Treasury"); { const int in = over(p, left + 8 * k, 6 * k, p->f->w, 80 * k); const float g = warm(p, W_PURSE, in); if (g > .01f) round_box(p, x1 - 6 * k - wide(p, F_BOLD, 17, "Treasury"), 75 * k, x1 - 6 * k, 77.5f * k, k, 0, WHITE, g); if (in && p->f->click) u->tool = u->tool == TOOL_PURSE ? TOOL_NONE : TOOL_PURSE; } (void)y;
    const int fast = small(p, W_BAR + 14, left - 19 * k, 44 * k, I_FASTER, c->speed > 1), stop = small(p, W_BAR + 13, left - 63 * k, 44 * k, c->speed ? I_PAUSE : I_PLAY, !c->speed); say(p, F_BIG, 20, left - 98 * k, 51 * k, RIGHT, WHITE, 1, "%s", day);
    keep_clear(p, left - 190 * k, 0, p->f->w, 88 * k, 1); if (stop || p->f->key == KEY_PAUSE) order(p, DO_SPEED, c->speed ? 0 : 1); if (fast || p->f->key == KEY_FASTER) order(p, DO_SPEED, c->speed == 1 ? 2 : c->speed == 2 ? 4 : 1);
}
static int dock(Pen *p, const int art[], const char *const name[], const int on[], const int dot[], const int is[], int n) { // round buttons with their names. Returns the one that was clicked, or -1
    const float k = p->k, H = p->f->h, y = H - 72 * k, r = 33 * k; int many = 0, hit = -1; for (int i = 0; i < n; i++) many += is[i]; float x = p->f->w / 2 - 54 * k * (float)(many - 1); keep_clear(p, x - 54 * k, H - 116 * k, x + 108 * k * ((float)many - .5f), H, 1);
    for (int i = 0; i < n; i++) { if (!is[i]) continue; const int in = over(p, x - 50 * k, y - r - 5 * k, x + 50 * k, H - 6 * k); const float g = warm(p, W_BAR + i * 2, in), o = warm(p, W_BAR + i * 2 + 1, on[i]); knob(p, x, y, 33, art[i], 35, g, o); say(p, F_BIG, 17, x, H - 14 * k, MIDDLE, WHITE, 1, "%s", name[i]);
        if (dot[i] && !on[i]) disc(p, x + r * .74f, y - r * .74f, 8 * k, 0, WHITE, 1), disc(p, x + r * .74f, y - r * .74f, 5.6f * k, 0, dot[i] > 1 ? RED : 0x1f6fc8, 1); if (in && p->f->click) hit = i; x += 108 * k; }
    return hit;
}
static void corner(Pen *p, int paid) { // the few that are not about the country
    const float k = p->k, H = p->f->h, x1 = p->f->w - 20 * k, y = H - 45 * k; Ui *u = p->u; const int n = !paid ? 1 : p->s->world.play.made ? 4 : 3; const float x0 = x1 - (12 + 42 * (float)n) * k; float x = x0 + 27 * k; keep_clear(p, x0, H - 72 * k, x1, H, 1); const char *what = NULL; float at = 0;
    static const struct { int art; uint32_t tool; const char *name; } C[4] = {{I_FLAG, TOOL_SURE, "War map: who holds which land"}, {I_SURVEY, TOOL_SURVEY, "Look underground"}, {I_WALK, TOOL_WALK, "Walk around"}, {I_MENU, TOOL_MENU, "Menu"}}; for (int i = 4 - n; i < 4; i++) { const int hit = small(p, i ? W_BAR + 14 + i : W_ARMY + 30, x, y, C[i].art, i ? u->tool == C[i].tool : (int)u->front); if (hit && !i) u->front ^= 1, u->tool = TOOL_NONE, u->look = 0; else if (hit) u->tool = u->tool == C[i].tool ? TOOL_NONE : C[i].tool; if (u->warm[i ? W_BAR + 14 + i : W_ARMY + 30] > .5f) what = C[i].name, at = x; x += 42 * k; }
    if (what) { const float w = wide(p, F_BOLD, 14, what), xr = fminf(at + w / 2 + 12 * k, x1); say(p, F_BOLD, 14, xr - w / 2 - 12 * k, H - 89 * k, MIDDLE, TEXT, 1, "%s", what); }
}
void bar(void *pen, float in) {
    Pen *p = pen; const State *s = p->s; Ui *u = p->u; if (in < .01f) return; const float was = p->a; p->a = in; p->plain = 0; const Play *c = &s->world.play; const int yours = c->made, paid = !yours || c->sold > 0; int deal; const int next = yours ? desk_serves(deals_aim(s, &deal)) : -1;
    if (!yours) { static const char *const NAME[] = {"Go home", "Islands"}; const int hit = dock(p, (int[]){I_HOUSE, I_WORLDS}, NAME, (int[]){1, u->tool == TOOL_WORLDS}, (int[]){0, 0}, (int[]){1, 1}, 2); if (hit == 0) ui_home(u); if (hit == 1) u->tool = u->tool == TOOL_WORLDS ? TOOL_NONE : TOOL_WORLDS; corner(p, 1); p->plain = 0; p->a = was; return; }
    country(p); purse(p); const uint32_t shows = c->open | play_opens(s), fresh = c->fresh; int is[BUTTONS] = {1, 1, paid || deals_open(s), desk_has(shows, LOGISTICS), 1, 1}, on[BUTTONS] = {0}, dot[BUTTONS] = {0}; const int build = u->tool == TOOL_BUILD, d = (int)u->drawer;
    on[B_BUILD] = build && (d == INDUSTRY || d == ENERGY); on[B_MOVE] = build && d == LOGISTICS; on[B_TOWN] = build && d == YOUR_TOWN; on[B_MARKET] = u->tool == TOOL_ORDERS; on[B_HAVE] = u->tool == TOOL_GOODS || u->tool == TOOL_PURSE; on[B_WORLD] = u->tool == TOOL_RANK || u->tool == TOOL_TRADE || u->tool == TOOL_WAR;
    dot[B_BUILD] = next == INDUSTRY || next == ENERGY ? 2 : desk_has(fresh, INDUSTRY) || desk_has(fresh, ENERGY); dot[B_MOVE] = next == LOGISTICS ? 2 : desk_has(fresh, LOGISTICS); dot[B_TOWN] = next == YOUR_TOWN ? 2 : desk_has(fresh, YOUR_TOWN); dot[B_MARKET] = deals_call(s) ? 2 : 0; // red: what you need next lies in there. Blue: something new
    const int hit = dock(p, (int[]){I_BUILD, I_STORE, I_TRADE, I_LORRY, I_PEOPLE, I_EARTH}, (const char *const[]){"Build", "Inventory", "Buy & sell", "Transport", "People", "World"}, on, dot, is, BUTTONS);
    if (hit >= 0) { u->plan = PLAN_NONE; if (on[hit]) u->tool = TOOL_NONE; else if (hit == B_MARKET) { orders_open(u, -1); } else if (hit == B_HAVE) u->tool = TOOL_GOODS; else if (hit == B_WORLD) u->tool = TOOL_RANK; else u->tool = TOOL_BUILD, u->rest = 0, u->cards = 0, u->drawer = hit == B_MOVE ? LOGISTICS : hit == B_TOWN ? YOUR_TOWN : next == ENERGY ? ENERGY : INDUSTRY; }
    corner(p, paid); p->plain = 0; p->a = was;
}

// What is always there: how your country does, the day and the treasury, and five buttons for everything else. Pages open between them.
#include "flags.h"
#include "countries.h"
#include "home.h"
enum { B_BUILD, B_MARKET, B_MOVE, B_TOWN, B_WORLD, BUTTONS };
enum { W_BAR = 800 }; // which numbers in Ui.warm: two for each button, then the rest
_Static_assert(W_BAR + 26 <= sizeof ((Ui *)0)->warm / sizeof(float), "too few numbers for the bar");
static void order(Pen *p, uint32_t what, uint32_t who) { p->d->order = (Order){what, who, 0, 0, 0, 0}; }
static float right_of(Pen *p, float x) { round_box(p, x + 16 * p->k, 34 * p->k, x + 17.2f * p->k, 62 * p->k, .5f * p->k, 0, RULE, 1); return x + 33 * p->k; } // a thin line between two things

static void country(Pen *p) { // your flag, your place in the world and what each of you makes. A click opens the ranking
    const State *s = p->s; Ui *u = p->u; const float k = p->k, y = 55 * k; char place[16], of[24], each[24], money[32]; nth(place, (int)s->world.earth.n.place); snprintf(of, sizeof of, "of %d", NATIONS); snprintf(money, sizeof money, "$%s", commas(each, (int64_t)u->shown_gdp));
    const float x0 = 20 * k, w = 14 * k + 45 * k + 13 * k + wide(p, F_BIG, 20, place) + 6 * k + wide(p, F_TEXT, 16, of) + 33 * k + wide(p, F_BIG, 20, money) + 6 * k + wide(p, F_TEXT, 16, "per person") + 20 * k; card(p, x0, 18 * k, x0 + w, 78 * k, 18); const int in = over(p, x0, 18 * k, x0 + w, 78 * k); const float g = warm(p, W_BAR + 12, in);
    if (g > .01f) round_box(p, x0, 18 * k, x0 + w, 78 * k, 18 * k, 2 * k, PICK, g); flag(p, 0, x0 + 14 * k + 22.5f * k, 48 * k, 45 * k, 1); float x = x0 + 72 * k; x += say(p, F_BIG, 20, x, y, LEFT, TEXT, 1, "%s", place) + 6 * k; x += say(p, F_TEXT, 16, x, y, LEFT, FAINT, 1, "%s", of); x = right_of(p, x); x += say(p, F_BIG, 20, x, y, LEFT, TEXT, 1, "%s", money) + 6 * k; say(p, F_TEXT, 16, x, y, LEFT, FAINT, 1, "per person");
    if (in && p->f->click) u->tool = u->tool == TOOL_RANK ? TOOL_NONE : TOOL_RANK;
}
static int small(Pen *p, int id, float x, float y, int art, int on) { // a small round button on a card
    const float k = p->k, r = 17 * k; const int in = over(p, x - r - 2 * k, y - r - 5 * k, x + r + 2 * k, y + r + 5 * k); const float g = warm(p, id, in); disc(p, x, y, r + g * k, 0, on ? PICK : INSET, 1); if (!on) disc(p, x, y, r + g * k, 1.5f * k, PICK, g); icon(p, art, x, y, 17, on ? WHITE : TEXT, 1, 1); return in && p->f->click;
}
static void purse(Pen *p) { // the day, how fast it goes, and your money
    const Play *c = &p->s->world.play; Ui *u = p->u; const float k = p->k, y = 55 * k, x1 = p->f->w - 20 * k; char m[32], day[24]; const float cash = (float)(c->cash / 100.); u->cash_age += p->f->dt;
    if (u->open < 1 || u->cash_age > 4 || fabsf(u->shown_cash - cash) >= 1000) u->shown_cash = cash, u->cash_age = 0; // wages and shops move it every hour: small changes wait and come together, a payment shows at once
    dollars(m, u->shown_cash * 100.); snprintf(day, sizeof day, "%s%u", c->speed ? "Day " : "Paused · day ", c->tick / DAY + 1); const float wm = wide(p, F_BIG, 23, m), wt = wide(p, F_TEXT, 16, "Treasury"), wd = wide(p, F_TEXT, 16, day), w = 14 * k + 80 * k + wd + 33 * k + wt + 9 * k + wm + 20 * k, x0 = x1 - w; card(p, x0, 18 * k, x1, 78 * k, 18);
    const int stop = small(p, W_BAR + 13, x0 + 31 * k, 48 * k, c->speed ? I_PAUSE : I_PLAY, !c->speed), fast = small(p, W_BAR + 14, x0 + 69 * k, 48 * k, I_FASTER, c->speed > 1); float x = x0 + 96 * k; x += say(p, F_TEXT, 16, x, y, LEFT, FAINT, 1, "%s", day); x = right_of(p, x); say(p, F_TEXT, 16, x, y, LEFT, FAINT, 1, "Treasury"); say(p, F_BIG, 23, x1 - 20 * k, y + 1 * k, RIGHT, c->cash < 0 ? LOSS : TEXT, 1, "%s", m);
    if (stop || p->f->key == KEY_PAUSE) order(p, DO_SPEED, c->speed ? 0 : 1); if (fast || p->f->key == KEY_FASTER) order(p, DO_SPEED, c->speed == 1 ? 2 : c->speed == 2 ? 4 : 1);
}
static int dock(Pen *p, const int art[], const char *const name[], const int on[], const int dot[], const int is[], int n) { // big pictures with their names. Returns the one that was clicked, or -1
    const float k = p->k, H = p->f->h; int many = 0, hit = -1; for (int i = 0; i < n; i++) many += is[i]; const float w = (24 + 104 * (float)many + 4 * (float)(many - 1)) * k; float x = p->f->w / 2 - w / 2; card(p, x, H - 110 * k, x + w, H - 18 * k, 18); x += 12 * k;
    for (int i = 0; i < n; i++) { if (!is[i]) continue; const float y = H - 104 * k; const int in = over(p, x, y, x + 104 * k, y + 80 * k); const float g = warm(p, W_BAR + i * 2, in), o = warm(p, W_BAR + i * 2 + 1, on[i]); round_box(p, x, y, x + 104 * k, y + 80 * k, 14 * k, 0, INSET, fmaxf(g * .6f, o)); if (o > .01f) round_box(p, x + 34 * k, y + 74.5f * k, x + 70 * k, y + 77.5f * k, 1.5f * k, 0, PICK, o);
        mini(p, portrait(art[i]), x + 52 * k, y + (28 - 2 * g) * k, (59 + 6 * g) * k, 1); say(p, F_BOLD, 15, x + 52 * k, y + 69 * k, MIDDLE, TEXT, 1, "%s", name[i]); if (dot[i] && !on[i]) disc(p, x + 84 * k, y + 12 * k, 5 * k, 0, dot[i] > 1 ? LOSS : PICK, 1); if (in && p->f->click) hit = i; x += 108 * k; }
    return hit;
}
static void corner(Pen *p, int paid) { // the few that are not about the country
    const float k = p->k, H = p->f->h, x1 = p->f->w - 20 * k, y = H - 45 * k; Ui *u = p->u; const int n = paid ? 3 : 1; const float x0 = x1 - (12 + 42 * (float)n) * k; card(p, x0, H - 72 * k, x1, H - 18 * k, 16); float x = x0 + 27 * k; const char *what = NULL; float at = 0;
    static const struct { int art; uint32_t tool; const char *name; } C[3] = {{I_SURVEY, TOOL_SURVEY, "Look underground"}, {I_WALK, TOOL_WALK, "Walk around"}, {I_MENU, TOOL_MENU, "Menu"}}; for (int i = 3 - n; i < 3; i++) { const int hit = small(p, W_BAR + 15 + i, x, y, C[i].art, u->tool == C[i].tool); if (hit) u->tool = u->tool == C[i].tool ? TOOL_NONE : C[i].tool; if (u->warm[W_BAR + 15 + i] > .5f) what = C[i].name, at = x; x += 42 * k; }
    if (what) { const float w = wide(p, F_BOLD, 14, what), xr = fminf(at + w / 2 + 12 * k, x1); card(p, xr - w - 24 * k, H - 108 * k, xr, H - 80 * k, 9); say(p, F_BOLD, 14, xr - w / 2 - 12 * k, H - 89 * k, MIDDLE, TEXT, 1, "%s", what); }
}
void bar(void *pen, float in) {
    Pen *p = pen; const State *s = p->s; Ui *u = p->u; if (in < .01f) return; const float was = p->a; p->a = in; p->plain = 1; const Play *c = &s->world.play; const int yours = c->made, paid = !yours || c->sold > 0; int deal; const int next = yours ? desk_serves(deals_aim(s, &deal)) : -1;
    if (!yours) { static const char *const NAME[] = {"Islands", "Earth"}; const int hit = dock(p, (int[]){I_PORT, I_HOUSE}, NAME, (int[]){u->tool == TOOL_WORLDS, 0}, (int[]){0, 0}, (int[]){1, 1}, 2); if (hit == 0) u->tool = u->tool == TOOL_WORLDS ? TOOL_NONE : TOOL_WORLDS; if (hit == 1) p->d->globe = 1; corner(p, 1); p->plain = 0; p->a = was; return; }
    country(p); purse(p); const uint32_t shows = c->open | play_opens(s), fresh = c->fresh; int is[BUTTONS] = {1, paid || deals_open(s), desk_has(shows, LOGISTICS), 1, 1}, on[BUTTONS] = {0}, dot[BUTTONS] = {0}; const int build = u->tool == TOOL_BUILD, d = (int)u->drawer;
    on[B_BUILD] = build && (d == INDUSTRY || d == ENERGY); on[B_MOVE] = build && d == LOGISTICS; on[B_TOWN] = build && d == YOUR_TOWN; on[B_MARKET] = u->tool == TOOL_ORDERS; on[B_WORLD] = u->tool == TOOL_RANK || u->tool == TOOL_TRADE;
    dot[B_BUILD] = next == INDUSTRY || next == ENERGY ? 2 : desk_has(fresh, INDUSTRY) || desk_has(fresh, ENERGY); dot[B_MOVE] = next == LOGISTICS ? 2 : desk_has(fresh, LOGISTICS); dot[B_TOWN] = next == YOUR_TOWN ? 2 : desk_has(fresh, YOUR_TOWN); dot[B_MARKET] = deals_call(s) ? 2 : 0; // red: what you need next lies in there. Blue: something new
    const int hit = dock(p, (int[]){I_CRANE, -18, I_TRAIN, I_SCHOOL, I_HOUSE}, (const char *const[]){"Build", "Market", "Transport", "People", "World"}, on, dot, is, BUTTONS);
    if (hit >= 0) { u->plan = PLAN_NONE; if (on[hit]) u->tool = TOOL_NONE; else if (hit == B_MARKET) { orders_open(u, -1); u->page = !deals_call(s); } else if (hit == B_WORLD) u->tool = TOOL_RANK; else u->tool = TOOL_BUILD, u->rest = 0, u->cards = 0, u->drawer = hit == B_MOVE ? LOGISTICS : hit == B_TOWN ? YOUR_TOWN : next == ENERGY ? ENERGY : INDUSTRY; }
    corner(p, paid); p->plain = 0; p->a = was;
}

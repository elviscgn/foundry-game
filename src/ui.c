// The menus, drawn straight onto the world: no boxes, white letters, thin lines, one red. The country's own are in desk.c.
#include "pen.h"
#include "home.h"

static void dims_first(Pen *p, uint32_t *from) { // darker ground goes under every letter of the same layer
    static Quad late[QUADS]; uint32_t n = *from, m = 0; for (uint32_t i = *from; i < p->d->n; i++) if (p->q[i].kind == Q_DIM) p->q[n++] = p->q[i]; else late[m++] = p->q[i];
    memcpy(p->q + n, late, m * sizeof *late); *from = p->d->n;
}
static const char *tonnes(char out[40], double t) { char c[24]; if (t >= 1e6) snprintf(out, 40, "%.1f million tonnes", t / 1e6); else snprintf(out, 40, "%s tonnes", commas(c, t)); return out; }
static int tool(Pen *p, int id, float x, float y, int art, const char *name, const char *key, int on) {
    const float k = p->k, r = 27 * k; const int in = over(p, x - r * 1.4f, y - r * 1.2f, x + r * 1.4f, y + r + 30 * k); const float w = warm(p, W_TOOL + id, in), o = warm(p, W_TOOL + 4 + id, on), e = r * .76f;
    knob(p, x, y, 27, art, 28, w, o); disc(p, x + e, y - e, 9.5f * k, 0, NAVY, 1); p->plain = 1; say(p, F_BOLD, 12, x + e, y - e + 4.3f * k, MIDDLE, WHITE, 1, "%s", key); p->plain = 0;
    say(p, F_BOLD, 15, x, y + r + 24 * k, MIDDLE, WHITE, 1, "%s", name); return in && p->f->click;
}
static void places(Pen *p) {
    const Town *t = &p->s->town; char held[80]; if (p->a < .01f) return;
    if (t->port.half > 0) label(p, W_PLACE, t->port.x - t->port.ax * t->port.half * .22f - t->port.ox * 11, t->port.y + 26, t->port.z - t->port.az * t->port.half * .22f - t->port.oz * 11, 210, WHITE, I_PORT, "Port", desk_port(p->s, held), 0, 1);
    if (t->mine.half > 0) label(p, W_PLACE + 3, t->mine.x - t->mine.ox * 16, t->mine.y + 16, t->mine.z - t->mine.oz * 16, 130, WHITE, I_MINE, "Mine", NULL, 0, 1);
    if (t->hall.x || t->hall.z) label(p, W_PLACE + 6, t->hall.x, ground_at(p->s, t->hall.x, t->hall.z) + 13, t->hall.z, 110, WHITE, I_HOUSE, "Your house", NULL, 0, 1);
    if (t->light.x || t->light.z) label(p, W_PLACE + 9, t->light.x, ground_at(p->s, t->light.x, t->light.z) + 19, t->light.z, 130, WHITE, I_LIGHT, "Lighthouse", NULL, 0, 1);
    if (p->s->world.kind == LAND_ZANZIBAR) for (int i = 0; i < VILLAGES; i++) if (t->village[i].x || t->village[i].z) { const Food *f = &p->s->world.food; const int fed = f->stock[i] > 0, soon = f->van[i].doing == TO_VILLAGE || f->van[i].doing == AT_VILLAGE; label(p, W_VILLAGE + i * 3, t->village[i].x, ground_at(p->s, t->village[i].x, t->village[i].z) + 7, t->village[i].z, 190, fed || !p->s->world.play.made ? WHITE : RED, I_NONE, HOME_VILLAGE[i].name, !p->s->world.play.made ? NULL : fed ? "Has fish" : soon ? "Fish is coming" : "Hungry", 0, 1); }
}

// ---- survey: what lies underground ----
static void survey(Pen *p) {
    const State *s = p->s; const float k = p->k, H = p->f->h; const float a = p->a; p->a *= ramp(.35f, .9f, p->u->survey); if (p->a < .01f) { p->a = a; return; }
    double all[NMAT] = {0}; int order[VEINS]; for (int i = 0; i < s->nveins; i++) { all[s->veins[i].mat] += s->veins[i].tons; int j = i; while (j && s->veins[order[j - 1]].tons < s->veins[i].tons) { order[j] = order[j - 1]; j--; } order[j] = i; } // the biggest get their name first
    keep_clear(p, 0, H - 170 * k, 330 * k, H, 1);
    for (int i = 0; i < s->nveins; i++) { float at[2]; if (cam_point(p->v, s->veins[i].x, ground_at(s, s->veins[i].x, s->veins[i].z) + 1, s->veins[i].z, at)) { float x = p->f->w / 2 + at[0] * H / 2, y = H / 2 - at[1] * H / 2; keep_clear(p, x - 3 * k, y - 60 * k, x + 3 * k, y + 5 * k, -(W_VEIN + i * 3)); } } // no name in front of another one's line
    for (int e = 0; e < s->nveins; e++) { const int i = order[e]; const Vein *v = &s->veins[i]; char more[80], t[40]; snprintf(more, sizeof more, "%s, %.0f m down", tonnes(t, v->tons), v->top); if (v->top < 1.5f) snprintf(more, sizeof more, "%s, at the surface", tonnes(t, v->tons));
        float in = label(p, W_VEIN + i * 3, v->x, ground_at(s, v->x, v->z) + 1, v->z, fmaxf(v->r * 4.2f, 150), SHINE[v->mat - IRON], I_NONE, MAT_NAME[v->mat], more, 1, hyp(v->x - p->u->from[0], v->z - p->u->from[1]) < p->u->reach * .96f); if (in > 0) { p->d->mark[0] = v->x; p->d->mark[1] = v->z; p->d->mark[2] = v->r * 1.25f; p->d->mark[3] = in; } }
    const int any = s->nveins > 0; float y = H - (any ? 118 : 86) * k; say(p, F_BOLD, 15, 30 * k, y, LEFT, WHITE, .92f, "Under this island"); if (!any) say(p, F_BIG, 24, 30 * k, y + 29 * k, LEFT, WHITE, 1, "Nothing to mine"), say(p, F_TEXT, 15, 30 * k, y + 54 * k, LEFT, WHITE, .95f, "Your ore has to come by ship"); for (int m = IRON; any && m <= COAL; m++) { char t[40]; y += 28 * k; disc(p, 36 * k, y - 5.5f * k, 6 * k, all[m] > 0 ? 0 : 1.5f * k, SHINE[m - IRON], all[m] > 0 ? 1 : .8f); float w = say(p, F_BIG, 18, 52 * k, y, LEFT, WHITE, all[m] > 0 ? 1 : .8f, "%s", MAT_NAME[m]); say(p, F_TEXT, 15, 62 * k + w, y, LEFT, WHITE, .9f, "%s", all[m] > 0 ? tonnes(t, all[m]) : "none here"); }
    p->a = a;
}

// ---- picking another island ----
static void worlds(Pen *p) {
    State *s = p->s; Ui *u = p->u; const Face *f = p->f; const float k = p->k, W = f->w, H = f->h, M = fminf(W * .50f, H * .68f), cx = W * .68f, cy = H * .39f, a = p->a; if (u->worlds < .01f) return;
    p->a = 1; quad(p, Q_BLUR, 0, 0, W, H, NAVY, u->worlds)->p = 1; p->a = u->worlds; const int ready = u->worlds > .5f; if (ready) p->d->hot |= HOT_COVER; if (u->worlds > .995f && !u->leave) p->d->hot |= HOT_STILL; // nothing behind it can be clicked, and soon it is not even drawn again
    if (f->key == KEY_UP) u->kind = (u->kind + LANDS - 1) % LANDS;
    if (f->key == KEY_DOWN) u->kind = (u->kind + 1) % LANDS;
    // The list.
    const float x = 60 * k, step = 58 * k, y0 = H / 2 - step * 3 + 30 * k, slide = (1 - u->worlds) * -30 * k; say(p, F_BOLD, 16, x + slide, y0 - 64 * k, LEFT, WHITE, .85f, "Where to?");
    for (int n = 0; n < LANDS; n++) { const float y = y0 + n * step; const int i = (n + LAND_ZANZIBAR) % LANDS, on = u->kind == (uint32_t)i, // home comes first
        in = over(p, 0, y - 40 * k, x + 380 * k, y + 17 * k); const float o = warm(p, W_LAND + i * 2, on), w = warm(p, W_LAND + i * 2 + 1, in); if (in && f->click) u->kind = (uint32_t)i;
        round_box(p, x + slide, y - 25 * k, x + slide + 4 * k, y + 1 * k, 2 * k, 0, RED, o); say(p, F_BIG, 36, x + slide + 20 * k * o, y, LEFT, WHITE, mixf(.60f + .25f * w, 1, o), "%s", LAND_NAME[i]); }
    // Its map, drawn from the same numbers as the real thing.
    const float gy = H - 52 * k, ny = cy + M / 2 + 34 * k, ay = ny - 12 * k, lx = cx - M / 2, rx = cx + M / 2; const int one = u->kind == LAND_ZANZIBAR, left = !one && over(p, lx - 24 * k, ay - 24 * k, lx + 24 * k, ay + 24 * k), right = !one && over(p, rx - 24 * k, ay - 24 * k, rx + 24 * k, ay + 24 * k);
    if (!one && (f->key == KEY_RIGHT || (right && f->click))) u->seed = u->seed % 9999 + 1;
    if (one) u->seed = 1; else if (f->key == KEY_LEFT || (left && f->click)) u->seed = u->seed > 1 ? u->seed - 1 : 9999;
    const uint32_t want = u->kind * 100000 + u->seed + 1; if (u->drawn != want) { u->drawn = want; u->map = 0; shape_sketch(u->kind, u->seed, s->sketch, s->sketch_at); p->d->map = 1; }
    u->map = fminf(u->map + f->dt / 1.3f, 1); Quad *q = quad(p, Q_MAP, cx - M / 2, cy - M / 2, cx + M / 2, cy + M / 2, WHITE, 1); q->tex[2] = q->tex[3] = 1; q->p = 1 - (1 - u->map) * (1 - u->map);
    const float tx = cx + s->sketch_at[0] / land_size(u->kind) * M, ty = cy + s->sketch_at[1] / land_size(u->kind) * M, pop = ramp(.25f, .6f, u->map); disc(p, tx, ty, 9 * k * pop, 0, NAVY, .6f * pop); disc(p, tx, ty, 6 * k * pop, 0, RED, pop);
    char name[40]; land_name(u->kind, u->seed, name); float y = ny; say(p, F_BIG, fminf(38, 38 * (M - 80 * k) / wide(p, F_BIG, 38, name)), cx, y, MIDDLE, WHITE, 1, "%s", name);
    y += 27 * k; if (one) say(p, F_TEXT, 16, cx, y, MIDDLE, WHITE, .92f, "%s", LAND_SAYS[u->kind]); else say(p, F_TEXT, 16, cx, y, MIDDLE, WHITE, .92f, "%s \xc2\xb7 number %u", LAND_SAYS[u->kind], u->seed);
    // What lies in its ground.
    float w = 0; for (int m = 0; m < 3; m++) w += wide(p, F_TEXT, 15, MAT_NAME[IRON + m]) + 8 * k + (RICH[u->kind][m] ? RICH[u->kind][m] * 12 * k : wide(p, F_TEXT, 15, "none")) + (m < 2 ? 28 * k : 0);
    float e = cx - w / 2; y += 30 * k; for (int m = 0; m < 3 && !one; m++) { const int n = RICH[u->kind][m]; e += say(p, F_TEXT, 15, e, y, LEFT, WHITE, .95f, "%s", MAT_NAME[IRON + m]) + 8 * k; for (int i = 0; i < n; i++, e += 12 * k) disc(p, e + 4 * k, y - 5 * k, 4.4f * k, 0, SHINE[m], 1); if (!n) e += say(p, F_TEXT, 15, e, y, LEFT, WHITE, .7f, "none"); e += 28 * k; }
    // Which one of its kind, and go.
    const float back = warm(p, W_BACK, left), on = warm(p, W_NEXT, right); if (!one) knob(p, lx, ay, 19, I_BACK, 21, back, 0), knob(p, rx, ay, 19, I_NEXT, 21, on, 0);
    const int here = u->kind == s->world.kind && u->seed == s->world.seed; const char *go = here ? "You are here" : "Go here"; const float gw = fmaxf(wide(p, F_BOLD, 18, go) + 60 * k, 190 * k), gx = cx - gw / 2; const int in = over(p, gx, gy - 24 * k, gx + gw, gy + 24 * k); const float g = warm(p, W_GO, in);
    if (here) round_box(p, gx, gy - 23 * k, gx + gw, gy + 23 * k, 23 * k, 1.5f * k, WHITE, .55f + .45f * g); else round_box(p, gx - g * 2 * k, gy - (23 + g) * k, gx + gw + g * 2 * k, gy + (23 + g) * k, 24 * k, 0, RED, 1);
    p->plain = !here; say(p, F_BOLD, 18, cx, gy + 6.3f * k, MIDDLE, WHITE, 1, "%s", go); p->plain = 0;
    if (u->leave == 0 && ready && ((in && f->click) || f->key == KEY_ENTER)) { if (here) u->tool = TOOL_NONE; else u->leave = 1e-3f; }
    const int shut = over(p, W - 74 * k, 22 * k, W - 26 * k, 70 * k); const float c = warm(p, W_SHUT, shut); knob(p, W - 50 * k, 46 * k, 19, I_CLOSE, 20, c, 0); if (shut && f->click) u->tool = TOOL_NONE;
    p->a = a;
}

static int earth_button(Pen *p, float x, float y) { const float k = p->k, r = 27 * k, e = r * .76f; const int in = over(p, x - r * 1.4f, y - r * 1.2f, x + r * 1.4f, y + r + 30 * k); knob(p, x, y, 27, I_EARTH, 28, warm(p, W_EARTH, in), 0); disc(p, x + e, y - e, 9.5f * k, 0, NAVY, 1); p->plain = 1; say(p, F_BOLD, 12, x + e, y - e + 4.3f * k, MIDDLE, WHITE, 1, "M"); p->plain = 0; say(p, F_BOLD, 15, x, y + r + 24 * k, MIDDLE, WHITE, 1, "Earth"); return in && p->f->click; }
static float hint(Pen *p, float y, int know, int art, const char *key, const char *what) { // the mouse, or a key, and what it does. Goes away once you have done it; know below 0: stays. Returns the room it took
    const float k = p->k, left = know < 0 ? 1 : 1 - ramp(.35f, .9f, p->u->known[know]), a = p->a, foot = p->v->foot, x = mixf(43, 57, foot) * k, t = mixf(64, 94, foot) * k; p->a *= left;
    if (art >= 0) icon(p, art, x, y - 5 * k, 25, WHITE, 1, .16f); else { const float w = wide(p, F_BOLD, 13, key) / 2 + 7 * k; round_box(p, x - w, y - 16 * k, x + w, y + 6 * k, 5 * k, 0, NAVY, .55f); round_box(p, x - w, y - 16 * k, x + w, y + 6 * k, 5 * k, 1.4f * k, WHITE, .9f); say(p, F_BOLD, 13, x, y - .4f * k, MIDDLE, WHITE, 1, "%s", key); }
    say(p, F_BOLD, 15, t, y, LEFT, WHITE, 1, "%s", what); p->a = a; return 31 * k * left;
}
static void count(Pen *p, float *x, int art, double much, const char *what) { // a number with its name below, from the right
    char n[24]; commas(n, much); const float k = p->k, w = fmaxf(wide(p, F_BIG, 26, n), wide(p, F_TEXT, 15, what)); *x -= w; say(p, F_BIG, 26, *x, 50 * k, LEFT, WHITE, 1, "%s", n); say(p, F_TEXT, 15, *x + 1 * k, 72 * k, LEFT, WHITE, .95f, "%s", what); icon(p, art, *x - 23 * k, 47 * k, 28, WHITE, 1, .20f); *x -= 66 * k;
}

static void clouds(Pen *p) { // what you fly through between the island and the Earth
    if (p->v->cloud > 0) { Quad *q = quad(p, Q_CLOUD, 0, 0, p->f->w, p->f->h, WHITE, 1); q->p = p->v->cloud; q->q = p->s->globe.mix * 1.6f; }
}
void ui_draw(State *s, const Type *t, const Face *f, const View3 *v, Quad *out, Did *did) {
    Ui *u = &s->ui; memset(did, 0, sizeof *did); Pen pen = {.s = s, .u = u, .t = t, .f = f, .v = v, .q = out, .d = did, .k = clampf(fminf(f->h / 800, f->w / 1180), .72f, 2), .a = 1, .slow = -1}, *p = &pen; const float k = p->k, W = f->w, H = f->h, dt = f->dt, foot = v->foot; char n[24];
    u->open += f->fade > 0 ? 0 : dt; if ((f->click || f->key) && u->open < 2.4f) u->open = 2.4f;
    if (f->front) { u->open = 0; front(p, 1); p->a = 1; quad(p, Q_ROUND, 0, 0, W, H, NAVY, 1 - ramp(.05f, .9f, f->since)); return; }
    const int calm = !v->globe && foot < .1f && u->tool == TOOL_NONE && !u->hidden && !f->front && u->open > 6; u->calm = calm ? u->calm + f->dt : 0;
    if (s->world.play.made && u->calm > 4 && deals_call(s)) orders_open(u, -1), did->order.what = DO_SEEN; // a country that does nothing hears from the others
    if (u->tool == TOOL_ORDERS && s->world.play.tick - s->world.trade.seen > DAY / 2) did->order.what = DO_SEEN;
    const int menu = u->tool >= TOOL_MENU; const float paused = ease(&u->warm[W_MENU], menu, 11, dt), ranked = ease(&u->warm[W_RANK], u->tool == TOOL_RANK, 11, dt), dealing = ease(&u->warm[W_ORDER + 40], u->tool == TOOL_ORDERS, 11, dt); const Face *const real = f; Face still = *f; const int page = menu || u->tool == TOOL_RANK || u->tool == TOOL_ORDERS; if (page) still.key = still.click = 0, still.x = still.y = -99, f = pen.f = &still; // behind the menu nothing hears you
    // Keys and what they switch.
    const uint32_t asked = f->key >= KEY_SURVEY && f->key <= KEY_WORLDS ? (uint32_t)(TOOL_SURVEY + f->key - KEY_SURVEY) : TOOL_NONE, before = u->tool;
    if (f->key == KEY_HIDE) u->hidden ^= 1;
    const int yours = s->world.play.made; // a country of your own, with money
    if (f->key == KEY_ESC && !v->globe) { if (u->tool == TOOL_BUILD && u->plan) u->plan = PLAN_NONE; else u->tool = u->tool == TOOL_NONE && u->open > 2.4f && !u->leave ? TOOL_MENU : TOOL_NONE; }
    if (yours && f->key == KEY_RANK) u->tool = TOOL_RANK; if (yours && f->key == KEY_ORDERS && deals_open(s)) orders_open(u, -1);
    if (yours && f->key == KEY_BUILD) u->tool = u->tool == TOOL_BUILD ? TOOL_NONE : TOOL_BUILD, u->plan = PLAN_NONE;
    if (asked) u->tool = u->tool == asked ? TOOL_NONE : asked;
    if (foot > .3f && u->tool < TOOL_MENU) u->tool = TOOL_NONE;
    if (f->key == KEY_GLOBE) did->globe = 1; if (v->globe) { atlas(p); clouds(p); uint32_t from = 0; dims_first(p, &from); pen.f = real; rank(p, ranked); orders(p, dealing); dims_first(p, &from); return; }
    const float base = (u->hidden ? 0 : 1) * (1 - v->away) * (1 - paused) * (1 - ranked) * (1 - dealing), settle = ramp(2.4f, 3.3f, u->open), shown = base * ramp(2.9f, 3.6f, u->open) * (1 - ramp(0, .6f, u->worlds)), above = shown * (1 - ramp(0, .5f, foot)), below = base * ramp(.6f, 1, foot);
    char name[40]; land_name(s->world.kind, s->world.seed, name);

    p->a = above; quad(p, Q_SHADE, 0, H - 190 * k, W, H, DEEP, .6f)->p = -1; quad(p, Q_SHADE, 0, 0, W, 150 * k, DEEP, .5f)->p = 1; // a little deeper where the words are
    keep_clear(p, 0, 0, 340 * k, 84 * k, 1); keep_clear(p, W - (yours ? 500 : 330) * k, 0, W, 84 * k, 1); keep_clear(p, W / 2 - 270 * k, H - 130 * k, W / 2 + 270 * k, H, 1); keep_clear(p, 0, H - 104 * k, 300 * k, H, 1);
    // Who lives here.
    if (!yours) { float x = W - 30 * k; count(p, &x, I_JOBS, s->town.jobs, "jobs"); count(p, &x, I_PEOPLE, s->town.homes, "people"); }
    // The tools.
    const float ty = H - 78 * k; const Play *c = &s->world.play; const int paid = !yours || c->sold > 0, asked_for = yours && deals_open(s); float tx = W / 2 - 52 * k * (float)(!!yours + asked_for + 2 * paid + 1); // a new country has little to press: Orders, Survey and Walk come once you are paid
    if (yours && tool(p, 3, tx, ty, I_BUILD, "Build", "B", u->tool == TOOL_BUILD)) u->tool = u->tool == TOOL_BUILD ? TOOL_NONE : TOOL_BUILD, u->plan = PLAN_NONE;
    if (yours) tx += 104 * k;
    if (asked_for) { if (tool(p, W_ORDER + 41, tx, ty, I_ORDERS, "Orders", "O", 0)) orders_open(u, -1); tx += 104 * k; }
    if (paid && tool(p, 0, tx, ty, I_SURVEY, "Survey", "1", u->tool == TOOL_SURVEY)) u->tool = u->tool == TOOL_SURVEY ? TOOL_NONE : TOOL_SURVEY;
    if (paid) tx += 104 * k;
    if (paid && tool(p, 1, tx, ty, I_WALK, "Walk", "2", u->tool == TOOL_WALK)) u->tool = u->tool == TOOL_WALK ? TOOL_NONE : TOOL_WALK;
    if (paid) tx += 104 * k;
    if (!yours && tool(p, 2, tx, ty, I_WORLDS, "Islands", "3", u->tool == TOOL_WORLDS)) u->tool = TOOL_WORLDS;
    if (!yours) tx += 104 * k;
    if (yours) { if (tool(p, 2, tx, ty, I_RANK, "Ranking", "R", 0)) u->tool = TOOL_RANK; tx += 104 * k; }
    if (earth_button(p, tx, ty)) did->globe = 1;
    { const float x = W - 58 * k; const int in = over(p, x - 34 * k, ty - 34 * k, x + 34 * k, ty + 57 * k); keep_clear(p, x - 42 * k, ty - 42 * k, W, H, 1); knob(p, x, ty, 27, I_MENU, 28, warm(p, W_MENU + 1, in), 0); say(p, F_BOLD, 15, x, ty + 51 * k, MIDDLE, WHITE, 1, "Menu"); if (in && f->click) u->tool = TOOL_MENU; }
    if (u->tool == TOOL_WORLDS && before != TOOL_WORLDS) { u->kind = s->world.kind; u->seed = s->world.seed; u->drawn = 0; }
    if (u->tool == TOOL_SURVEY && before != TOOL_SURVEY) { u->reach = 0; memset(u->warm + W_VEIN, 0, 3 * VEINS * sizeof *u->warm); u->from[0] = s->world.cam.now.at[0]; u->from[1] = s->world.cam.now.at[2]; }

    desk(p, 0, ty);
    // Names on the world. In a survey, the ores.
    ease(&u->survey, u->tool == TOOL_SURVEY && foot < .3f, u->tool == TOOL_SURVEY ? 6 : 9, dt); if (u->survey > .002f) u->reach = fminf(u->reach + (160 + u->reach * 2.4f) * dt, 4000);
    did->scan[0] = u->from[0]; did->scan[1] = u->from[1]; did->scan[2] = u->reach; did->scan[3] = u->survey < .002f ? 0 : u->survey;
    survey(p); p->a = above * (1 - ramp(.1f, .5f, u->survey)); desk(p, 1, ty); places(p); desk(p, 2, ty);
    { float y = H - 32 * k; p->a *= u->tool == TOOL_WALK ? 0 : 1; if (u->known[KNOW_MOVE] < .9f) hint(p, y, KNOW_MOVE, I_SWIPE, "", "Swipe with two fingers to move"); else if (u->known[KNOW_ZOOM] < .9f) hint(p, y, KNOW_ZOOM, I_PINCH, "", "Pinch to zoom"); else hint(p, y, KNOW_TURN, I_TWIST, "", "Twist to turn, hold Option and swipe to tilt"); } // one at a time

    // Landing somewhere on foot.
    p->a = above; if (u->tool == TOOL_WALK) { float hit[3]; const int free = !(did->hot & HOT_HAND), ok = free && cam_pick(s, (f->x - W / 2) / (H / 2), (H / 2 - f->y) / (H / 2), hit) && ground_at(s, hit[0], hit[2]) > .3f; if (ok) { float d = hyp(hyp(hit[0] - v->eye[0], hit[2] - v->eye[2]), hit[1] - v->eye[1]); did->mark[0] = hit[0]; did->mark[1] = hit[2]; did->mark[2] = .6f + d * .021f; did->mark[3] = 1; }
        if (free) { const float y = f->y - 46 * k, r = 18 * k; round_box(p, f->x - .8f * k, y + r, f->x + .8f * k, f->y - 7 * k, .8f * k, 0, WHITE, .95f); disc(p, f->x, y, r, 0, ok ? RED : NAVY, ok ? 1 : .6f); disc(p, f->x, y, r, 1.6f * k, WHITE, 1); icon(p, ok ? I_WALK : I_CLOSE, f->x, y, ok ? 22 : 15, WHITE, 1, 1); } // you, on a pin
        say(p, F_BIG, 22, W / 2, H - 158 * k, MIDDLE, WHITE, 1, "Click where you want to land"); if (free) { did->hot |= HOT_AIM; if (f->click) { did->drop = 1; if (ok) u->tool = TOOL_NONE; } } }

    // On foot: as little as possible.
    p->a = below; { disc(p, W / 2, H / 2, 4 * k, 0, NAVY, .45f); disc(p, W / 2, H / 2, 2.4f * k, 0, WHITE, 1); float y = H - 32 * k; y -= hint(p, y, -1, I_NONE, "Tab", "Go back up"); y -= hint(p, y, KNOW_DIG, I_DRAG, "", "Hold to dig"); y -= hint(p, y, KNOW_WALK, I_NONE, "WASD", "Walk"); (void)y;
        float x = W - 30 * k; for (int m = NMAT - 1; m >= 0; m--) if (s->world.bag[m]) { x -= say(p, F_TEXT, 15, x, H - 32 * k, RIGHT, WHITE, .92f, "%s", MAT_NAME[m]) + 6 * k; x -= say(p, F_BIG, 20, x, H - 32 * k, RIGHT, WHITE, 1, "%s", commas(n, s->world.bag[m])) + 24 * k; }
        if (f->away) say(p, F_BIG, 22, W / 2, H / 2 + 60 * k, MIDDLE, WHITE, 1, "Click to look around"); }
    { static const char *const NOTE[] = {"", "Too close to the water to dig here", "Something is in the way", "Too deep for a pickaxe", "This island can’t take any more holes", "That’s water. Point at land to drop in"}; const uint32_t age = (uint32_t)s->player.tick - s->note_at; p->a = base * (s->note && s->note_at && age < 260 ? ramp(260, 200, (float)age) : 0); say(p, F_BIG, 20, W / 2, H * .66f, MIDDLE, WHITE, 1, "%s", NOTE[s->note <= NOTE_SEA ? s->note : 0]); }

    // Another island.
    uint32_t layer = 0; dims_first(p, &layer); ease(&u->worlds, u->tool == TOOL_WORLDS, 9, dt); worlds(p); dims_first(p, &layer); if (u->leave > 0) { u->leave = fminf(u->leave + dt / .35f, 1); did->hot |= HOT_COVER; if (u->leave >= 1) { did->start = 1; did->kind = u->kind; did->seed = u->seed; } }
    p->a = 1; quad(p, Q_ROUND, 0, 0, W, H, NAVY, fmaxf(f->fade != 0 ? 0 : 1 - ramp(.1f, 1.5f, u->open), u->leave)); layer = did->n;

    // The name of the island: first across the whole view, then in its corner.
    p->a = base * (1 - ramp(0, .6f, u->worlds)) * (1 - ramp(0, .5f, foot)) * (1 - u->leave); { const float big = fminf(112, W * .82f / fmaxf(wide(p, F_BIG, 1, name) * 1, 1e-3f)), size = mixf(big, 34, settle), w = wide(p, F_BIG, size, name); p->slow = u->open < 2.4f ? fmaxf(u->open - .35f, 0) : -1; say(p, F_BIG, size, mixf(W / 2 - w / 2, 92 * k, settle), mixf(H * .50f, 50 * k, settle), LEFT, WHITE, 1, "%s", name); p->slow = -1;
        const float in = ramp(.7f, 1, settle), x0 = 30 * k, x1 = 80 * k, y0 = 26 * k, t = 11 * k; dim(p, x0 + 6 * k, y0 + 6 * k, x1 - 6 * k, y0 + 3 * t, 12 * k, .2f, in); round_box(p, x0, y0, x1, y0 + t * 2, 3 * k, 0, FLAG[0], in); round_box(p, x0, y0 + t, x1, y0 + t * 3, 3 * k, 0, FLAG[2], in); round_box(p, x0, y0 + t, x1, y0 + t * 2, 0, 0, FLAG[1], in); // your flag
        char lives[96]; const char *what = settle > .5f && yours ? lives : s->world.kind == LAND_ZANZIBAR ? "Your country" : LAND_NAME[s->world.kind]; { char a[24], b[24], c1[16]; const uint32_t today = s->world.play.tick / DAY; if (u->open < 1 || today != u->gdp_day || !u->shown_gdp) u->shown_gdp = play_gdp(s), u->gdp_day = today; if (yours) snprintf(lives, sizeof lives, "%s people · GDP $%s each · %s of %d", commas(a, s->town.homes), commas(b, (int64_t)u->shown_gdp), nth(c1, (int)s->world.earth.n.place), NATIONS); }
        say(p, F_TEXT, mixf(24, 15, settle), mixf(W / 2 - wide(p, F_TEXT, 24, what) / 2, 93 * k, settle), mixf(H * .50f + 46 * k, 72 * k, settle), LEFT, WHITE, .95f * ramp(.9f, 1.5f, u->open), "%s", what);
        if (yours && settle > .9f) { const float x9 = 92 * k + wide(p, F_TEXT, 15, what); const int in9 = over(p, 24 * k, 18 * k, x9, 80 * k); const float g = warm(p, W_RANK + 1, in9); round_box(p, 92 * k, 78 * k, 92 * k + (x9 - 92 * k) * g, 79.4f * k, .7f * k, 0, WHITE, g); if (in9 && f->click) u->tool = TOOL_RANK; } }
    clouds(p); dims_first(p, &layer); pen.f = real; rank(p, ranked); orders(p, dealing); dims_first(p, &layer); front(p, fmaxf(paused, f->fade)); dims_first(p, &layer); p->a = 1; if (f->debug && *f->debug) say(p, F_TEXT, 13, W / 2, 20 * k, MIDDLE, WHITE, 1, "%s", f->debug);
}

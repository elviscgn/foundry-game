// What is written on the Earth: the names of the countries, the buttons for the four views, and a page about the country you picked.
#include "pen.h"
#include "earth.h"
#include "countries.h"

static struct { float at[3], r; } NATION[COUNTRIES]; static int ORDER[COUNTRIES], known; // the middle of each country, how wide it is there, and the biggest first
static void find_middles(void) {
    if (known) return; known = 1; const Earth *E = globe_map(); static float sum[COUNTRIES][3], best[COUNTRIES];
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < E->faces; i++) { const EarthFace *f = &E->face[i]; if (f->country >= COUNTRIES) continue; float p[3][3], m[3] = {0}, l = 0; for (int k = 0; k < 3; k++) { { const int16_t *q = E->point[f->p[k]].p; const float len = sqrtf((float)q[0] * q[0] + (float)q[1] * q[1] + (float)q[2] * q[2]); for (int a = 0; a < 3; a++) p[k][a] = q[a] / len; } for (int a = 0; a < 3; a++) m[a] += p[k][a] / 3; }
        const float u[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]}, w[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]}, area = .5f * sqrtf(powf(u[1] * w[2] - u[2] * w[1], 2) + powf(u[2] * w[0] - u[0] * w[2], 2) + powf(u[0] * w[1] - u[1] * w[0], 2)); float *q = sum[f->country];
        if (!pass) { for (int a = 0; a < 3; a++) q[a] += m[a] * area; NATION[f->country].r += area; continue; }
        for (int a = 0; a < 3; a++) l += (m[a] - q[a] / NATION[f->country].r) * (m[a] - q[a] / NATION[f->country].r); if (!best[f->country] || l < best[f->country]) best[f->country] = l, memcpy(NATION[f->country].at, m, sizeof m); } // the piece of its land nearest to its middle
    for (int i = 0; i < COUNTRIES; i++) { NATION[i].r = sqrtf(NATION[i].r / 3.14159f); int j = i; while (j && NATION[ORDER[j - 1]].r < NATION[i].r) { ORDER[j] = ORDER[j - 1]; j--; } ORDER[j] = i; }
}
static int spot(const Pen *p, const float d[3], float lift, float o[2], float *room) { // where it is on the screen, and how many points one unit of the Earth takes there
    const float up = 1 + lift + .004f, q[3] = {d[0] * up, d[1] * up, d[2] * up}, H = p->f->h; float at[2]; if (!globe_point(p->v, q, at)) return 0; o[0] = p->f->w / 2 + at[0] * H / 2; o[1] = H / 2 - at[1] * H / 2;
    float b[3], e[3], n[3], u[3], w = 0, face = 0; globe_bent(atan2f(d[0], d[2]), asinf(clampf(d[1], -1, 1)), p->v->bend, b, e, n, u); for (int a = 0; a < 3; a++) { const float t = p->v->eye[a] / GLOBE_R - b[a]; w += t * t; face += t * u[a]; } w = sqrtf(w); *room = H / 2 / (tanf(p->v->fov / 2) * w) * sqrtf(clampf(face / w, 0, 1)); return 1;
}
static void home_name(Pen *p) { // always there: your flag and your name, beside your island
    const Globe *g = &p->s->globe; const float k = p->k; float at[2], room; if (!spot(p, NATION[0].at, g->u.lift[0], at, &room)) return; const float x = at[0] + fmaxf(NATION[0].r * room * 1.5f, 9 * k) + 10 * k, y = at[1], w = wide(p, F_BIG, 20, COUNTRY[0].name), x1 = x + 38 * k + w;
    if (x1 > p->f->w - 20 * k || at[0] < 0 || y < 90 * k || y > p->f->h - 150 * k) return; const int in = over(p, x - 6 * k, y - 18 * k, x1 + 6 * k, y + 18 * k); const float t = 6.5f * k, fx = x, fy = y - 1.5f * t; keep_clear(p, x - 8 * k, y - 18 * k, x1 + 8 * k, y + 18 * k, 1);
    round_box(p, fx, fy, fx + 28 * k, fy + 2 * t, 2 * k, 0, FLAG[0], 1); round_box(p, fx, fy + t, fx + 28 * k, fy + 3 * t, 2 * k, 0, FLAG[2], 1); round_box(p, fx, fy + t, fx + 28 * k, fy + 2 * t, 0, 0, FLAG[1], 1);
    say(p, F_BIG, 20, x + 38 * k, y + 7 * k, LEFT, WHITE, 1, "%s", COUNTRY[0].name); if (in && p->f->click) p->u->nation = 1;
}
static void names(Pen *p) { // each name lies in its own country, as big as the country allows, and shows only while it fits
    const Globe *g = &p->s->globe; const float k = p->k, W = p->f->w, H = p->f->h;
    for (int n = 0; n < COUNTRIES; n++) { const int i = ORDER[n]; if (!i) continue; float at[2], room, *lit = &p->u->warm[W_NATION + i]; if (!spot(p, NATION[i].at, g->u.lift[i], at, &room)) { *lit = 0; continue; }
        const int mine = p->u->nation == (uint32_t)i + 1; const float one = wide(p, F_BIG, 1, COUNTRY[i].name), wants = 1.55f * NATION[i].r * room / one, size = clampf(wants, 14, 30), w = one * size / 2 + 3 * k, h = size * .5f * k + 3 * k, slack = *lit > .5f ? .72f : .86f, tight = *lit > .5f ? 0 : 5 * k;
        int ok = wants > 14 * slack && at[0] > w + 8 * k && at[0] < W - w - 8 * k && at[1] > 90 * k && at[1] < H - 140 * k; for (int j = 0; j < p->ntaken && ok; j++) { const float *r = p->taken[j]; ok = at[0] + w + tight < r[0] || at[0] - w - tight > r[2] || at[1] + h + tight < r[1] || at[1] - h - tight > r[3]; }
        ease(lit, ok, ok ? 6 : 14, p->f->dt); if (ok) keep_clear(p, at[0] - w, at[1] - h, at[0] + w, at[1] + h, 1); if (*lit > .01f) say(p, F_BIG, size, at[0], at[1] + size * .34f * k, MIDDLE, WHITE, *lit * (g->hover == (uint32_t)i || mine ? 1 : .94f), "%s", COUNTRY[i].name); }
}
static int view_button(Pen *p, int i, float x, float y, int art, const char *name, const char *key, int on) {
    const float k = p->k, r = 27 * k, e = r * .76f; const int in = over(p, x - r * 1.4f, y - r * 1.2f, x + r * 1.4f, y + r + 30 * k); knob(p, x, y, 27, art, 28, warm(p, W_VIEW + i, in), warm(p, W_VIEW + 7 + i, on)); disc(p, x + e, y - e, 9.5f * k, 0, NAVY, 1); p->plain = 1; say(p, F_BOLD, 12, x + e, y - e + 4.3f * k, MIDDLE, WHITE, 1, "%s", key); p->plain = 0;
    say(p, F_BOLD, 15, x, y + r + 24 * k, MIDDLE, WHITE, 1, "%s", name); return in && p->f->click;
}
static float ore(const Country *c, int m) { return (m == 0 ? c->iron : m == 1 ? c->copper : c->fuel) / 100.0f; } // percent of the world's
static const char *const ORE[3] = {"Iron", "Copper", "Fuel"};
static void legend(Pen *p, float in) { // the minerals view: which colour is what, and who has the most
    const float k = p->k, a = p->a; p->a *= in; if (p->a < .01f) { p->a = a; return; } float y = p->f->h - 96 * k; keep_clear(p, 0, y - 40 * k, 300 * k, p->f->h, 1);
    for (int m = 0; m < 3; m++, y += 28 * k) { int most = 0; for (int i = 0; i < COUNTRIES; i++) if (ore(&COUNTRY[i], m) > ore(&COUNTRY[most], m)) most = i; disc(p, 36 * k, y - 5.5f * k, 6 * k, 0, SHINE[m], 1); const float w = say(p, F_BIG, 18, 52 * k, y, LEFT, WHITE, 1, "%s", ORE[m]); say(p, F_TEXT, 15, 62 * k + w, y, LEFT, WHITE, .95f, "most in %s", COUNTRY[most].name); } p->a = a;
}
static void page(Pen *p) { // the country you clicked
    Ui *u = p->u; if (u->nation) u->last_nation = u->nation; const float k = p->k, in = ease(&u->nation_in, u->nation > 0, 10, p->f->dt), a = p->a; if (in < .01f || !u->last_nation) return; p->a *= in; const Country *c = &COUNTRY[u->last_nation - 1]; static const char *const WHERE[] = {"Africa", "Asia", "Europe", "Americas", "Oceania"};
    const float x = p->f->w - 330 * k + (1 - in) * 24 * k; float y = 150 * k; keep_clear(p, x - 24 * k, 84 * k, p->f->w, 470 * k, 1); quad(p, Q_SHADE, x - 170 * k, 0, p->f->w, p->f->h, DEEP, .55f)->p = 2;
    say(p, F_TEXT, 15, x, y - 38 * k, LEFT, WHITE, .95f, "%s", WHERE[c->region]); say(p, F_BIG, fminf(38, 38 * 290 * k / wide(p, F_BIG, 38, c->name)), x, y, LEFT, WHITE, 1, "%s", c->name); y += 32 * k;
    char line[64]; const char *s = c->who; while (*s) { int n = 0, cut = 0; while (s[n] && n < 60) { line[n] = s[n]; line[++n] = 0; if (s[n] == ' ' || !s[n]) { if (cut && wide(p, F_TEXT, 17, line) > 290 * k) break; cut = n; } } line[cut] = 0; say(p, F_TEXT, 17, x, y, LEFT, WHITE, 1, "%s", line); y += 24 * k; s += cut; while (*s == ' ') s++; }
    y += 22 * k; const float w = say(p, F_BIG, 24, x, y, LEFT, WHITE, 1, "%d million", c->people); say(p, F_TEXT, 16, x + w + 8 * k, y, LEFT, WHITE, .95f, "people"); y += 34 * k;
    if (u->last_nation == 1) { char m[24]; const float g = say(p, F_BIG, 24, x, y, LEFT, WHITE, 1, "$%s", commas(m, (int64_t)play_gdp(p->s))); say(p, F_TEXT, 16, x + g + 8 * k, y, LEFT, WHITE, .95f, "GDP per person"); y += 34 * k; }
    static const char *const SKILL[] = {"", "Few skills", "Some skills", "Good workers", "Skilled workers", "The most skilled"}; for (int i = 0; i < 5; i++) disc(p, x + 6 * k + i * 16 * k, y - 5.5f * k, 5 * k, i < c->skill ? 0 : 1.4f * k, WHITE, i < c->skill ? 1 : .8f); say(p, F_TEXT, 16, x + 92 * k, y, LEFT, WHITE, 1, "%s", SKILL[c->skill]); y += 40 * k;
    say(p, F_BOLD, 15, x, y, LEFT, WHITE, .95f, "In the ground"); y += 27 * k; int any = 0; for (int m = 0; m < 3; m++) if (ore(c, m) >= .1f) { any = 1; disc(p, x + 6 * k, y - 5.5f * k, 6 * k, 0, SHINE[m], 1); const float n = say(p, F_BIG, 18, x + 22 * k, y, LEFT, WHITE, 1, "%s", ORE[m]); say(p, F_TEXT, 15, x + 32 * k + n, y, LEFT, WHITE, .95f, ore(c, m) < 1 ? "%.1f%% of the world’s" : "%.0f%% of the world’s", (double)ore(c, m)); y += 27 * k; }
    if (!any) say(p, F_BIG, 18, x, y, LEFT, WHITE, 1, "Nothing"), y += 27 * k; if (c->wheat + c->cotton) { y += 13 * k; say(p, F_BOLD, 15, x, y, LEFT, WHITE, .95f, "Farmland"); y += 27 * k; const char *const F[2] = {"Wheat", "Cotton"}; const int much[2] = {c->wheat, c->cotton}; for (int f = 0; f < 2; f++) if (much[f]) { static const char *const M[] = {"", "a little", "plenty", "a lot"}; const float n = say(p, F_BIG, 18, x, y, LEFT, WHITE, 1, "%s", F[f]); say(p, F_TEXT, 15, x + n + 10 * k, y, LEFT, WHITE, .95f, "%s", M[much[f]]); y += 27 * k; } }
    const float X = p->f->w - 50 * k, Y = 46 * k; const int shut = over(p, X - 24 * k, Y - 24 * k, X + 24 * k, Y + 24 * k); knob(p, X, Y, 19, I_CLOSE, 20, warm(p, W_VIEW + 6, shut), 0); if (shut && p->f->click) u->nation = 0; p->a = a;
}
void atlas(void *pen) {
    Pen *p = pen; const Globe *g = &p->s->globe; const Face *f = p->f; Ui *u = p->u; const float k = p->k, W = f->w, H = f->h; find_middles(); p->a = (u->hidden ? 0 : 1) * ramp(.80f, 1, g->mix); if (f->key == KEY_ESC) { if (u->nation) u->nation = 0; else p->d->globe = 1; }
    quad(p, Q_SHADE, 0, H - 190 * k, W, H, DEEP, .6f)->p = -1; quad(p, Q_SHADE, 0, 0, W, 130 * k, DEEP, .5f)->p = 1; static const char *const NAME[] = {"Earth", "Countries", "Minerals", "Blueprint"}; static const int ART[] = {I_EARTH, I_FLAG, I_GEM, I_GRID}; static const char *const KEY[] = {"1", "2", "3", "4"};
    keep_clear(p, 0, 0, 420 * k, 90 * k, 1); say(p, F_BIG, 34, 30 * k, 54 * k, LEFT, WHITE, 1, "The Earth"); say(p, F_TEXT, 15, 31 * k, 78 * k, LEFT, WHITE, .95f, "%d countries. You are one of the smallest", COUNTRIES);
    // The four ways to look at it, round or flat, and the way home.
    const float y = H - 78 * k, step = 104 * k, x0 = W / 2 - step * 2.75f; keep_clear(p, x0 - 60 * k, y - 50 * k, W / 2 + step * 2.75f + 60 * k, H, 1); if (view_button(p, 5, x0, y, I_HOUSE, "Go home", "M", 0)) p->d->globe = 1;
    for (int i = 0; i < VIEWS; i++) if (view_button(p, i, x0 + step * (1.25f + (float)i), y, ART[i], NAME[i], KEY[i], g->view == (uint32_t)i)) p->d->show = 1 + i;
    if (view_button(p, 4, x0 + step * 5.5f, y, I_MAP, "Flat map", "5", (int)g->flat)) p->d->show = 1 + VIEWS;
    if (f->key >= KEY_SURVEY && f->key <= KEY_WORLDS) p->d->show = 1 + f->key - KEY_SURVEY; if (f->key == KEY_4) p->d->show = 1 + VIEW_CHART; if (f->key == KEY_5) p->d->show = 1 + VIEWS;
    legend(p, ease(&u->legend, g->view == VIEW_ORE, 8, f->dt)); page(p); home_name(p); names(p);
    // Point at a country and it rises; click it for its page.
    if (g->hover < COUNTRIES && !(p->d->hot & HOT_HAND)) { p->d->hot |= HOT_POINT; const float n = u->warm[W_NATION + g->hover]; if (n < .5f && g->hover) { const float w = wide(p, F_BIG, 18, COUNTRY[g->hover].name) / 2; say(p, F_BIG, 18, clampf(f->x, w + 10 * k, W - w - 10 * k), f->y - 20 * k, MIDDLE, WHITE, 1 - 2 * n, "%s", COUNTRY[g->hover].name); }
        if (f->click) { u->nation = g->hover + 1; const float *m = NATION[g->hover].at; if (g->now.dist > .9f && !g->flat) { p->d->go[0] = atan2f(m[0], m[2]) * 57.29578f; p->d->go[1] = asinf(m[1]) * 57.29578f; p->d->go[2] = clampf(NATION[g->hover].r * 5, .55f, 1.7f); } } }
    else if (f->click && !(p->d->hot & HOT_HAND)) u->nation = 0;
}

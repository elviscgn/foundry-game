// What is written on the Earth: the names of the countries, the buttons for the four views, and a page about the country you picked.
#include "flags.h"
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
    if (x1 > p->f->w - 20 * k || at[0] < 0 || (p->u->nation_in > .3f && x1 > p->f->w - 350 * k) || y < 90 * k || y > p->f->h - 150 * k) return; const int in = over(p, x - 6 * k, y - 18 * k, x1 + 6 * k, y + 18 * k); const float t = 6.5f * k, fx = x, fy = y - 1.5f * t; keep_clear(p, x - 8 * k, y - 18 * k, x1 + 8 * k, y + 18 * k, 1);
    flag(p, 0, fx + 14 * k, fy + 1.5f * t, 31 * k, 1);
    say(p, F_BIG, 20, x + 38 * k, y + 7 * k, LEFT, WHITE, 1, "%s", COUNTRY[0].name); if (in && p->f->click) p->u->nation = 1;
}
static void names(Pen *p) { // each name lies in its own country, as big as the country allows, and shows only while it fits
    const Globe *g = &p->s->globe; const float k = p->k, W = p->f->w, H = p->f->h;
    for (int n = 0; n < COUNTRIES; n++) { const int i = ORDER[n]; if (!i) continue; float at[2], room, *lit = &p->u->warm[W_NATION + i]; if (!spot(p, NATION[i].at, g->u.lift[i], at, &room)) { *lit = 0; continue; }
        const int mine = p->u->nation == (uint32_t)i + 1; const float one = wide(p, F_BIG, 1, COUNTRY[i].name), wants = 1.55f * NATION[i].r * room / one, size = clampf(wants, 14, 30), w = one * size / 2 + 3 * k, h = size * .5f * k + 3 * k, slack = *lit > .5f ? .72f : .86f, tight = *lit > .5f ? 0 : 5 * k;
        int ok = wants > 14 * slack && at[0] > w + 8 * k && at[0] < W - w - 8 * k && at[1] > 90 * k && at[1] < H - 140 * k; for (int j = 0; j < p->ntaken && ok; j++) { const float *r = p->taken[j]; ok = at[0] + w + tight < r[0] || at[0] - w - tight > r[2] || at[1] + h + tight < r[1] || at[1] - h - tight > r[3]; }
        ease(lit, ok, ok ? 6 : 14, p->f->dt); if (ok) keep_clear(p, at[0] - w, at[1] - h, at[0] + w, at[1] + h, 1); if (*lit > .01f) say(p, F_BIG, size, at[0], at[1] + size * .34f * k, MIDDLE, WHITE, *lit * (g->hover == (uint32_t)i || mine ? 1 : .94f), "%s", COUNTRY[i].name); }
}
static int view_button(Pen *p, int i, float x, float y, int art, const char *name, int on) { // one of the round buttons at the bottom. x: the left of its place
    const float k = p->k, w = 98 * k, h = 82 * k; const int in = over(p, x, y - 8 * k, x + w, y + h); knob(p, x + w / 2, y + 26 * k, 27, art, 29, warm(p, W_VIEW + i, in), warm(p, W_VIEW + 7 + i, on)); say(p, F_BIG, 16, x + w / 2, y + 77 * k, MIDDLE, TEXT, 1, "%s", name); return in && p->f->click;
}
static float ore(const Country *c, int m) { return (m == 0 ? c->iron : m == 1 ? c->copper : c->fuel) / 100.0f; } // percent of the world's
static const char *const ORE[3] = {"Iron", "Copper", "Fuel"};
static void legend(Pen *p, float in) { // the minerals view: which colour is what, and who has the most
    const float k = p->k, a = p->a; p->a *= in; if (p->a < .01f) { p->a = a; return; } float y = p->f->h - 200 * k; const int plain = p->plain; p->plain = 0; card(p, 20 * k, y - 28 * k, 264 * k, y + 76 * k, 16); keep_clear(p, 0, y - 40 * k, 262 * k, p->f->h, 1);
    for (int m = 0; m < 3; m++, y += 28 * k) { int most = 0; for (int i = 0; i < COUNTRIES; i++) if (ore(&COUNTRY[i], m) > ore(&COUNTRY[most], m)) most = i; disc(p, 42 * k, y - 5.5f * k, 6 * k, 0, SHINE[m], 1); const float w = say(p, F_BIG, 18, 58 * k, y, LEFT, TEXT, 1, "%s", ORE[m]); say(p, F_TEXT, 15, 68 * k + w, y, LEFT, FAINT, 1, "most in %s", COUNTRY[most].name); } p->plain = plain; p->a = a;
}
// ---- what the countries do ----
static const char *const FOR[WHYS] = {"for its fuel", "for its iron", "for its copper", "for its wheat", "over an old grudge", "because it looked weak"};
static void dotted(Pen *p, const float (*w)[3], int n, float lift, float r, float gap, float along, uint32_t rgb) { // dots at even steps along a way on the globe. along: they move
    const float k = p->k, H = p->f->h; const int words = p->ntaken; float left = gap * k * along, was[2] = {0}; int seen = 0; for (int i = 0; i < n; i++) { const float up = 1.003f + lift * 4 * (float)i / (float)(n - 1) * (1 - (float)i / (float)(n - 1)), q[3] = {w[i][0] * up, w[i][1] * up, w[i][2] * up}; float at[2]; if (!globe_point(p->v, q, at)) { seen = 0; continue; } const float x = p->f->w / 2 + at[0] * H / 2, y = H / 2 - at[1] * H / 2;
        if (seen) { const float l = hyp(x - was[0], y - was[1]); if (l < H) { for (; left < l; left += gap * k) { const float t = left / l; const float X = mixf(was[0], x, t), Y = mixf(was[1], y, t); int free = 1; for (int c = 0; c < words; c++) { const float *b = p->taken[c]; free &= X < b[0] || X > b[2] || Y < b[1] || Y > b[3]; } if (free) disc(p, X, Y, r * k, 0, rgb, 1); } left -= l; } } was[0] = x; was[1] = y; seen = 1; }
}
static void trade(Pen *p) { // the ways of the country you picked, and always your own
    const Nations *w = &p->s->world.earth.n; if (!w->made) return; int n, work = 1; const float (*q)[3]; const int c = (int)p->u->nation - 1;
    if (c > 0) { float worth[COUNTRIES] = {0}; for (int j = 1; j < COUNTRIES; j++) if (j != c) for (int g = 0; g < GOODS; g++) worth[j] += (w->flow[c][j][g] + w->flow[j][c][g]) * (float)nations_price(g); for (int k = 0; k < 4; k++) { int most = 0; for (int j = 1; j < COUNTRIES; j++) if (worth[j] > worth[most]) most = j; if (!most) break; worth[most] = 0; if ((q = route(c, most, &n, &work))) dotted(p, q, n, 0, 1.3f, 8, 0, WHITE); } }
    if (p->s->world.play.sold > 0 && (q = route(0, (int)p->s->world.earth.buyer, &n, &work))) dotted(p, q, n, 0, 1.9f, 8, 0, RED);
}
static void title(Pen *p) { // the card at the top left: where you stand, and who is at war
    const Nations *w = &p->s->world.earth.n; const float k = p->k; char o[16], sub[64], t[96]; snprintf(sub, sizeof sub, w->made ? w->place == COUNTRIES ? "%d countries. You are the poorest" : "%d countries. You are the %s richest" : "%d countries", COUNTRIES, nth(o, (int)w->place)); float wide_ = wide(p, F_TEXT, 15, sub); int n = 0;
    for (int i = 0; i < WARS && w->made; i++) { const War *e = &w->war[i]; if (!e->on) continue; n++; snprintf(t, sizeof t, "%s attacked %s %s", COUNTRY[e->by].name, COUNTRY[e->at].name, FOR[e->why < WHYS ? e->why : 0]); wide_ = fmaxf(wide_, wide(p, F_TEXT, 15, t) + 24 * k); }
    const float x1 = 56 * k + wide_, y1 = (n ? 104 + 28 * (float)n : 96) * k; card(p, 20 * k, 18 * k, x1, y1, 18); keep_clear(p, 0, 0, x1 + 8 * k, y1 + 8 * k, 1); say(p, F_BIG, 26, 38 * k, 51 * k, LEFT, TEXT, 1, "The Earth"); say(p, F_TEXT, 15, 38 * k, 76 * k, LEFT, FAINT, 1, "%s", sub); if (n) round_box(p, 38 * k, 89.4f * k, x1 - 18 * k, 90.6f * k, 0, 0, RULE, 1);
}
static void wars(Pen *p) { // an arc from who attacks to who is attacked, with swords on top, and in words at the left
    const Nations *w = &p->s->world.earth.n; if (!w->made) return; const float k = p->k, H = p->f->h; float y = 118 * k; const int plain = p->plain; p->plain = 0; title(p);
    int at_[WARS] = {0}; for (int i = 0; i < WARS; i++) { const War *e = &w->war[i]; if (!e->on) continue; char s[96]; snprintf(s, sizeof s, "%s attacked %s %s", COUNTRY[e->by].name, COUNTRY[e->at].name, FOR[e->why < WHYS ? e->why : 0]); // the words first: no dots run over them
        const float x1 = 62 * k + wide(p, F_TEXT, 15, s); at_[i] = over(p, 28 * k, y - 19 * k, x1 + 12 * k, y + 9 * k); if (at_[i]) round_box(p, 28 * k, y - 19 * k, x1 + 12 * k, y + 9 * k, 9 * k, 0, INSET, 1); const uint32_t ink = deals_hunts(p->s, e->by) || deals_hunts(p->s, e->at) ? LOSS : TEXT; /* one of them hunts your ships */ icon(p, I_WAR, 46 * k, y - 5 * k, 16, ink, 1, 1); say(p, F_TEXT, 15, 62 * k, y, LEFT, ink, 1, "%s", s); y += 28 * k; }
    p->plain = plain;
    for (int i = 0; i < WARS; i++) { const War *e = &w->war[i]; if (!e->on) continue; const int in = at_[i]; const float *a = NATION[e->by].at, *b = NATION[e->at].at; float way[25][3], far = 0; for (int c = 0; c < 3; c++) far += (a[c] - b[c]) * (a[c] - b[c]); far = sqrtf(far);
        for (int j = 0; j < 25; j++) { float l = 0; for (int c = 0; c < 3; c++) way[j][c] = mixf(a[c], b[c], (float)j / 24), l += way[j][c] * way[j][c]; for (int c = 0; c < 3; c++) way[j][c] /= sqrtf(l); }
        const float lift = .05f + .18f * far, on = p->u->open * 1.2f, up = 1.003f + lift, q[3] = {way[12][0] * up, way[12][1] * up, way[12][2] * up}; float at[2]; dotted(p, way, 25, lift, 2.3f, 9, on - floorf(on), WHITE);
        int hit = 0; if (globe_point(p->v, q, at)) { const float x = p->f->w / 2 + at[0] * H / 2, v = H / 2 - at[1] * H / 2, r = 14 * k; if (x > r && x < p->f->w - r && v > 90 * k && v < H - 140 * k && !(p->u->nation && x > p->f->w - 360 * k && v < 640 * k)) { hit = over(p, x - r, v - r, x + r, v + r); disc(p, x, v, r * (hit || in ? 1.15f : 1), 0, NAVY, 1); disc(p, x, v, r * (hit || in ? 1.15f : 1), 1.4f * k, WHITE, 1); icon(p, I_WAR, x, v, 18, WHITE, 1, 1); keep_clear(p, x - r, v - r, x + r, v + r, 1); } }
        if ((in || hit) && p->f->click) { const float *m = way[12]; p->u->nation = e->at + 1u; p->d->go[0] = atan2f(m[0], m[2]) * 57.29578f; p->d->go[1] = asinf(m[1]) * 57.29578f; p->d->go[2] = clampf(.7f + far * 1.5f, .9f, 2.2f); } }
}
static int most(const float *worth, int *out) { int n = 0; float all = 0, w[GOODS]; for (int g = 0; g < GOODS; g++) all += w[g] = worth[g]; while (n < 3) { int b = 0; for (int g = 1; g < GOODS; g++) if (w[g] > w[b]) b = g; if (w[b] <= all * .04f) break; w[b] = 0; out[n++] = b; } return n; } // the three that bring the most
static float deals(Pen *p, float x, float y, int c, int in) { // what it sells and to whom, or what it buys and from whom
    const Nations *w = &p->s->world.earth.n; const float k = p->k; float worth[GOODS] = {0}, with[COUNTRIES] = {0}; char s[96] = ""; int top[3], n = 0, best = 0; const int sold = p->s->world.play.sold > 0;
    if (c) { for (int j = 1; j < COUNTRIES; j++) if (j != c) for (int g = 0; g < GOODS; g++) { const float v = (in ? w->flow[j][c][g] : w->flow[c][j][g]) * (float)nations_price(g); worth[g] += v; with[j] += v; } n = most(worth, top); for (int j = 1; j < COUNTRIES; j++) if (with[j] > with[best]) best = j; }
    else { float usd[BOOK_GOODS], kg[BOOK_GOODS]; books_a_day(p->s, 0, in, usd, kg); n = most(usd, top); if (!in && n && sold) best = (int)p->s->world.earth.buyer; }
    if (best && n) snprintf(s, sizeof s, in ? "Buys, most from %s" : c ? "Sells, most to %s" : "Sells, to %s", COUNTRY[best].name); else snprintf(s, sizeof s, in ? "Buys" : "Sells"); say(p, F_TEXT, 15, x, y, LEFT, FAINT, 1, "%s", s); if (!n) { say(p, F_BOLD, 17, x, y + 24 * k, LEFT, TEXT, 1, c ? "Nothing" : "Nothing yet"); return y + 58 * k; }
    for (int i = 0; i < n; i++) { const int g = top[i]; const float X = x + ((float)i * 94 + 40) * k; snprintf(s, sizeof s, "%s", g < GOODS ? GOOD_NAME[g] : in ? "things" : "visitors"); s[0] = (char)(s[0] >= 'a' && s[0] <= 'z' ? s[0] - 32 : s[0]); good(p, g < GOODS ? g : in ? 17 : 16, X, y + 31 * k, 50 * k, 1); say(p, F_BOLD, fminf(15, 15 * 92 * k / wide(p, F_BOLD, 15, s)), X, y + 68 * k, MIDDLE, TEXT, 1, "%s", s); } return y + 100 * k;
}
static void page(Pen *p) { // the country you clicked
    Ui *u = p->u; if (u->nation) u->last_nation = u->nation; const float k = p->k, in = ease(&u->nation_in, u->nation > 0, 10, p->f->dt), a = p->a; if (in < .01f || !u->last_nation) return; p->a *= in; const int id = (int)u->last_nation - 1; const Country *c = &COUNTRY[id]; static const char *const WHERE[] = {"Africa", "Asia", "Europe", "Americas", "Oceania"}; const Nations *w = &p->s->world.earth.n;
    const float x = p->f->w - 326 * k + (1 - in) * 24 * k; float y = 100 * k; const int plain = p->plain; p->plain = 0; const int lid = card(p, x - 22 * k, 18 * k, x + 306 * k, 600 * k, 18); keep_clear(p, x - 30 * k, 0, p->f->w, 640 * k, 1);
    flag(p, id, x + 19 * k, y - 44 * k, 38 * k, 1); say(p, F_TEXT, 15, x + 48 * k, y - 38 * k, LEFT, FAINT, 1, "%s", WHERE[c->region]); say(p, F_BIG, fminf(38, 38 * 284 * k / wide(p, F_BIG, 38, c->name)), x, y, LEFT, TEXT, 1, "%s", c->name); y += 30 * k;
    char line[64], m[24], o[16]; const char *s = c->who; while (*s) { int n = 0, cut = 0; while (s[n] && n < 60) { line[n] = s[n]; line[++n] = 0; if (s[n] == ' ' || !s[n]) { if (cut && wide(p, F_TEXT, 16, line) > 284 * k) break; cut = n; } } line[cut] = 0; say(p, F_TEXT, 16, x, y, LEFT, TEXT, 1, "%s", line); y += 23 * k; s += cut; while (*s == ' ') s++; }
    y += 18 * k; if (w->made) { const float me = world_gdp(p->s, id); int place = 1; for (int i = 0; i < COUNTRIES; i++) place += world_gdp(p->s, i) > me; const float g = say(p, F_BIG, 26, x, y, LEFT, TEXT, 1, "$%s", commas(m, me)); say(p, F_TEXT, 16, x + g + 9 * k, y, LEFT, FAINT, 1, "each, %s of %d", nth(o, place), COUNTRIES); y += 32 * k; }
    { const float g = say(p, F_BIG, 20, x, y, LEFT, TEXT, 1, "%s", id ? (snprintf(m, sizeof m, "%d million", c->people), m) : commas(m, p->s->town.homes)); say(p, F_TEXT, 16, x + g + 9 * k, y, LEFT, FAINT, 1, "people"); y += 30 * k; }
    static const char *const SKILL[] = {"", "Few skills", "Some skills", "Good workers", "Skilled workers", "The most skilled"}; for (int i = 0; i < 5; i++) disc(p, x + 6 * k + i * 16 * k, y - 5.5f * k, 5 * k, 0, i < c->skill ? PICK : RULE, 1); say(p, F_TEXT, 16, x + 92 * k, y, LEFT, FAINT, 1, "%s", SKILL[c->skill]); y += 30 * k;
    if (w->made) { for (int i = 0; i < WARS; i++) if (w->war[i].on && (w->war[i].by == id || w->war[i].at == id)) { icon(p, I_WAR, x + 9 * k, y - 5.5f * k, 17, LOSS, 1, 1); say(p, F_BOLD, 16, x + 26 * k, y, LEFT, TEXT, 1, "At war with %s", COUNTRY[w->war[i].by == id ? w->war[i].at : w->war[i].by].name); y += 28 * k; char h[80], u_[32]; if (deals_hunts(p->s, id)) { say(p, F_BOLD, 16, x + 26 * k, y, LEFT, LOSS, 1, "Sinks 1 in 5 of your ships"); y += 28 * k; } else if (deals_thanks(p->s, id)) { snprintf(h, sizeof h, "If they win, you get %s", dollars(u_, (double)deals_thanks(p->s, id))); say(p, F_BOLD, 16, x + 26 * k, y, LEFT, GAIN, 1, "%s", h); y += 28 * k; } } y += 10 * k; y = deals(p, x, y, id, 0); y = deals(p, x, y, id, 1); if (button(p, W_BOOKS + 78, x, y - 14 * k, x + 284 * k, y + 26 * k, B_QUIET, 16, id ? "See all its trade" : "See all your trade")) u->tool = TOOL_TRADE, u->trade = (uint32_t)id; y += 56 * k; }
    say(p, F_TEXT, 15, x, y, LEFT, FAINT, 1, "In the ground, of all there is in the world"); y += 25 * k; float at = x; for (int o_ = 0; o_ < 3; o_++) if (ore(c, o_) >= .1f) { disc(p, at + 6 * k, y - 5.5f * k, 6 * k, 0, SHINE[o_], 1); at += 18 * k; at += say(p, F_BOLD, 16, at, y, LEFT, TEXT, 1, ore(c, o_) < 1 ? "%s %.1f%%" : "%s %.0f%%", ORE[o_], (double)ore(c, o_)) + 14 * k; }
    if (at == x) say(p, F_BOLD, 16, x, y, LEFT, TEXT, 1, "Nothing");
    card_to(p, lid, y + 20 * k); const float X = x + 280 * k, Y = 44 * k; const int shut = over(p, X - 20 * k, Y - 20 * k, X + 20 * k, Y + 20 * k); disc(p, X, Y, (16 + warm(p, W_VIEW + 14, shut)) * k, 0, INSET, 1); icon(p, I_CLOSE, X, Y, 13, TEXT, 1, 1); if (shut && p->f->click) u->nation = 0; p->plain = plain; p->a = a;
}
void atlas(void *pen) {
    Pen *p = pen; const Globe *g = &p->s->globe; const Face *f = p->f; Ui *u = p->u; const float k = p->k, W = f->w, H = f->h; const Nations *w = &p->s->world.earth.n; find_middles(); p->deep = 0; // what follows lies on the cards
    p->a = (u->hidden ? 0 : 1) * ramp(.80f, 1, g->mix) * (1 - u->warm[W_RANK]) * (1 - u->warm[W_BOOKS + 79]) * (1 - u->warm[W_ORDER + 40]); if (f->key == KEY_ESC) { if (u->nation) u->nation = 0; else p->d->globe = 1; }
    static const char *const NAME[] = {"Earth", "Countries", "Minerals", "Blueprint"}; static const int ART[] = {I_EARTH, I_FLAG, I_GEM, I_GRID};
    // The four ways to look at it, round or flat, and the way home.
    { const int n = w->made ? 7 : 6; const float all = (24 + 102 * (float)n + 20 * (float)(n - 4) - 4) * k, y = H - 102 * k; float x = W / 2 - all / 2; const int plain = p->plain; p->plain = 0; keep_clear(p, x - 8 * k, H - 124 * k, x + all + 8 * k, H, 1); x += 12 * k;
        const float gap = 122 * k, step = 102 * k; if (view_button(p, 5, x, y, I_HOUSE, "Go home", 0)) p->d->globe = 1; x += gap;  for (int i = 0; i < VIEWS; i++, x += step) if (view_button(p, i, x, y, ART[i], NAME[i], g->view == (uint32_t)i)) p->d->show = 1 + i;
        x += gap - step;  if (view_button(p, 4, x, y, I_MAP, "Flat map", (int)g->flat)) p->d->show = 1 + VIEWS; x += gap; if (w->made) {  if (view_button(p, 6, x, y, I_RANK, "Ranking", 0)) u->tool = TOOL_RANK; } p->plain = plain; }
    if (f->key >= KEY_SURVEY && f->key <= KEY_WORLDS) p->d->show = 1 + f->key - KEY_SURVEY; if (f->key == KEY_4) p->d->show = 1 + VIEW_CHART; if (f->key == KEY_5) p->d->show = 1 + VIEWS;
    { const float a = p->a; p->a *= 1 - u->nation_in; compass(p, W - 48 * k, H - 64 * k, g->now.turn); p->a = a; }
    if (!w->made) { const int plain = p->plain; p->plain = 0; title(p); p->plain = plain; } legend(p, ease(&u->legend, g->view == VIEW_ORE, 8, f->dt)); trade(p); wars(p); page(p); p->deep = 1; /* what you read lies on top of the arcs */ home_name(p); names(p);
    // Point at a country and it rises; click it for its page.
    if (g->hover < COUNTRIES && !(p->d->hot & (HOT_HAND | HOT_COVER))) { p->d->hot |= HOT_POINT; const float n = u->warm[W_NATION + g->hover]; if (n < .5f && g->hover) { const float w = wide(p, F_BIG, 18, COUNTRY[g->hover].name) / 2; say(p, F_BIG, 18, clampf(f->x, w + 10 * k, W - w - 10 * k), f->y - 20 * k, MIDDLE, WHITE, 1 - 2 * n, "%s", COUNTRY[g->hover].name); }
        if (f->click) { u->nation = g->hover + 1; const float *m = NATION[g->hover].at; if (g->now.dist > .9f && !g->flat) { p->d->go[0] = atan2f(m[0], m[2]) * 57.29578f; p->d->go[1] = asinf(m[1]) * 57.29578f; p->d->go[2] = clampf(NATION[g->hover].r * 5, .55f, 1.7f); } } }
    else if (f->click && !(p->d->hot & (HOT_HAND | HOT_COVER))) u->nation = 0;
}

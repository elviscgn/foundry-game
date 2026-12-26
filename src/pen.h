// What the menus are drawn with: light cards with dark letters, buttons, names on the world. Green is always something you can do, blue what you picked, red what is wrong.
#pragma once
#include "portrait.h"
#include "noise.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { WHITE = 0xffffff, RED = 0xf0563a, NAVY = 0x051a30, DEEP = 0x74a6e0, TEAL = 0x14606b }; // DEEP: what a bright sky is multiplied with
enum { PAPER = 0x0a2233, INSET = 0x2b5468, RULE = 0x5f8297, TEXT = 0xffffff, FAINT = 0xdce8ee, GO = 0xd63e1c, GAIN = 0x8bebb4, LOSS = 0xffc9ba, PICK = 0xf0563a, SHADOW = 0x051a30, RED_INK = 0xd63e1c }; // the whole colour scheme: white words straight on the world, red for what you can do
enum { LEFT, MIDDLE, RIGHT };
enum { W_TOOL = 0, W_PLACE = 8, W_VEIN = 20, W_LAND = 68, W_GO = 82, W_BACK, W_NEXT, W_SHUT, W_TOWN = 92, W_DESK = 128, W_EARTH = 200, W_VIEW, W_NATION = 216, W_FRONT = 270, W_MENU = 280, W_NORTH = 286, W_RANK = 290, W_GOODS = 698, W_BOOKS = 640, W_ORDER = 384, W_PANEL = 720, W_MARKET = 740 }; // who uses which number in Ui.warm
static const uint32_t SHINE[3] = ORE_LIGHT; // from IRON on
typedef struct { State *s; Ui *u; const Type *t; const Face *f; const View3 *v; Quad *q; Did *d; float k, a, slow, taken[64][5]; int ntaken, plain, deep; uint32_t hole; Quad *glow; } Pen; // deep: this lies on the world, below the cards: where a card is, the mouse is not for it. hole: what shows through a white icon, 0 is navy. glow: the last letter. plain: write without any dark ground, on a button. k: size of everything, a: how solid, slow: seconds since the letters began to appear one by one, or below 0. taken: where labels can't go

static float ease(float *x, float to, float speed, float dt) { return *x += (to - *x) * (1 - expf(-speed * dt)); }
static Quad *quad(Pen *p, uint32_t kind, float x0, float y0, float x1, float y1, uint32_t rgb, float alpha) {
    static Quad none; alpha = clampf(alpha * p->a, 0, 1); if (alpha < .004f || p->d->n >= QUADS) return &none;
    Quad *q = &p->q[p->d->n++]; *q = (Quad){.box = {x0, y0, x1, y1}, .col = (uint32_t)(alpha * 255 + .5f) << 24 | rgb, .kind = kind}; return q;
}
static void round_box(Pen *p, float x0, float y0, float x1, float y1, float r, float line, uint32_t rgb, float alpha) { Quad *q = quad(p, Q_ROUND, x0, y0, x1, y1, rgb, alpha); q->p = r; q->q = line; } // line 0: filled
static void disc(Pen *p, float x, float y, float r, float line, uint32_t rgb, float alpha) { round_box(p, x - r, y - r, x + r, y + r, r, line, rgb, alpha); }
static void dim(Pen *p, float x0, float y0, float x1, float y1, float soft, float light, float alpha) { Quad *q = quad(p, Q_DIM, x0 - soft, y0 - soft, x1 + soft, y1 + soft, NAVY, alpha); q->p = soft; q->q = light; } // only as dark as it takes to leave this much light

// ---- writing ----
static int next(const char **s) { const uint8_t *c = (const uint8_t *)*s; if (c[0] == 0xe2 && c[1] && c[2]) { *s += 3; return 95; } if (c[0] == 0xc2 && c[1]) { *s += 2; return 96; } ++*s; return c[0] < 32 || c[0] > 126 ? '?' - 32 : c[0] - 32; }
static float wide(const Pen *p, int font, float size, const char *s) { float x = 0; for (int a = -1, b; *s; a = b) { b = next(&s); x += p->t->g[font][b].adv + (a < 0 ? 0 : p->t->kern[font][a][b]); } return x * size * p->k; }
static void letters(Pen *p, const Glyph *g, float x, float y, float e, uint32_t kind, uint32_t rgb, float alpha) { static Quad none; p->glow = &none; if (g->u1 <= g->u0) return; Quad *q = p->glow = quad(p, kind, x + g->x0 * e, y + g->y0 * e, x + g->x1 * e, y + g->y1 * e, rgb, alpha); memcpy(q->tex, &g->u0, sizeof q->tex); q->p = e; }
static uint32_t ink(char c) { static const uint32_t INK[26] = {['a' - 'a'] = 0x4b5b6e, ['b' - 'a'] = 0x2180de, ['c' - 'a'] = 0x3a98dc, ['g' - 'a'] = 0x34a853, ['k' - 'a'] = 0x94582f, ['m' - 'a'] = 0xc9482f, ['n' - 'a'] = 0x12304f, ['o' - 'a'] = 0xe9651a, ['s' - 'a'] = 0x7c90a5, ['t' - 'a'] = 0x0fa39d, ['w' - 'a'] = WHITE, ['y' - 'a'] = 0xffb224}; return INK[(c | 32) - 'a']; }
static void icon(Pen *p, int i, float x, float y, float size, uint32_t rgb, float alpha, float ground) { // navy on a white button takes on its own colours if the style has them. ground below 1: how much light may be left around it on the world
    const Glyph *g = &p->t->icon[i * LAYERS]; const char *c = &p->t->ink[i * LAYERS]; const int n = p->t->layers[i], own = rgb == NAVY && p->f->icons != STYLE_SOLID; size *= p->k; x -= size / 2; y -= size / 2;
    if (ground < 1) for (int l = 0; l < n; l++) if (c[l] >= 'a') letters(p, g + l, x, y, size, Q_GLOW, NAVY, alpha), p->glow->q = ground;
    for (int l = 0; l < n; l++) letters(p, g + l, x, y, size, Q_TEXT, own ? ink(c[l]) : c[l] >= 'a' ? rgb : rgb == NAVY ? WHITE : p->hole ? p->hole : NAVY, alpha);
}
static float say(Pen *p, int font, float size, float x, float y, int side, uint32_t rgb, float alpha, const char *how, ...) __attribute__((format(printf, 9, 10)));
static float say(Pen *p, int font, float size, float x, float y, int side, uint32_t rgb, float alpha, const char *how, ...) { // returns how wide it was. Light letters on ground that is never too bright
    char s[200]; va_list v; va_start(v, how); vsnprintf(s, sizeof s, how, v); va_end(v); const float w = wide(p, font, size, s), e = size * p->k; x -= w * (float)side / 2; if (alpha * p->a < .004f) return w;
    const float huge = ramp(30, 90, size); if (!p->plain) dim(p, x, y - e * .62f, x + w, y + e * .06f, fmaxf(e * 1.05f, 20 * p->k), .38f, alpha * (1 - huge));
    for (int pass = p->plain; pass < 2; pass++) { float at = x; int a = -1, n = 0; for (const char *c = s; *c; n++) { int b = next(&c); const Glyph *g = &p->t->g[font][b]; if (a >= 0) at += p->t->kern[font][a][b] * e; a = b; float in = p->slow < 0 ? 1 : ramp(0, .5f, p->slow - n * .05f);
        letters(p, g, at, y + (1 - in) * e * .22f, e, pass ? Q_TEXT : Q_GLOW, pass ? rgb : NAVY, in * alpha); if (!pass) p->glow->q = mixf(.10f, .24f, huge); at += g->adv * e; } }
    return w;
}
static inline const char *commas(char out[24], double x) { char t[24]; snprintf(t, sizeof t, "%.0f", x); int n = (int)strlen(t), o = 0; for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) out[o++] = ','; out[o++] = t[i]; } out[o] = 0; return out; }
static inline void ui_home(Ui *u) { if (!u->leave) u->kind = LAND_ZANZIBAR, u->seed = 1, u->leave = 1e-3f, u->tool = TOOL_NONE; } // back to your own country from an island you were only looking at
#define ITEM 100 // the game counts in kilos, the player in items: one is a crate of 100 kilos. Nobody ever reads a weight
static inline const char *items(char out[24], double kg) { return commas(out, floor(kg / ITEM + .5)); }

__attribute__((unused)) static void line(Pen *p, float x0, float y0, float x1, float y1, float thick, uint32_t rgb, float alpha) { Quad *q = quad(p, Q_LINE, fminf(x0, x1), fminf(y0, y1), fmaxf(x0, x1), fmaxf(y0, y1), rgb, alpha); q->p = thick / 2; q->q = (x1 - x0) * (y1 - y0) < 0 ? -1 : 1; }
__attribute__((unused)) static float round_up(float x) { const float ten = powf(10, floorf(log10f(fmaxf(x, 1e-3f)))), r = x / ten; return (r <= 1 ? 1 : r <= 2 ? 2 : r <= 2.5f ? 2.5f : r <= 5 ? 5 : 10) * ten; } // the next round number up

// ---- the mouse ----
static int on_card(const Pen *p) { const Ui *u = p->u; for (int i = 0; i < u->lids[0]; i++) { const float *r = u->lid[0][i]; if (p->f->x >= r[0] && p->f->x <= r[2] && p->f->y >= r[1] && p->f->y <= r[3]) return 1; } return 0; }
static int over(Pen *p, float x0, float y0, float x1, float y1) { const Face *f = p->f; if (p->deep && on_card(p)) return 0; int in = p->a > .5f && f->x >= x0 && f->x <= x1 && f->y >= y0 && f->y <= y1; if (in) p->d->hot |= HOT_HAND; return in; }
static float warm(Pen *p, int id, int on) { return ease(&p->u->warm[id], on ? 1 : 0, 14, p->f->dt); }

static void mini(Pen *p, int i, float x, float y, float size, float alpha) { // a model standing on its button
    const float u = (float)(i % MINIS), v = (float)(i / MINIS), n = (float)((PORTRAITS + MINIS - 1) / MINIS); Quad *q = quad(p, Q_MINI, x - size / 2, y - size / 2, x + size / 2, y + size / 2, WHITE, alpha); q->tex[0] = u / MINIS; q->tex[1] = v / n; q->tex[2] = (u + 1) / MINIS; q->tex[3] = (v + 1) / n;
}
__attribute__((unused)) static void good(Pen *p, int g, float x, float y, float size, float a) { mini(p, portrait(-1 - g), x, y, size, a); } // one of the goods, as itself
__attribute__((unused)) static void knob(Pen *p, float x, float y, float r, int art, float size, float in, float on) { // every button is the same white disc, red while it is on
    r *= p->k * (1 + .06f * in + .05f * on); dim(p, x - r * .6f, y - r * .5f, x + r * .6f, y + r * .7f, r * .9f, .16f, 1); const int bright = p->f->icons == STYLE_BRIGHT; uint32_t face = WHITE; if (bright) { static const uint32_t FACE[] = {0x1f6fc8, 0x0c7d79, 0x237d3d, 0xb5540f, 0x7452c8, 0x33475f}; const char c = p->t->ink[art * LAYERS]; face = FACE[c == 'b' || c == 'c' ? 0 : c == 't' ? 1 : c == 'g' || c == 'k' ? 2 : c == 'y' || c == 'o' || c == 'm' ? 3 : c == 's' ? 4 : 5]; }
    const int toy = p->f->icons == STYLE_TOYS ? portrait(art) : -1; if (toy >= 0) { disc(p, x, y, r, 0, WHITE, 1); disc(p, x, y, r + 1.5f * p->k * on, 3.5f * p->k, RED, on); mini(p, toy, x, y - r * .10f, r * (2.45f + .15f * in), 1); return; }
    disc(p, x, y, r, 0, face, 1); if (bright) disc(p, x, y, r, 2 * p->k, WHITE, 1); disc(p, x, y, r, 0, RED, on); if (p->f->icons != STYLE_SOLID && !bright) size *= 1.1f; if (bright) { p->hole = on > .5f ? RED : face; icon(p, art, x, y, size, WHITE, 1, 1); } else { icon(p, art, x, y, size, NAVY, 1 - on, 1); p->hole = RED; icon(p, art, x, y, size, WHITE, on, 1); } p->hole = 0;
}

// ---- cards ----
__attribute__((unused)) static int picture(int art) { return art == I_ORDERS || art == I_TRADE ? -18 : art == I_POWER ? I_GENERATOR : art == I_PEOPLE || art == I_RANK ? I_HOUSE : art; } // the model that stands for something without one of its own
__attribute__((unused)) static int card(Pen *p, float x0, float y0, float x1, float y1, float r) { // everything on it is written with p->plain = 1. Returns its place, for card_to
    const float k = p->k, b = 84 * k; Ui *u = p->u; const int at = (int)p->d->n; Quad *q = quad(p, Q_SOFT, x0 - b, y0 - b, x1 + b, y1 + b, SHADOW, .84f); q->q = 82 * k; q->p = fminf(60 * k, fminf(y1 - y0, x1 - x0) / 2); round_box(p, x0, y0, x1, y1, r * k, 0, SHADOW, .02f); if ((int)p->d->n != at + 2) return -1;
    if (p->a > .5f && u->lids[1] < 20) { float *l = u->lid[1][u->lids[1]++]; l[0] = x0; l[1] = y0; l[2] = x1; l[3] = y1; if (p->f->x >= x0 && p->f->x <= x1 && p->f->y >= y0 && p->f->y <= y1) p->d->hot |= HOT_COVER; } return at;
}
__attribute__((unused)) static void card_to(Pen *p, int at, float y1) { // once it is known how much is on the last card: where it ends
    if (at < 0) return; p->q[at].box[3] = y1 + 84 * p->k; p->q[at + 1].box[3] = y1; Ui *u = p->u; if (p->a <= .5f || !u->lids[1]) return; float *l = u->lid[1][u->lids[1] - 1]; l[3] = y1; if (p->f->x >= l[0] && p->f->x <= l[2] && p->f->y >= l[1] && p->f->y <= y1) p->d->hot |= HOT_COVER;
}
__attribute__((unused)) static int wrapped(Pen *p, int font, float size, float x, float y, float room, float step, uint32_t rgb, const char *what) { // on as many lines as it takes. Returns how many
    char l[160]; int n = 0; while (*what) { int end = 0, best = 0; for (int i = 0; i < 159; i++) { if (what[i] && what[i] != ' ') continue; memcpy(l, what, (size_t)i); l[i] = 0; end = i; if (!best || wide(p, font, size, l) <= room) best = i; else break; if (!what[i]) break; } (void)end; if (!best) break; memcpy(l, what, (size_t)best); l[best] = 0; say(p, font, size, x, y + (float)n * step * p->k, LEFT, rgb, 1, "%s", l); n++; what += best; while (*what == ' ') what++; } return n;
}
enum { W_TABS = 832, W_ROAD = 840, W_ARMY = 860 }; // which numbers in Ui.warm: five for the tabs of the world pages
__attribute__((unused)) static const char *const WORLD_TABS[] = {"Ranking", "Trade", "War", "The Earth"};
__attribute__((unused)) static const char *const OWN_TABS[] = {"Inventory", "Treasury"};
enum { W_PURSE = 844, W_STUCK = 853 }; // the purse has 844 to 852
__attribute__((unused)) static void pill(Pen *p, float x0, float y0, float x1, float y1, float r) { // a small card that is only read: the mouse goes through it
    const float k = p->k, b = 16 * k; Quad *q = quad(p, Q_SOFT, x0 - b, y0 - b + 5 * k, x1 + b, y1 + b + 5 * k, SHADOW, .60f); q->p = r * k; q->q = b;
}
enum { B_GO, B_QUIET, B_OFF }; // something you can do, something smaller, something you can't do now
__attribute__((unused)) static int button(Pen *p, int id, float x0, float y0, float x1, float y1, int kind, float size, const char *what) { // is it clicked?
    const float k = p->k, r = fminf(14 * k, (y1 - y0) * .28f); const int in = kind != B_OFF && over(p, x0, y0, x1, y1); const float g = warm(p, id, in) * k; const int was = p->plain; p->plain = 1; if (kind == B_GO) { Quad *q = quad(p, Q_SOFT, x0 - 9 * k, y0 - 5 * k, x1 + 9 * k, y1 + 12 * k, GO, .30f); q->p = r; q->q = 9 * k; }
    round_box(p, x0 - g, y0 - g, x1 + g, y1 + g, r + g, 0, kind == B_GO ? GO : INSET, 1); if (kind == B_QUIET && g > .01f) round_box(p, x0 - g, y0 - g, x1 + g, y1 + g, r + g, 1.5f * k, PICK, g / k); say(p, F_BIG, size, (x0 + x1) / 2, (y0 + y1) / 2 + size * .345f * k, MIDDLE, kind == B_GO ? WHITE : kind == B_OFF ? FAINT : TEXT, 1, "%s", what); p->plain = was; return in && p->f->click;
}
__attribute__((unused)) static float fit(const Pen *p, int font, float size, float room, const char *what) { const float w = wide(p, font, size, what); return w > room ? size * room / w : size; } // smaller letters where the words would not fit
__attribute__((unused)) static int choice(Pen *p, int id, float x, float y, float w, float h, int on, const char *what) { // one of a few words next to each other. Is it clicked?
    const float k = p->k; const int in = !on && over(p, x, y, x + w, y + h); const float g = warm(p, id, in || on); if (g > .01f) round_box(p, x, y, x + w, y + h, 11 * k, 0, INSET, on ? 1 : .6f * g); say(p, F_BIG, 20, x + w / 2, y + h / 2 + 7 * k, MIDDLE, on ? TEXT : FAINT, 1, "%s", what); return in && p->f->click;
}
__attribute__((unused)) static int sheet(Pen *p, float in, float *x, float *y, float *x1, float y1, int id, const char *const *tab, int n, int on, int live, int *shut) { // a page: the world out of focus fills the screen, and the words lie on it. x, y: where its own part begins, x1: its right side. Returns the tab that was clicked, or -1. id: two for the page, then one for every tab
    const float k = p->k, W = p->f->w; quad(p, Q_BLUR, 0, 0, W, p->f->h, NAVY, 1)->p = 1; p->d->hot |= live ? HOT_COVER : 0; (void)y1; const float top = 100 * k + (1 - in) * 14 * k; *x = W / 2 - 530 * k; *x1 = W / 2 + 530 * k; int hit = -1; float at = *x + 18 * k;
    for (int i = 0; i < n; i++) { const float w = wide(p, F_BIG, 30, tab[i]); const int o = i != on && live && over(p, at - 8 * k, top, at + w + 8 * k, top + 48 * k); const float g = warm(p, id + 2 + i, o || i == on); say(p, F_BIG, 30, at, top + 34 * k, LEFT, i == on ? WHITE : FAINT, .72f + .28f * g, "%s", tab[i]); if (i == on) round_box(p, at, top + 46 * k, at + w, top + 49.5f * k, 1.7f * k, 0, RED, 1); if (o && p->f->click) hit = i; at += w + 34 * k; }
    const float cx = *x1 - 36 * k, cy = top + 24 * k; const int c = live && over(p, cx - 24 * k, cy - 24 * k, cx + 24 * k, cy + 24 * k); knob(p, cx, cy, 19, I_CLOSE, 20, warm(p, id, c), 0); *shut = c && p->f->click; *y = top + 62 * k; return hit;
}

__attribute__((unused)) static void compass(Pen *p, float x, float y, float turn) { // comes up once the view is turned away from north. The red end points there, and a click turns you back
    const float k = p->k, r = 21 * k, off = fabsf(remainderf(turn, 6.2831853f)), was = p->u->warm[W_NORTH], a = p->a; p->a *= ease(&p->u->warm[W_NORTH], off > .02f, 8, p->f->dt); if (p->u->warm[W_NORTH] < .01f) { p->a = a; return; }
    const int in = was > .5f && over(p, x - 27 * k, y - 27 * k, x + 27 * k, y + 27 * k); const float lit = warm(p, W_NORTH + 1, in), c = -sinf(turn), s = -cosf(turn), R = r * (1 + .06f * lit);
    dim(p, x - r * .6f, y - r * .5f, x + r * .6f, y + r * .7f, r * .9f, .16f, 1); disc(p, x, y, R, 0, WHITE, 1); for (int end = 1; end >= -1; end -= 2) for (int i = 0; i < 14; i++) { const float t = i / 13.f, d = t * R * .74f * (float)end; disc(p, x + c * d, y + s * d, mixf(5.2f, .9f, t) * k, 0, end > 0 ? RED : 0xa9b6c4, 1); }
    disc(p, x, y, 1.9f * k, 0, WHITE, 1); if (lit > .02f) say(p, F_BOLD, 15, x - R - 10 * k, y + 5 * k, RIGHT, WHITE, lit, "Face north"); if (in && p->f->click) p->d->north = 1; p->a = a;
}

// ---- names on the world ----
static int behind_house(const State *s, const float eye[3], float x, float y, float z) { // is a building in the way?
    for (int i = 0; i < s->nblocks; i++) {
        const Block *b = &s->blocks[i]; const float ax = eye[0] - b->x, az = eye[2] - b->z, bx = x - b->x, bz = z - b->z, from[2] = {ax * b->c + az * b->s, az * b->c - ax * b->s}, to[2] = {bx * b->c + bz * b->s, bz * b->c - bx * b->s}, half[2] = {b->hw, b->hd};
        if (fabsf(to[0]) < half[0] + 1 && fabsf(to[1]) < half[1] + 1) continue; // the one it stands on
        float t0 = 0, t1 = 1; for (int a = 0; a < 2; a++) { float d = to[a] - from[a]; if (fabsf(d) < 1e-6f) { if (fabsf(from[a]) > half[a]) t1 = -1; continue; } float p = (-half[a] - from[a]) / d, q = (half[a] - from[a]) / d; t0 = fmaxf(t0, fminf(p, q)); t1 = fminf(t1, fmaxf(p, q)); }
        if (t0 < t1 && fminf(mixf(eye[1], y, t0), mixf(eye[1], y, t1)) < b->top) return 1;
    }
    return 0;
}
static int in_sight(const State *s, const float eye[3], float x, float y, float z) { if (behind_house(s, eye, x, y, z)) return 0; for (float t = .03f; t < .97f; t += .01f) if (mixf(eye[1], y, t) < ground_at(s, mixf(eye[0], x, t), mixf(eye[2], z, t))) return 0; return 1; }
static void keep_clear(Pen *p, float x0, float y0, float x1, float y1, int words) { if (p->ntaken < 64) { float *r = p->taken[p->ntaken++]; r[0] = x0; r[1] = y0; r[2] = x1; r[3] = y1; r[4] = (float)words; } }
#define NAME_WAIT .6f
__attribute__((unused)) static float label(Pen *p, int id, float x, float y, float z, float dist, uint32_t dot, int art, const char *name, const char *more, int through, int ready) { // a name on a thin line above a place. Click it to fly there. through: also when something is in front of it. Returns how lit it is
    // A name that shows is not so quick to go: a hill has to hide more of it, and it may come closer to the edge.
    const float k = p->k, W = p->f->w, H = p->f->h; float *const was = &p->u->warm[id]; const float edge = *was > .3f && *was < 1.5f ? 10 * k : 24 * k; float at[2], sx = 0, sy = 0; int ok = p->a > .02f && cam_point(p->v, x, y, z, at), clear = 1; if (ok) { sx = W / 2 + at[0] * H / 2; sy = H / 2 - at[1] * H / 2; clear = in_sight(p->s, p->v->eye, x, y + (*was > .3f && *was < 1.5f ? 7 : 2), z); ok = ready && sx > edge && sx < W - edge && sy > 66 * k + edge && sy < H - 16 * k - edge; }
    const float size = more ? 18 : art >= 0 ? 17 : 15, w = (fmaxf(wide(p, F_BIG, size, name), more ? wide(p, F_TEXT, 14, more) : 0) + (art >= 0 ? more ? 40 * k : 34 * k : 0)) / 2 + 8 * k, tall = (more ? 42 : art >= 0 ? 28 : 21) * k; float up = 0, mx = 0, side = 0; int fits = 0; // mx: the middle of the words, kept on the screen
    for (int n = 0; ok && n < 21 && !fits; n++) { // above the place, nearest first, then hanging below it. Clear of other words and lines, and its own line crosses no words. If that can't be, it stays away
        static const float SIDE[3] = {0, -1, 1}; const int row = n / 3; side = SIDE[n % 3]; up = row < 5 ? (44 + 26 * (float)row) * k : (row == 5 ? -24 : -50) * k - tall; mx = clampf(sx + side * (w - 12 * k), w + 14 * k, W - w - 14 * k); const float y1 = sy - up, y0 = y1 - tall, l0 = up > 0 ? y1 : sy, l1 = up > 0 ? sy : y0; fits = y0 > 88 * k /* the top belongs to your country and the treasury */ && y1 < H - 12 * k;
        for (int i = 0; i < p->ntaken && fits; i++) { const float *r = p->taken[i]; if (r[4] == -(float)id) continue; if (mx + w > r[0] && mx - w < r[2] && y1 > r[1] && y0 < r[3]) fits = 0; if (r[4] > 0 && sx > r[0] - 4 * k && sx < r[2] + 4 * k && l1 > r[1] && l0 < r[3]) fits = 0; } }
    // From above to below it fades over. No blinking: something in the way for a moment only dims it a little, but once it goes it goes, and it is back when it has had room for a while and the view is nearly still.
    float *seen = was, *lift = was + 1, *lean = was + 2; // seen: 0 to 1 how much it shows, 2 to 3 the same on its way out, below 0 the seconds left to wait. While it waits, the other two hold where it was on the screen
    if (*seen < 0) { const int calm = hyp(sx - *lift, sy - *lean) < .12f * W * p->f->dt; *lift = sx; *lean = sy; *seen = ok && fits && (clear || through) && calm ? fminf(*seen + p->f->dt, 0) : -NAME_WAIT; return 0; }
    if (*seen < .02f) *lift = up / k, *lean = side;
    const int room = ok && fits && up * *lift > 0; ok = room && (clear || through); if (*seen < 1.5f && (!room || (!ok && *seen < .6f))) *seen += 2;
    float lit = *seen < 1.5f ? *seen : *seen - 2; const int leaves = *seen > 1.5f; ok &= !leaves; ease(&lit, ok, ok ? 9 : leaves ? 16 : 2, p->f->dt); *seen = !leaves ? lit : lit > .02f ? lit + 2 : -NAME_WAIT; if (room) ease(lift, up / k, 12, p->f->dt), ease(lean, side, 12, p->f->dt); if (lit < .01f || !(sx || sy)) return 0;
    up = *lift * k; mx = clampf(sx + *lean * (w - 12 * k), w + 14 * k, W - w - 14 * k); const float l0 = up > 0 ? sy - up + 5 * k : sy, l1 = up > 0 ? sy : sy - up - tall - 1 * k; if (room) keep_clear(p, mx - w, sy - up - tall, mx + w, sy - up, 1), keep_clear(p, sx - 3 * k, l0 - 5 * k, sx + 3 * k, l1 + 5 * k, 0);
    const int in = ok && over(p, mx - w, fminf(sy - 6 * k, sy - up - tall), mx + w, fmaxf(sy + 6 * k, sy - up)); if (in) p->d->hot |= HOT_SIGN; const float a = p->a; p->a *= lit; dim(p, sx, l0, sx, l1, 6 * k, .25f, .8f);
    round_box(p, sx - .8f * k, l0, sx + .8f * k, l1, .8f * k, 0, in ? RED : WHITE, .95f); disc(p, sx, sy, (in ? 6.4f : 5.2f) * k, 0, NAVY, .55f); disc(p, sx, sy, (in ? 5 : 3.8f) * k, clear || in ? 0 : 1.4f * k, in ? RED : dot, 1);
    if (art >= 0) { knob(p, mx - w + 21 * k, sy - up - (more ? 21 : 14) * k, more ? 16 : 13, art, more ? 20 : 17, in, dot == RED ? 1 : in); say(p, F_BIG, size, mx - w + (more ? 45 : 42) * k, sy - up - (more ? 24 : 8) * k, LEFT, WHITE, 1, "%s", name); if (more) say(p, F_TEXT, 14, mx - w + 45 * k, sy - up - 5 * k, LEFT, WHITE, .95f, "%s", more); } else say(p, F_BIG, size, mx, sy - up - (more ? 20 : 4) * k, MIDDLE, WHITE, 1, "%s", name); if (more && art < 0) say(p, F_TEXT, 14, mx, sy - up - 2 * k, MIDDLE, WHITE, .92f, "%s", more);
    p->a = a; if (in && p->f->click) { p->d->go[0] = x; p->d->go[1] = z; p->d->go[2] = dist; } return in ? lit : 0;
}

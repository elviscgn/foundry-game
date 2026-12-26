// You at the front, on foot. Every soldier you hit is one you can see, and each stands for several of theirs, so your shots move the war.
#include "game.h"
#include "countries.h"
#include "noise.h"
#include "pen.h"
static int32_t since(uint32_t now, uint32_t then) { return (int32_t)(now - then); }
static int free_here(const State *s, float x, float z) { if (ground_at(s, x, z) < .6f) return 0; for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; const float dx = x - b->x, dz = z - b->z; if (fabsf(dx * b->c + dz * b->s) < b->hw + 4 && fabsf(-dx * b->s + dz * b->c) < b->hd + 4) return 0; } return 1; }
static int trees_ahead(const State *s, float x, float z, float nx, float nz) { // trees right in front of you: 9 m ahead, 3 m to each side
    int n = 0; const uint32_t all = s->cell[NPATCH * NPATCH]; for (uint32_t i = 0; i < all; i++) { const Inst *k = &s->inst[i]; const float dx = k->p[0] - x, dz = k->p[2] - z, on = dx * nx + dz * nz; if (on < -2 || on > 9 || fabsf(dz * nx - dx * nz) > 3 || (k->c == 0 && k->s == 0) || !is_plant(s->what[i])) continue; n++; } return n; }
static int wall(State *s) { // sandbags a little behind the front line, between two groups of your soldiers. 1: there is a place
    Gunner *g = &s->gunner; const Front f = war_front(s, 0); static const float SIDE[8] = {7, -7, 21, -21, 35, -35, 49, -49}; float best = 1e9f; int ok = 0;
    for (int back = 8; back < 40 && !ok; back += 8) for (int i = 0; i < 8; i++) { const float d = f.line - (float)back, x = f.at.x + f.n.x * d - f.n.z * SIDE[i], z = f.at.z + f.n.z * d + f.n.x * SIDE[i]; float far = g->on ? hyp(x - s->player.pos[0], z - s->player.pos[2]) : fabsf(SIDE[i]); if (far < best && free_here(s, x, z) && (far += 25 * (float)trees_ahead(s, x, z, f.n.x, f.n.z)) < best) best = far, g->wx = x, g->wz = z, ok = 1; }
    g->wall = f.line; g->wturn = atan2f(f.n.z, f.n.x); return ok;
}
static int in_wall(const State *s, float x, float y, float z) { for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; const float dx = x - b->x, dz = z - b->z; if (y < b->top && fabsf(dx * b->c + dz * b->s) < b->hw && fabsf(-dx * b->s + dz * b->c) < b->hd) return 1; } return 0; }
static int clear_to(const State *s, const float e[3], float x, float y, float z) { const float l = hyp(x - e[0], z - e[2]); for (float t = 1.5f; t < l - 1; t += 1) { const float u = t / l, X = mixf(e[0], x, u), Y = mixf(e[1], y, u), Z = mixf(e[2], z, u); if (ground_at(s, X, Z) > Y || in_wall(s, X, Y, Z)) return 0; } return 1; }
static void face_them(State *s) { // look at the nearest of them that you can see
    static Foe foe[FOES]; Player *p = &s->player; const int n = war_foes(s, foe); const float e[3] = {p->pos[0], p->pos[1] + 1.68f, p->pos[2]}; float best = 1e9f; for (int i = 0; i < n; i++) { const float x = foe[i].x - e[0], z = foe[i].z - e[2], d = hyp(x, z); if (d < best && d > 8 && clear_to(s, e, foe[i].x, foe[i].y + foe[i].tall * .7f, foe[i].z)) best = d, p->yaw = atan2f(x, -z), p->pitch = atan2f(foe[i].y + 2 - e[1], d); }
}
int gunner_may(const State *s) { return s->world.siege.stage == WAR_FIGHT && !s->gunner.on && since(s->world.play.tick, s->gunner.back) >= 0; }
void gunner_join(State *s) {
    Gunner *g = &s->gunner; if (!gunner_may(s)) return; *g = (Gunner){.health = 100, .rounds = 0, .spared = 600, .dry = s->world.play.tick}; if (!wall(s)) return; if (deals_free(s, G_AMMO) >= AMMO_LOAD) war_loads(s), g->rounds = GUN_ROUNDS;
    const Pose keep = s->world.cam.now; g->on = 1; player_place(s, g->wx, g->wz, atan2f(cosf(g->wturn), -sinf(g->wturn)), -.02f); g->wx = s->player.pos[0]; g->wz = s->player.pos[2]; face_them(s);
    Cam *c = &s->world.cam; c->now = c->prev = c->goal = keep; c->trip = 0; s->follow = 0; s->ui.tool = TOOL_NONE; s->ui.front = s->ui.look = 0; if (s->world.play.speed > 1) s->world.play.speed = 1; // you drop in from where you were looking
}
static void leaves(State *s, uint32_t wait) { Gunner *g = &s->gunner; g->on = 0; g->back = s->world.play.tick + wait; if (s->world.cam.mode == CAM_FOOT) cam_up(s); }
static void dust(State *s, float x, float y, float z, uint32_t col) { for (int i = 0; i < 5; i++) { Chip *c = &s->chips[s->nextchip++ % 48]; const int k = (int)s->nextchip; *c = (Chip){.p = {x, y + .05f, z}, .v = {3 * (rnd(k, 1, 71) - .5f), 1.5f + 2 * rnd(k, 2, 71), 3 * (rnd(k, 3, 71) - .5f)}, .col = col, .life = 30}; } }
static void shoot(State *s) {
    static Foe foe[FOES]; Gunner *g = &s->gunner; Player *p = &s->player; Siege *w = &s->world.siege; const int n = war_foes(s, foe); const uint32_t k = ++g->shots; g->rounds--; g->next = s->world.play.tick + GUN_EVERY;
    const float yaw = p->yaw + .012f * g->kick * (rnd((int)k, 1, 72) - .5f), pitch = p->pitch + .012f * g->kick * (rnd((int)k, 2, 72) - .5f), cp = cosf(pitch), e[3] = {p->pos[0], p->pos[1] + 1.68f - DUCKED * g->duck, p->pos[2]}, d[3] = {sinf(yaw) * cp, sinf(pitch), -cosf(yaw) * cp}, flat = fmaxf(d[0] * d[0] + d[2] * d[2], 1e-4f);
    float far = GUN_FAR, near = 1e9f; int at = -1, head = 0;
    for (int i = 0; i < n; i++) { const Foe *q = &foe[i]; const float x = q->x - e[0], z = q->z - e[2], t = (x * d[0] + z * d[2]) / flat; if (t < 1 || t > near || t > GUN_FAR) continue; const float off = hyp(x - d[0] * t, z - d[2] * t), up = e[1] + d[1] * t - q->y, help = .05f + .006f * t; if (off < q->wide + help && up > -.1f && up < q->tall + help) near = t, at = i, head = q->tall > 1.1f && up > q->tall * .83f && off < .2f + help / 2; }
    for (float t = 1; t < far; t += .8f) { const float x = e[0] + d[0] * t, y = e[1] + d[1] * t, z = e[2] + d[2] * t; if (ground_at(s, x, z) > y || y < 0 || in_wall(s, x, y, z)) { far = t; break; } if (t > near + 1) break; } // what stands in the way
    if (at >= 0 && near < far + .8f) { const Foe *q = &foe[at]; const float men = fminf(gunner_worth(s) * (head ? 2 : 1), w->men[THEIRS]); w->men[THEIRS] -= men; w->dead[THEIRS] += men; g->men += (uint32_t)men; g->hits++; g->heads += (uint32_t)head; g->hit_at = p->tick; if (head) g->head_at = p->tick; far = near;
        g->down[g->ndown++ % DOWNED] = (Downed){q->id, s->world.play.tick, q->x, q->y, q->z, 6.28f * rnd((int)k, 3, 72)}; }
    g->spot[0] = e[0] + d[0] * far; g->spot[1] = e[1] + d[1] * far; g->spot[2] = e[2] + d[2] * far; g->spot_man = at >= 0 && far == near; g->spot_at = far < GUN_FAR ? s->world.play.tick : 0; if (g->spot_at) dust(s, g->spot[0], g->spot[1], g->spot[2], g->spot_man ? 0x8d7b5e : 0xcbb689);
    g->kick = fminf(g->kick + .45f, 1); p->pitch = fminf(p->pitch + .0045f, 1.5f); p->yaw = remainderf(p->yaw + .005f * (rnd((int)k, 4, 72) - .5f), 6.2831853f);
}
float gunner_worth(const State *s) { return fmaxf(1, ceilf(s->world.siege.came[0] * .0015f)); } // how many of theirs each one you hit stands for
void gunner_tick(State *s, const Input *in) {
    static Foe foe[FOES]; Gunner *g = &s->gunner; if (!g->on) { if (s->world.cam.mode == CAM_FOOT && s->world.play.speed && (in->keys & K_DIG) && gunner_may(s)) gunner_join(s); return; } const Siege *w = &s->world.siege; Play *p = &s->world.play; const float dt = 1.f / TICK_HZ; const uint32_t now = p->tick;
    if (s->world.cam.mode != CAM_FOOT) { leaves(s, 2 * TICK_HZ); return; } if (p->speed > 1) p->speed = 1; g->hurt = fmaxf(g->hurt - 1.6f * dt, 0); g->kick *= 1 - 7 * dt; if (!p->speed) return;
    if (w->stage != WAR_FIGHT) { if (!g->over) g->over = now ? now : 1; if (since(now, g->over) > 5 * TICK_HZ) leaves(s, 0); g->duck *= 1 - 9 * dt; return; }
    const int low = (in->keys & K_DOWN) && s->player.grounded; g->duck = clampf(g->duck + (low ? 5.5f : -5.5f) * dt, 0, 1); if (fabsf(war_front(s, 0).line - g->wall) > 12) wall(s);
    const int some = deals_free(s, G_AMMO) >= AMMO_LOAD; if (g->load && !--g->load && some) war_loads(s), g->rounds = GUN_ROUNDS; if (!g->load && some && (g->duck > .9f ? g->rounds < GUN_ROUNDS : !g->rounds)) g->load = GUN_LOADS; // down there you put in new ones
    if ((in->keys & K_DIG) && !g->load && g->rounds && g->duck < .35f && since(now, g->next) >= 0 && s->world.cam.now.foot > .97f) shoot(s);
    g->spared++; if (g->spared > 3 * TICK_HZ) g->health = fminf(g->health + 16 * dt, 100);
    if (now % 12) return; int fires = 0; const int n = war_foes(s, foe); for (int i = 0; i < n; i++) fires += foe[i].fires && hyp(foe[i].x - s->player.pos[0], foe[i].z - s->player.pos[2]) < 75;
    const int here = hyp(s->player.pos[0] - g->wx, s->player.pos[2] - g->wz) < 3.4f; const float open = g->duck > .6f ? here ? 0 : .35f : here ? .6f : 1; // behind the sandbags nothing reaches you
    if (since(now, g->dry) < 3 * TICK_HZ || rnd((int)(now & 0xffffff), 5, 73) >= 1.05f * open * fminf((float)fires / 8, 1) * 12 * dt) return;
    g->health -= 9 + 7 * rnd((int)(now & 0xffffff), 6, 73); g->hurt = 1; g->hurts++; g->spared = 0; if (g->health <= 0) leaves(s, GUN_REST);
}

// ---- what you see of it ----
static float keys(Pen *p, float y, const char *key, const char *what) { const float k = p->k, w = wide(p, F_BOLD, 13, key) / 2 + 7 * k, x = 30 * k + w; round_box(p, x - w, y - 16 * k, x + w, y + 6 * k, 5 * k, 0, NAVY, .6f); round_box(p, x - w, y - 16 * k, x + w, y + 6 * k, 5 * k, 1.4f * k, WHITE, .9f); say(p, F_BOLD, 13, x, y - .4f * k, MIDDLE, WHITE, 1, "%s", key); say(p, F_BOLD, 15, 108 * k, y, LEFT, WHITE, 1, "%s", what); return y - 31 * k; }
static void slant(Pen *p, float x, float y, float dx, float dy, uint32_t c, float a) { for (int i = 0; i < 9; i++) disc(p, x + dx * (float)i / 8, y + dy * (float)i / 8, 1.5f * p->k, 0, c, a); }
void gunner_hud(void *pen) {
    Pen *p = pen; const State *s = p->s; const Gunner *g = &s->gunner; const Siege *w = &s->world.siege; const float k = p->k, W = p->f->w, H = p->f->h, x = W / 2, y = H / 2, was = p->a; char n[24], m[24]; const uint32_t t = (uint32_t)s->player.tick, RED_ = 0xd2452c;
    const float bad = fmaxf(g->hurt * .75f, clampf(1 - g->health / 45, 0, 1) * .5f); if (bad > .01f) { quad(p, Q_SHADE, 0, 0, W, H * .34f, RED_, bad)->p = 1; quad(p, Q_SHADE, 0, H * .66f, W, H, RED_, bad)->p = -1; }
    if (g->duck < .5f && !g->load) { const float gap = (6 + 13 * g->kick) * k, l = 9 * k, r = 1.1f * k; for (int e = 0; e < 2; e++) { const uint32_t c = e ? WHITE : NAVY; const float o = e ? 0 : 1.1f * k, a = e ? 1 : .55f; round_box(p, x - gap - l - o, y - r - o, x - gap + o, y + r + o, r, 0, c, a); round_box(p, x + gap - o, y - r - o, x + gap + l + o, y + r + o, r, 0, c, a); round_box(p, x - r - o, y - gap - l - o, x + r + o, y - gap + o, r, 0, c, a); round_box(p, x - r - o, y + gap - o, x + r + o, y + gap + l + o, r, 0, c, a); } }
    const uint32_t age = t - g->hit_at; if (g->hits && age < 34) { const float a = 1 - (float)age / 34, q = 7 * k, l = 9 * k; const uint32_t c = g->head_at == g->hit_at ? 0xff6a4d : WHITE; for (int i = 0; i < 4; i++) { const float u = i & 1 ? 1 : -1, v = i & 2 ? 1 : -1; slant(p, x + u * q, y + v * q, u * l, v * l, c, a); } if (g->head_at == g->hit_at) say(p, F_BOLD, 15, x, y - 34 * k, MIDDLE, WHITE, a, "Headshot"); }
    { // how the fight goes, along the top
        const float l = 340 * k, x0 = x - l / 2, y0 = 34 * k, part = w->ground / GROUND; round_box(p, x0 - 2 * k, y0 - 2 * k, x0 + l + 2 * k, y0 + 12 * k, 7 * k, 0, NAVY, .6f); round_box(p, x0, y0, x0 + l, y0 + 10 * k, 5 * k, 0, RED_, 1); if (part > .02f) round_box(p, x0, y0, x0 + l * part, y0 + 10 * k, 5 * k, 0, 0x35b55c, 1);
        say(p, F_BOLD, 15, x0 - 12 * k, y0 + 10 * k, RIGHT, WHITE, 1, "You %s", commas(n, ceilf(war_strength(w, OURS)))); say(p, F_BOLD, 15, x0 + l + 12 * k, y0 + 10 * k, LEFT, WHITE, 1, "%s %s", COUNTRY[w->who].name, commas(m, ceilf(war_strength(w, THEIRS)))); if (g->hits) say(p, F_BIG, 18, x, y0 + 38 * k, MIDDLE, WHITE, 1, "%s hit, %s soldiers fewer", commas(n, g->hits), commas(m, g->men)); }
    if (!g->over) { const float l = 220 * k, x0 = x - l / 2, y0 = H - 40 * k; round_box(p, x0 - 2 * k, y0 - 2 * k, x0 + l + 2 * k, y0 + 12 * k, 7 * k, 0, NAVY, .6f); const float h = clampf(g->health / 100, 0, 1); if (h > .03f) round_box(p, x0, y0, x0 + l * h, y0 + 10 * k, 5 * k, 0, h < .35f ? 0xff6a4d : WHITE, 1); // your health, and the rounds in the rifle
        for (int i = 0; i < GUN_ROUNDS; i++) { const float a = x - 7 * 11 * k + 11 * k * (float)i, full = g->load ? 1 - (float)g->load / GUN_LOADS > (float)i / GUN_ROUNDS : i < (int)g->rounds; round_box(p, a - 2.6f * k, y0 - 24 * k, a + 2.6f * k, y0 - 9 * k, 2 * k, 0, NAVY, .5f); if (full) round_box(p, a - 1.8f * k, y0 - 23 * k, a + 1.8f * k, y0 - 10 * k, 1.8f * k, 0, WHITE, 1); } }
    if (!g->over) { const float X = W - 30 * k, Y = H - 34 * k; char t[24]; snprintf(t, sizeof t, "%s", items(n, deals_free(s, G_AMMO))); say(p, F_BIG, 26, X, Y, RIGHT, WHITE, 1, "%s", t); good(p, G_AMMO, X - wide(p, F_BIG, 26, t) - 28 * k, Y - 10 * k, 46 * k, 1); say(p, F_BOLD, 14, X, Y + 18 * k, RIGHT, WHITE, 1, "Ammunition"); } // what you and your army still have
    float at[2]; const float off = hyp(g->wx - s->player.pos[0], g->wz - s->player.pos[2]); if (!g->over && off > 4.5f && cam_point(p->v, g->wx, ground_at(s, g->wx, g->wz) + 2.4f, g->wz, at)) { const float X = clampf(x + at[0] * H / 2, 90 * k, W - 90 * k), Y = clampf(y - at[1] * H / 2, 110 * k, H - 120 * k); disc(p, X, Y, 6 * k, 0, 0x35b55c, 1); disc(p, X, Y, 6 * k, 2 * k, WHITE, 1); say(p, F_BOLD, 15, X, Y - 14 * k, MIDDLE, WHITE, 1, "Your sandbags, %d m", (int)off); }
    const char *what = g->over ? w->stage == WAR_LEAVES ? "You won! They run for their boats" : "They broke through" : p->f->away ? "Click to take your rifle" : g->load ? "Reloading" : !g->rounds ? "No ammunition left. Buy more in World, War" : off > 4.5f ? "The line has moved. Run to your sandbags" : g->health < 45 && g->duck < .5f ? "Get down!" : g->duck > .6f ? "Safe down here. Let go of Shift to shoot" : NULL; if (what) say(p, F_BIG, g->over ? 34 : 20, x, g->over ? H * .36f : H * .66f, MIDDLE, WHITE, 1, "%s", what);
    float b = H - 32 * k; b = keys(p, b, "Tab", "Leave"); b = keys(p, b, "Shift", "Duck and reload"); keys(p, b, "Click", "Hold to shoot"); p->a = was;
}

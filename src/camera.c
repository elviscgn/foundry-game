// The view from above: pan, turn, zoom down to the street, and drop in to first person.
#include "game.h"
#include "home.h"
#include "noise.h"
#include <string.h>

#define NEAREST 9.0f
#define FARTHEST (s->world.kind == LAND_ZANZIBAR ? 3600.0f : 1700.0f)
float cam_farthest(const State *s) { return FARTHEST; }
#define EDGE (land_size(s->world.kind) / 2 - 40) // how far from the middle you can look
#define SWAP_TIME 0.8f    // seconds to fly down to your feet or back up
#define EYE 1.68f

static float dry(const State *s, float x, float z) { return fmaxf(ground_at(s, x, z), 0); }

// Where the eye is for a pose seen from above. The view flattens as you come down to the street.
static void orbit(const Pose *p, float eye[3], float *pitch) {
    float tilt = clampf(p->tilt - 0.55f * (1 - ramp(NEAREST, 170, p->dist)), 0.10f, 1.52f), flat = p->dist * cosf(tilt);
    eye[0] = p->at[0] - sinf(p->yaw) * flat; eye[2] = p->at[2] + cosf(p->yaw) * flat;
    eye[1] = p->at[1] + 1.5f + p->dist * sinf(tilt) + p->lift; *pitch = -atan2f(eye[1] - p->at[1] - 1.5f, flat);
}

// How much of the town a pose can see, 0 to 1: rays from the eye to a fan of spots around what it looks at.
static float clear_view(const State *s, const Pose *p) {
    float eye[3], pitch, seen = 0; orbit(p, eye, &pitch); if (eye[1] < dry(s, eye[0], eye[2]) + 12) return 0;
    for (int i = 0; i < 25; i++) { float u = (i % 5 - 2) * 55.f, v = (i / 5 - 1) * 50.f, x = p->at[0] + cosf(p->yaw) * u + sinf(p->yaw) * v, z = p->at[2] + sinf(p->yaw) * u - cosf(p->yaw) * v, y = dry(s, x, z) + 7; int ok = 1;
        for (float t = .02f; t < .97f && ok; t += .02f) ok = mixf(eye[1], y, t) > dry(s, mixf(eye[0], x, t), mixf(eye[2], z, t)) + 2; seen += ok / 25.f; }
    return seen;
}
static void ray(const Pose *p, float cx, float cy, float eye[3], float dir[3]) { // through a point on the screen
    float pitch; orbit(p, eye, &pitch); float t = tanf(CAM_FOV / 2), sy = sinf(p->yaw), cz = cosf(p->yaw), sp = sinf(pitch), cp = cosf(pitch), x = cx * t, y = cy * t;
    dir[0] = sy * cp + cz * x - sy * sp * y; dir[1] = sp + cp * y; dir[2] = -cz * cp + sy * x + cz * sp * y;
    float l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]); for (int a = 0; a < 3; a++) dir[a] /= l;
}

int cam_point(const View3 *v, float x, float y, float z, float at[2]) { // the inverse of ray()
    float t = tanf(v->fov / 2), sy = sinf(v->yaw), cz = cosf(v->yaw), sp = sinf(v->pitch), cp = cosf(v->pitch), dx = x - v->eye[0], dy = y - v->eye[1], dz = z - v->eye[2], f = dx * sy * cp + dy * sp - dz * cz * cp;
    if (f < 1) return 0;
    at[0] = (dx * cz + dz * sy) / (f * t); at[1] = (-dx * sy * sp + dy * cp + dz * cz * sp) / (f * t); return 1;
}
static int on_screen(const Pose *p, float x, float y, float z, float at[2]) { View3 v = {.yaw = p->yaw, .fov = CAM_FOV}; orbit(p, v.eye, &v.pitch); return cam_point(&v, x, y, z, at); }
static void both(const State *s, Pose *g) { // your first choice, fish or wheat: both places and the port in one picture, clear of the list on the left and the goal at the top
    const Yard *y = &s->town.port; Pt q[8], see[4] = {{y->x, y->z}, {0}, {0}, {HOME_X, HOME_Z}}; float road[8], best = 1e9f; if (!lay_spots(s, q, road)) return; see[1] = q[0]; if (!lay_farmland(s, q, road)) return; int f = 0; while (f < 7 && hyp(q[f].x - see[1].x, q[f].z - see[1].z) < 50) f++; see[2] = q[f]; const Pose from = *g;
    for (int i = 0; i < 9 * 5 * 5 * 7 * 5; i++) { Pose p = from; const float side = (float)(i / 225 % 7) * 30 - 150, in = (float)(i / 1575) * 35 - 35; p.yaw += (float)(i % 9 - 4) * .12f; p.tilt = .34f + (float)(i / 9 % 5) * .07f; p.dist = 300 + (float)(i / 45 % 5) * 35; p.at[0] += cosf(p.yaw) * side + sinf(p.yaw) * in; p.at[2] += sinf(p.yaw) * side - cosf(p.yaw) * in; p.at[1] = dry(s, p.at[0], p.at[2]);
        float cost = .10f * fabsf(p.yaw - from.yaw) + (p.dist - 300) * .001f + fabsf(p.tilt - .41f), at[2], dot[2][2] = {{0}}; for (int k = 0; k < 4; k++) { if (!on_screen(&p, see[k].x, ground_at(s, see[k].x, see[k].z) + 8, see[k].z, at)) { cost += 9; continue; } if (k == 1 || k == 2) memcpy(dot[k - 1], at, sizeof at); cost += k == 3 ? .5f * fmaxf(0, at[0] - 1.1f) : 4 * (fmaxf(0, -.62f - at[0]) + fmaxf(0, at[0] - .8f) + fmaxf(0, at[1] - .42f) + fmaxf(0, -.45f - at[1])); }
        cost += 4 * fminf(fmaxf(0, .62f - fabsf(dot[0][0] - dot[1][0])), fmaxf(0, .36f - fabsf(dot[0][1] - dot[1][1]))); // and neither sign over the other one
        if (cost < best - 1e-5f && clear_view(s, &p) > .3f) best = cost, *g = p; }
}
void cam_ready(State *s) { // the first look at a new world: from over the sea, with the town, the port and the hills behind them in the picture
    Cam *c = &s->world.cam; if (c->mode) return;
    const Site *t = &s->site; const Yard *q = &s->town.port; float x = t->harbour[0] + t->inland[0] * 75, z = t->harbour[1] + t->inland[1] * 75, best = -1, face = atan2f(t->inland[0], -t->inland[1]); c->mode = CAM_ABOVE;
    if (q->half > 0) { x += (q->x - x) * .34f; z += (q->z - z) * .34f; }
    for (int i = 0; i < 40; i++) {
        static const float YAW[8] = {.30f, .12f, .48f, -.08f, .68f, -.28f, -.48f, .90f}, HOW[5][2] = {{.25f, 330}, {.31f, 330}, {.38f, 320}, {.48f, 310}, {.62f, 300}};
        Pose p = {.at = {x, dry(s, x, z), z}, .yaw = face + YAW[i % 8] * t->port, .tilt = HOW[i / 8][0], .dist = HOW[i / 8][1]}; float v = clear_view(s, &p) - .006f * i, at[2]; if (v < .3f) continue;
        for (int e = -1; e <= 1 && q->half > 0; e++) if (on_screen(&p, q->x + q->ax * q->half * e, 5, q->z + q->az * q->half * e, at) && fabsf(at[0]) < 1.45f && at[1] > -.80f) v += .13f;
        if (v > best) { best = v; c->goal = p; } }
    if (s->world.kind == LAND_ZANZIBAR && best >= 0) both(s, &c->goal);
    if (best < 0) c->goal = (Pose){.at = {x, dry(s, x, z), z}, .yaw = face, .tilt = .9f, .dist = 420};
    c->now = c->prev = c->goal;
}

int cam_pick(const State *s, float cx, float cy, float hit[3]) { // the land or sea under the cursor
    float eye[3], dir[3], t = 0, last = 0; ray(&s->world.cam.now, cx, cy, eye, dir);
    for (int i = 0; i < 600 && t < 6000; i++) {
        float x = eye[0] + dir[0] * t, y = eye[1] + dir[1] * t, z = eye[2] + dir[2] * t, over = y - dry(s, x, z);
        if (over <= 0) {
            for (int k = 0; k < 14; k++) { float m = (last + t) / 2; if (eye[1] + dir[1] * m > dry(s, eye[0] + dir[0] * m, eye[2] + dir[2] * m)) last = m; else t = m; }
            for (int a = 0; a < 3; a++) hit[a] = eye[a] + dir[a] * t;
            return 1;
        }
        last = t; t += clampf(over * 0.4f, 0.25f, 40);
    }
    return 0;
}

// A flight to somewhere: rise, cross, come down. The smoothest way between two views (van Wijk and Nuij, 2003). Returns how long it is.
static float path(const Pose *a, const Pose *b, float f, Pose *at) { // f: 0 to 1 along it
    const float R = 1.4f, W = 1.3f, dx = b->at[0] - a->at[0], dz = b->at[2] - a->at[2], u = hyp(dx, dz), w0 = a->dist * W, w1 = b->dist * W; float len, on, w;
    if (u < 1) { len = fabsf(logf(w1 / w0)) / R; on = f; w = w0 * powf(w1 / w0, f); }
    else { const float r4 = R * R * R * R * u * u, up = w1 * w1 - w0 * w0, r0 = -asinhf((up + r4) / (2 * w0 * R * R * u)), r1 = -asinhf((up - r4) / (2 * w1 * R * R * u)); len = (r1 - r0) / R; const float s = r0 + (r1 - r0) * f; on = w0 / (R * R * u) * (coshf(r0) * tanhf(s) - sinhf(r0)); w = w0 * coshf(r0) / coshf(s); }
    at->at[0] = a->at[0] + dx * on; at->at[2] = a->at[2] + dz * on; at->dist = w / W; at->tilt = mixf(a->tilt, b->tilt, f); return len;
}

void cam_up(State *s) { // from on foot back above the island
    Cam *c = &s->world.cam; Player *p = &s->player; float foot = c->now.foot, tilt = c->goal.tilt; c->mode = CAM_ABOVE;
    c->goal = (Pose){.at = {p->pos[0], dry(s, p->pos[0], p->pos[2]), p->pos[2]}, .yaw = p->yaw, .tilt = tilt > 0.3f ? tilt : 0.72f, .dist = 90};
    c->now = c->goal; c->now.foot = foot; c->prev = c->now;
    p->swing = 0; p->vel[0] = p->vel[1] = 0;
}
static void swap(State *s, const Input *in) {
    Cam *c = &s->world.cam; Player *p = &s->player;
    if (c->mode == CAM_ABOVE) {
        if (gunner_may(s)) { gunner_join(s); if (s->gunner.on) return; } // going down into a fight, you go to the front with your rifle
        float hit[3]; int ok = cam_pick(s, in->cx, in->cy, hit);
        if (!ok || ground_at(s, hit[0], hit[2]) < 0.3f || fabsf(hit[0]) > WORLD / 2 - 6 || fabsf(hit[2]) > WORLD / 2 - 6) { s->note = NOTE_SEA; s->note_at = (uint32_t)p->tick; return; }
        float yaw = remainderf(c->now.yaw, 6.2831853f); Pose keep = c->now; float foot = keep.foot;
        player_place(s, hit[0], hit[2], yaw, -0.08f); c->now = c->prev = c->goal = keep; c->now.foot = c->prev.foot = foot; c->mode = CAM_FOOT; c->trip = 0;
    } else cam_up(s);
}

// Moves the camera one tick. Returns 1 while you are on foot, so the player should move instead.
int cam_tick(State *s, const Input *in, uint32_t hit) {
    cam_ready(s); Cam *c = &s->world.cam; const float dt = 1.0f / TICK_HZ; const uint32_t k = in->keys;
    c->prev = c->now;
    if (hit & K_SWAP) swap(s, in);
    Pose *g = &c->goal, *n = &c->now;
    n->foot = clampf(n->foot + (c->mode == CAM_FOOT ? dt : -dt) / SWAP_TIME, 0, 1);
    if (c->mode == CAM_FOOT) { s->ui.drag = LET_GO; return 1; }

    // Press and drag moves the land. With Control held it turns and tilts it, and so do two fingers twisting, a swipe with Option held, Q and E.
    Ui *u = &s->ui; float *press = u->press; const int twist = in->yaw != 0 || (k & (K_TURNL | K_TURNR)), fresh = (k & K_GRAB) && (u->drag == LET_GO || u->drag >= GLIDING);
    g->yaw += -in->yaw * 1.6f + (!!(k & K_TURNR) - !!(k & K_TURNL)) * 1.7f * dt;
    g->tilt = clampf(g->tilt - in->pitch * 1.6f, 0.12f, 1.52f);
    if (hit & K_NORTH) u->drag = NORTHWARD; if (u->drag >= GLIDING && (twist || in->go[2] > 0 || (u->drag == GLIDING && (in->zoom != 0 || in->slide[0] != 0 || in->slide[1] != 0 || (k & (K_FWD | K_BACK | K_LEFT | K_RIGHT)))))) u->drag = LET_GO;
    if (fresh) { u->drag = PRESSED; u->spin = 0; press[0] = press[2] = in->cx; press[1] = press[3] = in->cy; c->grab = !s->follow && cam_pick(s, in->cx, in->cy, c->held) && hyp(c->held[0] - n->at[0], c->held[2] - n->at[2]) < 1.3f * n->dist ? 1 : 2; } // too far off to hold on to: then it turns around the middle of the picture, and slides as two fingers slide it
    if (!(k & K_GRAB) && (u->drag == PRESSED || u->drag == TURNING)) u->drag = u->drag == TURNING ? GLIDING : LET_GO;
    if (u->drag == PRESSED && !(k & K_SLIDE)) { const float far = hyp(in->cx - press[0], in->cy - press[1]); if (far > PRESS_SLIP) u->drag = TURNING, press[2] = mixf(press[0], in->cx, PRESS_SLIP / far), press[3] = mixf(press[1], in->cy, PRESS_SLIP / far); } // only the slip is lost, not the rest of a quick flick
    if (u->drag == TURNING) { const float x = clampf(in->cx - press[2], -.04f, .04f), y = clampf(in->cy - press[3], -.04f, .04f); g->yaw += x * 1.25f; g->tilt = clampf(g->tilt - y * .9f, .12f, 1.52f); u->spin = mixf(u->spin, x * 1.25f / dt, .12f); press[2] += x; press[3] += y; } // a wild swing is caught up with in the next few ticks
    if (u->drag == GLIDING) { g->yaw += u->spin * dt; u->spin *= 1 - 5 * dt; if (fabsf(u->spin) < .02f && fabsf(g->yaw - n->yaw) + fabsf(g->tilt - n->tilt) < .002f) u->drag = LET_GO; } // it goes on turning a little when you let go
    if (u->drag == NORTHWARD) { const float to = roundf(g->yaw / 6.2831853f) * 6.2831853f; g->yaw += (to - g->yaw) * (1 - expf(-5 * dt)); if (fabsf(to - g->yaw) < .001f) g->yaw = to, u->drag = LET_GO; }
    float by[2] = {in->slide[0], in->slide[1]}; const int pull = u->drag == PRESSED && (k & K_SLIDE) && (press[2] != press[0] || press[3] != press[1] || hyp(in->cx - press[0], in->cy - press[1]) > PRESS_SLIP); // a click moves nothing
    if (pull) { if (c->grab == 2) by[0] += in->cx - press[2], by[1] += in->cy - press[3]; press[2] = in->cx; press[3] = in->cy; }
    // Slide along the ground, faster the higher you are.
    float f = !!(k & K_FWD) - !!(k & K_BACK), r = !!(k & K_RIGHT) - !!(k & K_LEFT), len = hyp(f, r);
    const int slid = by[0] != 0 || by[1] != 0; float *know = s->ui.known; know[KNOW_MOVE] += (len > 0 || pull) * dt + slid * .012f; know[KNOW_ZOOM] += (in->zoom != 0) * .06f; know[KNOW_TURN] += (in->yaw != 0 || in->pitch != 0 || (k & (K_TURNL | K_TURNR)) || (u->drag == TURNING && hyp(in->cx - press[0], in->cy - press[1]) > .1f)) * dt;
    if (c->trip > 0 && (len > 0 || slid || in->zoom != 0 || (k & K_GRAB))) { c->trip = 0; *g = (Pose){.at = {n->at[0], n->at[1], n->at[2]}, .yaw = g->yaw, .tilt = n->tilt, .dist = n->dist}; } // you take over
    if (len > 0 || slid || pull || in->go[2] > 0) s->follow = 0; // turning around a boat you follow is fine
    if (len > 0) {
        float v = (8 + 0.75f * n->dist) * ((k & (K_DOWN | K_RUN)) ? 2.5f : 1) * dt / len, sy = sinf(n->yaw), cy = cosf(n->yaw);
        g->at[0] += (sy * f + cy * r) * v; g->at[2] += (-cy * f + sy * r) * v;
    }
    // Fly to a place that was picked.
    if (in->go[2] > 0) { Pose q; g->at[0] = clampf(in->go[0], -EDGE, EDGE); g->at[2] = clampf(in->go[1], -EDGE, EDGE); g->dist = clampf(in->go[2], NEAREST, FARTHEST); g->tilt = clampf(g->tilt, .42f, .95f); c->from = *n; c->trip = 1e-4f; c->takes = clampf(.5f + .7f * path(n, g, 0, &q), .8f, 2.8f);
        for (int i = 0; i < BOATS && in->go[2] <= BOAT_VIEW; i++) { const Boat *b = &s->world.play.boat[i]; if (b->on && hyp(b->x - in->go[0], b->z - in->go[1]) < 6) { s->follow = (uint32_t)i + 1; break; } } } // you picked a boat: go along with it until you move away
    if (s->follow) { const Boat *b = &s->world.play.boat[s->follow - 1]; if (b->on) g->at[0] = b->x, g->at[2] = b->z; else s->follow = 0; }
    // Zoom towards whatever the cursor is on.
    if (in->zoom != 0) {
        float d = clampf(g->dist * expf(-in->zoom), NEAREST, FARTHEST), q = 1 - d / g->dist, at[3]; g->dist = d;
        if (q > 0 && cam_pick(s, in->cx, in->cy, at)) { const float dx = at[0] - g->at[0], dz = at[2] - g->at[2]; q *= fminf(1, 2.5f * g->dist / (hyp(dx, dz) + 1)); g->at[0] += dx * q; g->at[2] += dz * q; } // no rushing off to the horizon
    }
    // Everything eases to where you asked.
    float e = 1 - expf(-16 * dt); n->yaw += (g->yaw - n->yaw) * e;
    if (c->trip > 0) { c->trip = fminf(c->trip + dt / c->takes, 1); path(&c->from, g, ramp(0, 1, c->trip), n); if (c->trip >= 1) c->trip = 0; }
    else { n->tilt += (g->tilt - n->tilt) * e; n->dist *= powf(g->dist / n->dist, e); }
    // While it turns, the spot you pressed stays where it is. When it slides along, that spot stays under the cursor.
    if (u->drag == TURNING || u->drag == GLIDING || pull) {
        const int along = pull; float eye[3], dir[3]; ray(n, along ? in->cx : press[0], along ? in->cy : press[1], eye, dir);
        if (c->grab == 1 && dir[1] < -0.04f && eye[1] > c->held[1] + 0.5f) {
            float t = (c->held[1] - eye[1]) / dir[1], dx = c->held[0] - eye[0] - dir[0] * t, dz = c->held[2] - eye[2] - dir[2] * t, l = hyp(dx, dz), most = n->dist * 6 * dt; // no flinging near the horizon
            if (l > most) { dx *= most / l; dz *= most / l; }
            g->at[0] = n->at[0] += dx; g->at[2] = n->at[2] += dz;
        }
    }
    // Two fingers: the land goes where they go. Above the horizon, or far off, it moves as it does nearer by.
    if (slid) { const float y = n->at[1], most = n->dist * 6 * dt; float eye[3], d0[3], d1[3], cy = in->cy; for (int i = 0; i < 30; i++, cy -= .1f) { ray(n, in->cx, cy, eye, d0); if (d0[1] < -.05f && (y - eye[1]) / d0[1] < 1.6f * n->dist) break; }
        ray(n, in->cx + by[0], cy + by[1], eye, d1); if (d0[1] < -.02f && d1[1] < -.02f) { const float a = (y - eye[1]) / d0[1], b = (y - eye[1]) / d1[1]; float dx = d0[0] * a - d1[0] * b, dz = d0[2] * a - d1[2] * b, l = hyp(dx, dz); if (l > most) { dx *= most / l; dz *= most / l; } g->at[0] += dx; g->at[2] += dz; n->at[0] += dx; n->at[2] += dz; } }
    for (int a = 0; a < 3; a += 2) { g->at[a] = clampf(g->at[a], -EDGE, EDGE); n->at[a] = clampf(n->at[a] + (c->trip > 0 ? 0 : (g->at[a] - n->at[a]) * e), -EDGE, EDGE); }
    n->at[1] += (dry(s, n->at[0], n->at[2]) - n->at[1]) * (1 - expf(-5 * dt)); g->at[1] = n->at[1];

    // Never let the eye sink into a hill or a house.
    float eye[3], pitch, need = 0; orbit(n, eye, &pitch); eye[1] -= n->lift;
    need = fmaxf(0, dry(s, eye[0], eye[2]) + 2.2f - eye[1]); for (int i = 0; i < 32; i++) { static const float RING[4] = {3, 8, 15, 24}; const float r = RING[i >> 3], a = (float)(i & 7) * .7853982f; need = fmaxf(need, dry(s, eye[0] + r * cosf(a), eye[2] + r * sinf(a)) + 2.2f - eye[1] - 2.2f * (r - 3)); }
    for (int i = 0; i < s->nblocks; i++) { const Block *b = &s->blocks[i]; float dx = eye[0] - b->x, dz = eye[2] - b->z, off = fmaxf(fabsf(dx * b->c + dz * b->s) - b->hw, fabsf(-dx * b->s + dz * b->c) - b->hd) - 1.5f;
        need = fmaxf(need, b->top + 1.5f - eye[1] - 2.5f * fmaxf(off, 0)); } // start climbing before the cliff or the wall, so it never jumps to the top
    n->lift += (need - n->lift) * (1 - expf(-(need > n->lift ? 14 : 3) * dt)); n->lift = fmaxf(n->lift, need - 1.5f);
    return 0;
}

// What to draw from: blends between the two views while you drop in or climb out.
void cam_view(State *s, float a, float look_x, float look_y, View3 *v) {
    cam_ready(s); const Cam *c = &s->world.cam; const Player *p = &s->player; Pose q; const float *A = (const float *)&c->prev, *B = (const float *)&c->now; float *Q = (float *)&q;
    for (unsigned i = 0; i < sizeof q / sizeof(float); i++) Q[i] = A[i] + (B[i] - A[i]) * a;
    float w = ramp(0, 1, q.foot), pitch; orbit(&q, v->eye, &pitch); v->globe = 0; v->cloud = v->away = 0; v->yaw = q.yaw; v->pitch = pitch; v->fov = CAM_FOV; v->foot = w; v->dist = q.dist; memcpy(v->at, q.at, sizeof v->at);
    if (w <= 0) return;
    float going = hyp(p->pos[0] - p->prev[0], p->pos[2] - p->prev[2]) * TICK_HZ, fy = p->yaw + look_x, fp = clampf(p->pitch + look_y, -1.5f, 1.5f), ff = 1.08f + 0.13f * clampf((going - 8) / 7, 0, 1);
    for (int i = 0; i < 3; i++) { float at = p->prev[i] + (p->pos[i] - p->prev[i]) * a + (i == 1 ? EYE - (s->gunner.on ? DUCKED * s->gunner.duck : 0) : 0); v->eye[i] += (at - v->eye[i]) * w; }
    v->yaw += remainderf(fy - v->yaw, 6.2831853f) * w; v->pitch += (fp - v->pitch) * w; v->fov += (ff - v->fov) * w;
}

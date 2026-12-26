// Everything that moves, placed anew for every picture: boats, lorries, the ship, what lies on the quay, gulls, and what you are about to build.
// It only reads the country, so nothing here can change how a game goes.
#include "game.h"
#include "models.h"
#include "noise.h"
#include <string.h>

typedef struct { State *s; uint32_t at, end; } Out;
static void show(Out *o, int model, float x, float y, float z, float turn, float wide, float tall, uint32_t a, uint32_t b) {
    if (o->at >= o->end) return; const uint32_t i = o->at++; o->s->what[i] = (uint16_t)model; o->s->inst[i] = (Inst){{x, y, z}, tall, cosf(turn) * wide, sinf(turn) * wide, a, b};
}
static uint32_t bent(float climb, float curve) { // for the shader: how much a piece climbs a metre, and how it bends
    return 1u << 30 | (uint32_t)(clampf(roundf(curve * 16384), -2047, 2047) + 2048) << 12 | (uint32_t)(clampf(roundf(climb * 4096), -2047, 2047) + 2048);
}
static void aboard(Out *o, int good, float x, float y, float z, float turn, float big) { // what lies in a wagon of a train: a heap that fills it, or what comes in pieces, one behind the other
    static const uint32_t HEAP[GOODS] = {[G_ORE] = 0x9c4f35, [G_WHEAT] = 0xe6c98a, [G_CEMENT] = 0xc4c6c4, [G_FISH] = 0x7fa9bd};
    if (HEAP[good]) { show(o, M_HEAP, x, y + 1.05f * big, z, turn, big, 1.3f * big, HEAP[good], 0); return; }
    for (int i = -1; i < 2; i += 2) show(o, M_GOOD + good, x + cosf(turn) * 1.75f * big * (float)i, y + 1.1f * big, z + sinf(turn) * 1.75f * big * (float)i, turn, .62f * big, .62f * big, 0, 0);
}
static float ease(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float near_turn(float a, float b, float t) { float d = b - a; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f; return a + d * t; }
static const uint32_t PAINT[BOATS] = {0x2f86b0, 0xe0553d, 0x3f9b6c, 0xe8a13a, 0x6a5aa8, 0x23938c}, BOXES[6] = {0xe0553d, 0x2f86b0, 0xe8a13a, 0x3f9b6c, 0xdfe3e2, 0x14406b};

static void on_loop(const Loop *l, float at, float *x, float *y, float *z, float *turn) {
    #define AT(A, V) ({ const float q = clampf((A) / 2, 0, (float)l->n - 1.001f); const int i = (int)q; mixf(l->V[i], l->V[i + 1], q - (float)i); })
    *x = AT(at, x); *y = AT(at, y); *z = AT(at, z); const float a = fmaxf(at - 2.2f, 0), b = fminf(at + 2.6f, l->len - .1f); *turn = atan2f(AT(b, z) - AT(a, z), AT(b, x) - AT(a, x));
}
// The ship comes round in a wide bend, stops beside the quay and is pushed in sideways. It leaves the way it was going.
static void ship_at(const State *s, float left, int out, float *x, float *z, float *turn) { // left: 1 far away, 0 at the quay
    const Yard *y = &s->town.port; const float slide = ease(left / .22f), far = clampf((left - .16f) / .84f, 0, 1), f = far * far * .55f + far * .45f, sign = out ? -1.f : 1.f; Pt lane = s->lane[out]; float ax, az, bx, bz, px[2], pz[2];
    quay_at(s, 2.3f, -7.2f - 24 * slide, &ax, &az); quay_at(s, 2.3f + sign * 150, -7.2f - 40, &bx, &bz);
    for (int i = 0; i < 2; i++) { const float t = clampf(f + i * .004f, 0, 1.01f), u = 1 - t; px[i] = u * u * ax + 2 * u * t * bx + t * t * lane.x; pz[i] = u * u * az + 2 * u * t * bz + t * t * lane.z; }
    *x = px[0]; *z = pz[0]; *turn = atan2f((pz[0] - pz[1]) * sign, (px[0] - px[1]) * sign); *turn = near_turn(atan2f(-y->az, -y->ax), *turn, ease(left / .3f));
}
void live_ready(State *s) { war_ready(s); raid_ready(s); // the deepest way out to sea on either side of the harbour
    for (int e = 0; e < 2; e++) { float best = -1e9f, bx, bz; quay_at(s, 2.3f + (e ? -150 : 150), -47, &bx, &bz); quay_at(s, 0, -900, &s->lane[e].x, &s->lane[e].z);
        for (int k = -14; k <= 14; k++) { const float t = k * .1f + (e ? -.5f : .5f); float x, z, worst = -99; quay_at(s, sinf(t) * 1000, -cosf(t) * 1000, &x, &z); for (int i = 0; i <= 60; i++) { const float px = mixf(bx, x, i / 60.f), pz = mixf(bz, z, i / 60.f); if (fabsf(px) < WORLD / 2 - 20 && fabsf(pz) < WORLD / 2 - 20) worst = fmaxf(worst, ground_at(s, px, pz)); }
            const float v = fminf(-worst, 5) * 4 - fabsf(t - (e ? -.7f : .7f)); if (v > best) { best = v; s->lane[e] = (Pt){x, z}; } } }
}
#define FOOT_A -11.f
#define FOOT_B 4.6f
static void hook(const State *s, float way, float *x, float *z) { const float a = way * 2.95f; quay_at(s, FOOT_A + 12 * sinf(a), FOOT_B + 12 * cosf(a), x, z); } // where the boom's end is. way: 0 over the quay, 1 over the ship
static void gulls(Out *o, float x, float z, float y, float r, int n, float t, uint32_t salt) {
    for (int i = 0; i < n; i++) { const float q = rnd(i, (int)salt, 11), w = .35f + .3f * rnd(i, (int)salt, 12), a = q * 6.2832f + t * w * (i & 1 ? 1 : -1), R = r * (.45f + .75f * rnd(i, (int)salt, 13)); show(o, M_GULL, x + cosf(a) * R, y + 5 * rnd(i, (int)salt, 14) + 1.4f * sinf(t * 1.3f + q * 20), z + sinf(a) * R, a + (i & 1 ? 1.5708f : -1.5708f), .85f, .85f + .55f * sinf(t * 7 * (.7f + q) + q * 9), 0, 0); }
}

static void power(const State *s, Out *b) { // what makes electricity, and the lines: poles rise one after the other, then the wires go up between them
    const Power *p = &s->world.trade.power; Supply u; power_supply(s, &u);
    for (int i = 0; i < PLANTS; i++) { const Plant *q = &p->plant[i]; if (q->on) show(b, q->kind == SOLAR ? M_SOLAR : M_GENERATOR, q->x, q->y, q->z, q->turn, 1, .04f + .96f * ease(1 - (float)q->rise / 600), 0xffffff, 0xffffff); }
    for (int i = 0; i < WIRES; i++) { const Wire *w = &p->wire[i]; const Cable *c = &s->cable[i]; const int n = c->n; if (!w->on || n < 2) continue; float all = 0, at = 0; for (int j = 0; j + 1 < n; j++) all += hypotf(c->x[j + 1] - c->x[j], c->z[j + 1] - c->z[j]);
        const float t = w->rise > 0 ? clampf(1 - (float)w->rise / (90 + all * 1.6f), 0, 1) * 1.15f : 9; const uint32_t flows = !w->rise && u.made[u.net[w->a]] > 0 && u.need[u.net[w->a]] + (u.net[TOWN] == u.net[w->a] ? u.town : 0) > 0 ? 4 : 0;
        for (int j = 0; j < n; j++) { const float mine = (float)j / (float)n, up = ease((t - mine) * 9); if (j && j + 1 < n && up > 0) show(b, M_POLE, c->x[j], c->y[j] - HANGS, c->z[j], atan2f(c->z[j + 1] - c->z[j - 1], c->x[j + 1] - c->x[j - 1]), 1, up, 0x9a734c, 0);
            if (j + 1 == n) break; const float dx = c->x[j + 1] - c->x[j], dz = c->z[j + 1] - c->z[j], l = hypotf(dx, dz); if (t > (float)(j + 1) / (float)n + .12f && l > .1f) show(b, M_WIRE, c->x[j], c->y[j], c->z[j], atan2f(dz, dx), l, clampf(l * l * .0009f, .12f, 1.8f), (uint32_t)(32768 + (c->y[j + 1] - c->y[j]) * 100), (uint32_t)!j | (uint32_t)(j + 2 == n) << 1 | flows | (uint32_t)(at * 10) << 8); at += l; } }
    int on = 0; for (int i = 0; i < WIRES; i++) on |= p->wire[i].on && !p->wire[i].rise && (p->wire[i].a == TOWN || p->wire[i].b == TOWN); if (!on) return; const float reach = 30 + p->best * 620; // street by street, the town gets its light
    for (int i = 0; i < s->nlamp; i++) { const Lamp *q = &s->lamp[i]; const float up = ease((reach - q->far) / 25); if (up <= 0) continue; show(b, M_POLE, q->x, q->y, q->z, q->turn, 1, up, 0x9a734c, 0); if (q->to < 0 || up < 1) continue; const Lamp *r = &s->lamp[q->to]; if (r->far > reach - 25) continue; const float dx = r->x - q->x, dz = r->z - q->z, l = hypotf(dx, dz); if (l > .5f) show(b, M_WIRE, q->x, q->y + HANGS, q->z, atan2f(dz, dx), l, clampf(l * l * .0009f, .12f, 1.8f), (uint32_t)(32768 + (r->y - q->y) * 100), (u.town > 0 ? 4 : 0) | (uint32_t)(q->far * 10) << 8); }
}
static void planned(const State *s, Out *o, int a, int b) { // a line you could build: white poles, and dashes in the air between them
    float x0, z0, x1, z1; if (!power_end(s, a, &x0, &z0) || !power_end(s, b, &x1, &z1)) return; const float l = hypotf(x1 - x0, z1 - z0), turn = atan2f(z1 - z0, x1 - x0); const int n = (int)(l / 38) + 1; float h0 = ground_at(s, x0, z0) + 4;
    for (int i = 1; i <= n; i++) { const float t = (float)i / (float)n, x = mixf(x0, x1, t), z = mixf(z0, z1, t), g = fmaxf(ground_at(s, x, z), 0), h1 = i == n ? g + 4 : g + HANGS; if (i < n) show(o, M_POLE, x, g, z, turn, 1, 1, 0xffffff, 0); const int k = (int)(l / (float)n / 4.6f); for (int j = 0; j < k; j++) { const float q = ((float)j + .5f) / (float)k, r = ((float)i - 1 + q) / (float)n; if (r * l < fminf(a < WORKS ? 21 : 6, l * .3f) || (1 - r) * l < fminf(b < WORKS ? 21 : 6, l * .3f)) continue; show(o, M_MARK, mixf(x0, x1, r), mixf(h0, h1, q) - 4 * q * (1 - q) * 1.2f, mixf(z0, z1, r), turn, .8f, 1.4f, 0xffffff, 0xffffff); } h0 = h1; }
}
static const int MODEL_OF[] = {M_CANNERY, M_CANNERY, M_BIGGER, M_STORE, M_MILL, M_FARM, M_KILN, M_SCHOOL, M_FORGE, M_SHELLS, M_BASE}; // by the size of a building
int live_plan(const State *s, float half[2]) { // what you are about to put down: 0 nothing, 1 a building, 2 a plant. half: half as wide and half as deep as its yard
    const Ui *u = &s->ui; if (u->show == 1) { half[0] = 23.5f; half[1] = 18.5f; return 1; } if (u->tool != TOOL_BUILD || u->reach <= 0) return 0;
    if (u->plan == PLAN_CANNERY || u->plan == PLAN_MILL || u->plan == PLAN_FARM || u->plan == PLAN_KILN || u->plan == PLAN_SCHOOL || u->plan == PLAN_FORGE || u->plan == PLAN_SHELLS || u->plan == PLAN_BASE || u->plan >= PLAN_MOVE) { half[0] = 23.5f; half[1] = 18.5f; return 1; }
    if (u->plan == PLAN_RAIL) { half[0] = STATION_X + 1; half[1] = STATION_Z + 1; return 3; } if (u->plan == PLAN_SOLAR) { half[0] = SOLAR_X + 1.5f; half[1] = SOLAR_Z + 1.5f; return 2; } if (u->plan == PLAN_GENERATOR) { half[0] = ENGINE_X + 1.5f; half[1] = ENGINE_Z + 1.5f; return 2; } return 0;
}
static void round_point(const Track *t, float a, float p[3]) { float b[3]; rail_point(t, fmaxf(a - 1, 0), &p[0], &p[1], &p[2]); rail_point(t, fminf(a + 1, t->len), &b[0], &b[1], &b[2]); if (a < 1 || a > t->len - 1) { rail_point(t, a, &p[0], &p[1], &p[2]); return; } for (int i = 0; i < 3; i++) p[i] = (p[i] + b[i]) / 2; }
// Turn off the main line tangentially and straighten out at the loading yard.
// Preview and built pieces follow the same curve, including links in older saves.
static void sidings(const State *s, Out *o) {
    const Track *t = &s->track;
    const int planning = 0;
    for (int k = 0; k < WORKS; k++) {
        const Works *w = &s->world.play.works[k];
        if (!w->on || on_foot(w->size)) continue;
        const int linked = s->world.trade.rail_link[k];
        const int i = linked ? linked - 1 : planning && !rail_serves(s, k) ? rail_nearest(s, k) : -1;
        const int valid = i >= 0 && i < t->n && t->n >= 2;
        const float c = cosf(w->turn), sn = sinf(w->turn);
        const float dx = valid ? t->x[i] - w->x : 0, dz = valid ? t->z[i] - w->z : 0;
        const float x = dx*c + dz*sn, z = dz*c - dx*sn;
        const int side = fabsf(x) >= fabsf(z) ? (x > 0 ? 1 : -1) : 0;
        if (w->size <= BIG || w->size == MILL || w->size == STORE) {
            for (int e = -1; e <= 1; e += 2) if (!linked || e != side)
                show(o, M_YARD_GATE, w->x + e*21.8f*c - 6*sn, w->y, w->z + e*21.8f*sn + 6*c, w->turn, 1, 1, 0, 0);
        }
        if (!valid) continue;
        const float ex = side ? 11.f*side : (x < 0 ? -9.f : 9.f), ez = side ? 6 : z < 0 ? -18 : 12;
        const float endx = w->x + ex*c - ez*sn, endz = w->z + ex*sn + ez*c;
        const float nx = side ? side*c : z < 0 ? sn : -sn, nz = side ? side*sn : z < 0 ? -c : c;
        float start[3], next[3];
        round_point(t, 2.f*i, start);
        round_point(t, 2.f*(i+1 < t->n ? i+1 : i-1), next);
        const float tx = next[0]-start[0], tz = next[2]-start[2];
        const float d = hypotf(endx-start[0], endz-start[2]);
        const float reach = fminf(28, d*.44f);
        const float dir = tx*(endx-start[0]) + tz*(endz-start[2]) < 0 ? -1 : 1;
        const float along = dir*reach/fmaxf(.01f, hypotf(tx,tz));
        const float ax = start[0]+along*tx, az = start[2]+along*tz;
        const float bx = endx+reach*nx, bz = endz+reach*nz;
        float px = start[0], py = start[1], pz = start[2];
        float prev = 0;
        const Road *path = &t->branch[k];
        const int routed = linked && path->n > 2;
        const int steps = routed ? path->n + 4 : 8 + (int)(d*3);
        const float run = routed ? 4.f*steps : d;
        const float duration = clampf(run/18, 2.5f, 14);
        for (int j = 1; j <= steps; j++) {
            const float u = (float)j/steps, v = 1-u;
            float X = v*v*v*start[0]+3*v*v*u*ax+3*v*u*u*bx+u*u*u*endx;
            float Z = v*v*v*start[2]+3*v*v*u*az+3*v*u*u*bz+u*u*u*endz;
            if (routed) {
                const int last = path->n - 1;
                const float frac = (float)(j-last)/5;
                X = j <= last ? path->x[j] : mixf(path->x[last],endx,frac);
                Z = j <= last ? path->z[j] : mixf(path->z[last],endz,frac);
            }
            const float len = hypotf(X-px,Z-pz);
            if (!routed && len < (linked ? 1.3f : 3.7f) && j < steps) continue;
            const float y = mixf(mixf(start[1], ground_at(s,X,Z), ease(u*run/5)), w->y+.06f, ease(1-v*run/16));
            const float turn = atan2f(Z-pz,X-px);
            if (!linked) show(o, M_MARK, X, y+.55f, Z, turn, 1, 1, 0xffcf42, 0xffcf42);
            else {
                const int pieces = routed ? (int)ceilf(len/2.1f) : 1;
                for (int q = 0; len > .03f && q < pieces; q++) {
                    const float f = (q+.5f)/pieces;
                    show(o, M_BEND, mixf(px,X,f), mixf(py,y,f)+.025f, mixf(pz,Z,f), turn, len/(pieces*1.5f), 1, 0, 0);
                }
                // Only show loaded wagons for cargo actually exchanged on this pass.
                for (int out = 0; out < 2; out++) {
                    const uint32_t stamp = out ? t->collected[k] : t->delivered[k];
                    const float age = (float)(s->world.play.tick - stamp)/TICK_HZ;
                    if (!stamp || age >= duration) continue;
                    const float pos = mixf(.09f,.91f,ease(out ? 1-age/duration : age/duration));
                    if (pos > u || pos <= prev) continue;
                    const float f = (pos-prev)/(u-prev);
                    const float wx = mixf(px,X,f), wy = mixf(py,y,f), wz = mixf(pz,Z,f);
                    const int good = out ? flow_makes(w->size) : w->size == MILL ? G_ORE : is_shop(w->size) ? G_STEEL : G_FISH;
                    show(o, M_WAGON, wx, wy, wz, turn, .83f, .8f, out ? 0xbb492d : 0x28628e, 0);
                    if (good >= 0) aboard(o, good, wx, wy, wz, turn, .8f);
                }
                if (j == steps) show(o, M_BUFFER, X, y, Z, atan2f(nz,nx), 1, 1, 0, 0);
            }
            prev = u; px = X; py = y; pz = Z;
        }
    }
}
static void bed(const State *s, Out *o) { // the rails, the crossings and the station. They stand still. While it is being built they come nearer from the port
    const Rail *r = &s->world.trade.rail; const Track *t = &s->track; if (!r->on || !t->n) return; const float done = 1 - (float)r->rise / RAIL_RISE, reach = ease(done * 1.15f) * t->len + 1; float x, y, z, x2, y2, z2;
    for (float a = 0; a + 1 < t->len && a < reach; a += 6) { // long pieces where it is straight, short ones around a curve, so no corners show
        float p[5][3]; const float e = fminf(a + 6, t->len), step = (e - a) / 4; for (int i = 0; i < 5; i++) round_point(t, a + step * (float)i, p[i]); const int bends = fabsf(remainderf(atan2f(p[4][2] - p[3][2], p[4][0] - p[3][0]) - atan2f(p[1][2] - p[0][2], p[1][0] - p[0][0]), 6.2831853f)) > .02f, by = bends ? 1 : 4;
        for (int i = 0; i < 4; i += by) { const float *q = p[i], *r2 = p[i + by], l = hypotf(r2[0] - q[0], r2[2] - q[2]); if (l > .1f) show(o, bends ? M_BEND : M_TRACK, (q[0] + r2[0]) / 2, (q[1] + r2[1]) / 2, (q[2] + r2[2]) / 2, atan2f(r2[2] - q[2], r2[0] - q[0]), l / (bends ? 1.5f : 6), 1, 0, 0); } }
    for (int i = 0; i < t->ncross; i++) if (t->cross[i].s < reach) show(o, M_CROSSING, t->cross[i].x, t->cross[i].y, t->cross[i].z, t->cross[i].turn, 1, 1, 0, 0);
    rail_point(t, 0, &x, &y, &z); rail_point(t, 3, &x2, &y2, &z2); show(o, M_BUFFER, x, y, z, atan2f(z2 - z, x2 - x) , 1, 1, 0, 0); if (done >= 1) { rail_point(t, t->len, &x, &y, &z); rail_point(t, t->len - 3, &x2, &y2, &z2); show(o, M_BUFFER, x, y, z, atan2f(z2 - z, x2 - x), 1, 1, 0, 0); }
    show(o, M_STATION, r->x, r->y, r->z, r->turn, 1, .04f + .96f * ease(done * 1.4f), 0xf4ecd8, 0xc9482f);
}
static void train(const State *s, Out *o, float more, float t) { // engine in front, on the side of the station: it pushes its wagons to the port and pulls them back
    static const float MID[WAGONS + 2] = {4.3f, 12.7f, 21.1f, 29.5f, 37.9f, 44.9f, 50.2f}; static const uint32_t SIDE_OF[3] = {0xa8432f, 0x3f6f86, 0x8a6a48};
    const Rail *r = &s->world.trade.rail; const Track *k = &s->track; if (!r->on || r->rise || !k->n) return; const float way = r->doing == TO_QUAY ? -1 : 1, at = clampf(r->at + r->speed * more * way, 0, fmaxf(k->len - TRAIN_LONG, 0)); int32_t kg[6] = {0}, left[6]; uint32_t C[6] = {0x9c4f35, 0x8d979f, 0x7fa9bd, 0xe6c98a, 0xc4c6c4, 0xf2a02c};
    for (int e = 0; e < WORKS; e++) { const int size = s->world.play.works[e].size; kg[size == MILL ? 0 : is_shop(size) ? 1 : 2] += r->raw[e]; kg[size == MILL ? 1 : size == FARM ? 3 : size == KILN ? 4 : is_shop(size) ? 5 : 2] += r->cans[e]; } memcpy(left, kg, sizeof left);
    float x, y, z, x2, y2, z2; for (int i = 0; i < WAGONS + 2; i++) { const float m = at + MID[i], half = i < WAGONS ? 2.5f : 1.8f; rail_point(k, m - half, &x, &y, &z); rail_point(k, m + half, &x2, &y2, &z2); const float turn = atan2f(z2 - z, x2 - x); x = (x + x2) / 2; y = (y + y2) / 2 - .02f; z = (z + z2) / 2;
        show(o, i < WAGONS ? M_WAGON : i == WAGONS ? M_TENDER : M_ENGINE, x, y, z, turn, 1, 1, SIDE_OF[i % 3], 0); if (i >= WAGONS) continue; int g = 0; while (g < 6 && left[g] <= 0) g++; if (g == 6) continue; const float full = clampf((float)left[g] / WAGON, .25f, 1); left[g] -= WAGON; show(o, M_HEAP, x, y + .7f + .35f * full, z, turn, 1, .8f + .5f * full, C[g], 0); }
    const int busy = r->speed > .1f; for (int i = 0; i < (busy ? 20 : 4); i++) { const float life = busy ? 3.4f : 4.4f, q = t / life + (float)i / (float)(busy ? 20 : 4), age = (q - floorf(q)) * life, u = age / life, back = clampf(at + MID[WAGONS + 1] + 2.95f - way * r->speed * age, 0, k->len), side = sinf((float)i * 2.4f + floorf(q) * 1.7f); rail_point(k, back, &x, &y, &z); show(o, M_PUFF, x + (.9f + side * .35f) * age, y + 4.6f + (busy ? 3.1f : 1.7f) * age - .28f * age * age, z + side * .4f * age, side * 3, (busy ? .45f + 1.5f * u : .3f + .9f * u) * ease((1 - u) * 3), (busy ? .45f + 1.5f * u : .3f + .9f * u) * ease((1 - u) * 3), 0, 0); } // steam
}
static void drawn_track(const State *s, Out *o) {
    const Railway *net = &s->world.railway;
    const int edit = s->ui.tool == TOOL_BUILD && s->ui.plan == PLAN_RAIL;
    for (uint32_t j = 0; j < net->count; j++) {
        const Road *line = &net->line[j];
        const int marked = edit && s->ui.remove_track == j+1;
        for (int i = 1; i < line->n; i++) {
            const float x = line->x[i-1], z = line->z[i-1];
            const float dx = line->x[i]-x, dz = line->z[i]-z, len = hypotf(dx,dz);
            if (len < .05f) continue;
            const float turn = atan2f(dz,dx), mx = x+.5f*dx, mz = z+.5f*dz;
            const float y0 = ground_at(s,x,z), y1 = ground_at(s,line->x[i],line->z[i]), y = (y0+y1)/2+.06f+.002f*(float)j;
            float curve = 0; int near = 0; // as the pieces before and after it lie, so they meet without a corner
            for (int e = -1; e <= 1; e += 2) if (i-1+e >= 0 && i+e < line->n) { const float a = atan2f(line->z[i+e]-line->z[i+e-1],line->x[i+e]-line->x[i+e-1]); curve += (float)e*remainderf(a-turn,6.2831853f)/len; near++; }
            if (near) curve /= (float)near;
            const float scale = len/4, sag = curve*len*len/8; // the ends stay where they are
            const int twin = s->rails.twin[j*ROADP+i] && s->rails.twin[j*ROADP+i-1]; // two lanes: drawn below
            if (!twin) show(o,M_SECTION,mx+sinf(turn)*sag,y,mz-cosf(turn)*sag,turn,scale,1,0,bent((y1-y0)/len,curve*scale));
            if (s->rails.crossing[j*ROADP+i]) for (int e = twin ? -1 : 0; e <= twin; e += 2) show(o,M_CROSSING,mx-sinf(turn)*RAIL_LANE*(float)e,y,mz+cosf(turn)*RAIL_LANE*(float)e,turn,1,1,0,0);
            if (marked) show(o,M_MARK,mx,y+.6f,mz,turn,1.4f,1,0xe0452e,0);
        }
    }
    for (uint32_t j = 0; j < net->count; j++) for (int e = 0; e < 2; e++) { // the shed where trains unload
        const Road *r = &net->line[j]; if ((e ? r->joined : r->works) != QUAY_END || r->n < 4) continue;
        const int a = e ? r->n-1 : 0, b = e ? r->n-4 : 3;
        show(o,M_TRAINHALL,r->x[a],ground_at(s,r->x[a],r->z[a]),r->z[a],atan2f(r->z[b]-r->z[a],r->x[b]-r->x[a]),1,1,0xe0553d,0);
    }
    for (int k = 0; k < WORKS && net->count; k++) { // a lane for each direction, up to where another train's way has them already
        const RailMap *map = &s->rails;
        if (!rail_serves(s,k) || map->two[k] <= 0) continue;
        float from = 0; for (int j = 0; j < k; j++) if (rail_serves(s,j)) from = fmaxf(from,map->both[k][j]);
        const float end = map->two[k]+map->fade[k];
        for (int out = 0; out < 2; out++) for (float d = from; d < end; d += 4) {
            const float e = fminf(d+4,end); float x0,z0,x1,z1,x2,z2,x3,z3;
            rail_lane(s,k,d,out,&x1,&z1); rail_lane(s,k,e,out,&x2,&z2);
            const float dx = x2-x1, dz = z2-z1, len = hypotf(dx,dz); if (len < .05f) continue;
            rail_lane(s,k,fmaxf(d-4,0),out,&x0,&z0); rail_lane(s,k,e+4,out,&x3,&z3);
            const float turn = atan2f(dz,dx), y0 = ground_at(s,x1,z1), y1 = ground_at(s,x2,z2);
            const float before = d >= 4 ? remainderf(turn-atan2f(z1-z0,x1-x0),6.2831853f) : 0, after = remainderf(atan2f(z3-z2,x3-x2)-turn,6.2831853f);
            const float curve = clampf((before+after)/2/len,-.12f,.12f), scale = len/4, sag = curve*len*len/8;
            show(o,M_SECTION,(x1+x2)/2+sinf(turn)*sag,(y0+y1)/2+.06f+.012f*(float)out,(z1+z2)/2-cosf(turn)*sag,turn,scale,1,0,bent((y1-y0)/len,curve*scale));
        }
    }
    for (int k = 0; k < WORKS && net->count; k++) { // the last rails, through the gate into the factory
        if (!rail_serves(s,k)) continue;
        const float gate = s->rails.dist[s->rails.gate[k]];
        for (float d = gate; d < s->rails.run[k]+53; d += 4) {
            float x1,z1,x2,z2;
            rail_spot(s,k,d,&x1,&z1);
            if (!rail_spot(s,k,d+4,&x2,&z2)) break;
            const float y1 = ground_at(s,x1,z1), y2 = ground_at(s,x2,z2);
            show(o,M_SECTION,(x1+x2)/2,(y1+y2)/2+.06f,(z1+z2)/2,atan2f(z2-z1,x2-x1),1,1,0,bent((y2-y1)/4,0));
        }
    }
    if (!edit) return;
    for (int k = 0; k <= WORKS; k++) {
        float x,z;
        if (k == WORKS) quay_at(s,34,s->town.port.deep-6,&x,&z);
        else {
            const Works *w = &s->world.play.works[k];
            if (!w->on || on_foot(w->size)) continue;
            lay_gate(w,0,&x,&z);
        }
        const uint32_t color = k == WORKS ? 0x55cdff : rail_serves(s,k) ? 0x35db91 : 0xffcf42;
        for (int i = 0; i < 10; i++) {
            const float a = i*.62831853f;
            show(o,M_MARK,x+5*cosf(a),ground_at(s,x,z)+.6f,z+5*sinf(a),a+1.5708f,.8f,1,color,color);
        }
    }
}

// The cars follow the way of their train one by one, so it bends in curves and joins.
static void freight(const State *s, Out *o, float more) {
    const Rail *r = &s->world.trade.rail;
    float d[CARS];
    for (int k = 0; k < WORKS && s->world.railway.count; k++) {
        const int n = rail_cars(s,k,more,d), z = s->world.play.works[k].size;
        const int good = r->cans[k] ? flow_makes(z) : z == MILL ? G_ORE : is_shop(z) ? G_STEEL : G_FISH;
        int load = r->raw[k]+r->cans[k];
        for (int i = 0; i < n; i++) {
            float x1,z1,x2,z2;
            const int full = i && load > 0 && good >= 0;
            if (i) load -= WAGON;
            const int out = !s->world.railway.train[k].returning;
            rail_lane(s,k,d[i]-2,out,&x1,&z1);
            if (!rail_lane(s,k,d[i]+2,out,&x2,&z2)) continue; // inside the factory
            const float x = (x1+x2)/2, Z = (z1+z2)/2, y1 = ground_at(s,x1,z1), y2 = ground_at(s,x2,z2), y = (y1+y2)/2+.06f, turn = atan2f(z2-z1,x2-x1);
            show(o,i ? M_WAGON : M_ENGINE,x,y,Z,turn,1,1,PAINT[k%6],bent((y2-y1)/4,0));
            if (full) aboard(o,good,x,y,Z,turn,1);
        }
    }
}

// The war on your beach: the fleet, both armies, their guns, and the fire and smoke between them.
// Where somebody is comes from the time alone, so nothing here has to be saved: who_at gives the place of a group at any second, and how fast it changes says if they run.
typedef struct { int e, k, gun, n; float since; } Who; // e: whose. k: their number in the ranks. since: seconds since they left the town, below zero when they are at the front. n: how many left with them, times 100, plus their number among those
typedef struct { const State *s; const Siege *w; Front f; Pt beach; float t, now, go, ends; int fights, area; } Fight; // t: seconds of this stage, now: of the whole game. go: how far along the way from the town they turn off to the front
#define LANDS_ (WAR_LANDING * HOUR / 120.f)
static const float COL_[15] = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6, 7, -7};
static float leap(int e, int k, float now, float *part, int *turn) { // the first two rows take turns: one shoots, the other runs up past it. 0: behind, 1: in front
    const float q = now / (7.5f + 2 * rnd(k % 15, e, 41)) + rnd(k % 15, e, 42) + (k / 15 ? .5f : 0) + 40, v = q - floorf(q); if (part) *part = v; if (turn) *turn = (int)q; return v < .16f ? v / .16f : v < .5f ? 1 : v < .66f ? 1 - (v - .5f) / .16f : 0;
}
static void aside(const State *s, float *x, float *z) { // round the buildings, not through them
    #define ROUND(X, Z, R) do { const float dx = *x - (X), dz = *z - (Z), d = dx * dx + dz * dz; if (d < (R) * (R)) { const float l = (R) / fmaxf(sqrtf(d), .5f); *x = (X) + dx * l; *z = (Z) + dz * l; } } while (0)
    for (int j = 0; j < s->town.nhome; j++) { const Home *q = &s->town.home[j]; if (q->is) ROUND(q->x, q->z, 9.f); } for (int j = 0; j < PLANTS; j++) { const Plant *q = &s->world.trade.power.plant[j]; if (q->on) ROUND(q->x, q->z, 19.f); } for (int j = 0; j < WORKS; j++) { const Works *q = &s->world.play.works[j]; if (q->on) ROUND(q->x, q->z, 27.f); }
    #undef ROUND
}
static Pt rank_at(const State *s, const Front *f, const Who *q, float ahead) { // the place in the ranks. ahead: how far those of the first two rows are up at the front
    const int row = q->k / 15, id = q->k + 500 * q->e + 200 * q->gun; float deep = q->gun ? 46 + 16 * (float)(q->k / 12) : row < 2 ? mixf(25, 9, ahead) : 16 + 11 * (float)row, side = q->gun ? COL_[q->k % 12] * 17 + (q->k / 12 ? 8 : 0) : COL_[q->k % 15] * 14 + (row & 1 ? 7 : 0) + 5 * (rnd(id, 2, 5) - .5f); const float sign = q->e ? 1 : -1; Pt p = f->at;
    for (int i = 0; i < 9; i++) { const float off = fmaxf(fabsf(side) - 100, 0), d = f->line + off * off * f->bent + sign * deep; p = (Pt){f->at.x + f->n.x * d - f->n.z * side, f->at.z + f->n.z * d + f->n.x * side}; if (ground_at(s, p.x, p.z) > (q->e ? -.7f : .5f)) break; side *= .8f; deep *= .85f; } // nobody stands in deep water
    aside(s, &p.x, &p.z); return p;
}
static Pt along_(Pt a, Pt b, float t) { t = clampf(t, 0, 1); return (Pt){mixf(a.x, b.x, t), mixf(a.z, b.z, t)}; }
static Pt from_town(const Fight *b, Pt to, float part) { // on the way from the town to a place at the front
    const WarWay *w = &b->s->warway[b->area]; if (w->n < 2) return along_(b->s->camp[0], to, part); int last = 0; while (last + 1 < w->n && w->at[last + 1] <= b->go) last++; const Pt off = w->p[last]; const float rest = hyp(to.x - off.x, to.z - off.z), d = clampf(part, 0, 1) * (w->at[last] + rest); if (d >= w->at[last]) return along_(off, to, (d - w->at[last]) / fmaxf(rest, 1));
    int i = 0; while (i + 1 < last && w->at[i + 1] < d) i++; return along_(w->p[i], w->p[i + 1], (d - w->at[i]) / fmaxf(w->at[i + 1] - w->at[i], .1f));
}
static int who_at(const Fight *b, const Who *q, float ago, Pt *at) { // where they were so many seconds ago. 0: nowhere to be seen
    const State *s = b->s; const Siege *w = b->w; const float t = b->t - ago, ahead = q->gun || q->k >= 30 ? 0 : b->fights ? leap(q->e, q->k, b->now - ago, NULL, NULL) : q->k < 15; const Pt here = rank_at(s, &b->f, q, ahead); const float wave = .13f * (float)q->k + (q->gun ? 2 : 0); *at = here;
    if (q->since >= 0) { const float go = q->since - ago - 5 * (float)(q->n % 100) / fmaxf((float)(q->n / 100), 1); if (go < 0) *at = s->camp[q->k % SQUADS]; else *at = from_town(b, here, go / (WAR_MARCH * HOUR / 120.f - 5)); return 1; }
    if (q->e == OURS) { if (w->stage == WAR_NONE) { const Pt home = s->camp[q->gun ? SQUADS - 1 - q->k % SQUADS : q->k % SQUADS]; const float left = 1 - (t - wave) / 22; *at = left > 0 && w->won + w->fallen > 0 ? left > .06f ? from_town(b, here, left) : along_(home, from_town(b, here, .06f), left / .06f) : home; } if (w->stage == WAR_SAILS) { const float go = (t - wave) / 22; *at = go < .06f ? along_(s->camp[q->gun ? SQUADS - 1 - q->k % SQUADS : q->k % SQUADS], from_town(b, here, .06f), go / .06f) : from_town(b, here, go); } }
    if (w->stage == WAR_HELD && !w->again) { const Front e = war_shape(s, 1, 0); *at = along_(here, rank_at(s, &e, q, q->k < 15), (t - .06f * (float)q->k) / (LANDS_ - 3)); return 1; }
    if (q->e == OURS) return 1; if (w->stage == WAR_SAILS || w->stage == WAR_WAITS || w->stage == WAR_NONE) return 0;
    const Yard *y = &s->town.port; const float side = COL_[(q->k * 7 + 3 * q->gun) % 7] * 23 + 4 * (rnd(q->k, 1, 43) - .5f); const Pt shore = {b->beach.x + y->ox * 5 + y->ax * side, b->beach.z + y->oz * 5 + y->az * side}; const float run = fmaxf(hyp(here.x - shore.x, here.z - shore.z) / 11, 1);
    if (w->stage == WAR_FIGHT && !w->again) { if (t < wave * .5f) return 0; *at = along_(shore, here, (t - wave * .5f) / run); } if (w->stage == WAR_LEAVES) { if (t > run + wave * .4f) return 0; *at = along_(here, shore, (t - wave * .4f) / run); } return 1;
}
static Fight fight_of(const State *s, float more) {
    const Siege *w = &s->world.siege; Fight b = {.s = s, .w = w, .beach = war_beach(s), .t = ((float)(s->world.play.tick - w->since) + more) / 120, .now = ((float)(s->world.play.tick % (DAY * 40)) + more) / 120, .ends = ((float)w->until - (float)s->world.play.tick - more) / 120, .area = w->area == AREA_SOUTH}; b.f = war_shape(s, (int)w->again, w->stage ? war_ground(s, more) : GROUND / 2); if (w->stage == WAR_NONE && w->won + w->fallen > 0) b.f = war_shape(s, (int)w->again, war_ground(s, more));
    b.fights = w->stage == WAR_FIGHT && (w->again || b.t > LANDS_ - 3); const WarWay *y = &s->warway[b.area]; b.go = y->len; for (int i = 1; i < y->n; i++) if ((y->p[i].x - b.f.at.x) * b.f.n.x + (y->p[i].z - b.f.at.z) * b.f.n.z > b.f.line - 34) { b.go = y->at[i - 1]; break; } return b; // before the way comes too close to them
}
static int groups(float men) { return (int)ceilf(men / SQUAD - .001f); }
static int everyone(const State *s, float more, Who out[UNITS]) { // every group and every gun of both sides
    const Siege *w = &s->world.siege; int n = 0; for (int e = 0; e < 2; e++) {
        int men = 0, guns = 0; const int all = groups(w->men[e]), big = (int)ceilf(w->guns[e] - .01f); for (; men < all && men < SQUADS; men++) out[n++] = (Who){e, men, 0, 0, -1}; for (; guns < big && guns < GUNS_SEEN; guns++) out[n++] = (Who){e, guns, 1, 0, -1}; if (e) break;
        for (int i = 0; i < MARCHES; i++) { const March *m = &w->march[i]; const float since = ((float)(s->world.play.tick - m->since) + more) / 120; const int a = groups(m->men), g = (int)ceilf(m->guns - .01f); for (int j = 0; j < a && men < SQUADS; j++, men++) out[n++] = (Who){e, men, 0, a * 100 + j, since}; for (int j = 0; j < g && guns < GUNS_SEEN; j++, guns++) out[n++] = (Who){e, guns, 1, g * 100 + j, since}; } }
    return n;
}
static int fleet(const Fight *b, Unit out[4]) { // four ships: two days under way, then at anchor. They leave the way they came
    const State *s = b->s; const Siege *w = b->w; const Yard *y = &s->town.port; if (!w->stage) return 0; const float in = atan2f(-y->oz, -y->ox), all = WAR_LEAVE_DAYS * DAY / 120.f, gone = w->stage == WAR_LEAVES ? clampf((b->t - 32) / (all - 32), 0, 1) : 0, way = w->stage == WAR_SAILS ? clampf(b->t / (WAR_SAIL_DAYS * DAY / 120.f), 0, 1) : 1, far = 1500 * ((1 - way) * (1 - way * .35f) + gone * gone); int n = 0;
    static const float AT[4][2] = {{235, 0}, {290, -95}, {305, 88}, {380, 15}}; for (int i = 0; i < 4; i++) { const float x = b->beach.x + y->ox * (AT[i][0] + far) + y->ax * AT[i][1] * (1 + far / 1500), z = b->beach.z + y->oz * (AT[i][0] + far) + y->az * AT[i][1] * (1 + far / 1500); if (fabsf(x) > WORLD / 2 || fabsf(z) > WORLD / 2) continue; const float lies = in + .9f + .12f * (float)i, out_ = in + 3.14159f; out[n++] = (Unit){x, 0, z, way < 1 ? in : w->stage == WAR_LEAVES ? mixf(lies, out_, ease((b->t - 20) / 14)) : lies, UNIT_SHIP, THEIRS, i, way < .97f || gone > .01f, 0}; }
    return n;
}
int war_units(const State *s, float more, Unit out[UNITS]) { // for your clicks: groups, guns and ships
    const Fight b = fight_of(s, more); int n = fleet(&b, out); Who q[UNITS]; const int m = everyone(s, more, q); const float to = atan2f(b.f.n.z, b.f.n.x);
    for (int i = 0; i < m && n < UNITS; i++) { Pt p; if (who_at(&b, &q[i], 0, &p)) out[n++] = (Unit){p.x, fmaxf(ground_at(s, p.x, p.z), -.7f), p.z, q[i].e ? to + 3.14159f : to, q[i].gun ? UNIT_GUN : UNIT_SQUAD, (uint32_t)q[i].e, q[i].k, !q[i].gun && q[i].k % 3 == 0, 0}; } return n;
}
static void boats(const Fight *b, Out *o) { // seven boats bring them from the ships to the beach, and fetch those who are left
    const Siege *w = b->w; const Yard *y = &b->s->town.port; if (w->stage == WAR_NONE || w->stage == WAR_SAILS || (w->stage == WAR_LEAVES && b->t > 40)) return; const float in = atan2f(-y->oz, -y->ox);
    for (int i = 0; i < 7; i++) { const float late = .5f * rnd(i, 4, 43), T = b->t - late; float d = 1; int full = 0, out = 0; // d: 1 at the ships, 0 on the beach
        if (w->stage == WAR_WAITS) d = clampf((b->ends + late) / 11, 0, 1), full = 1; else if (w->stage == WAR_FIGHT && !w->again) d = clampf((T - LANDS_) / 14, 0, 1), out = 1; else if (w->stage == WAR_LEAVES) { out = T > 17; full = out; d = out ? clampf((T - 17) / 14, 0, 1) : clampf(1 - T / 9, 0, 1); }
        const float side = COL_[i] * 23, far = mixf(3, 175 + 9 * (float)(i % 3), d), x = b->beach.x + y->ox * far + y->ax * side, z = b->beach.z + y->oz * far + y->az * side, turn = out && d > .02f ? in + 3.14159f * ease(d * 14) : in; show(o, M_LANDER, x, 0, z, turn, 1, 1, 0xb8402c, 0); if (full && (d < 1 || w->stage != WAR_WAITS)) show(o, M_ABOARD, x, .5f, z, turn, 1, 1, 0xb8402c, 0xb8402c); if (d > .06f && d < 1) show(o, M_WAKE, x - cosf(turn) * 7, .12f, z - sinf(turn) * 7, turn, 12, 1, 0, 0); }
}
enum { MAN_RUNS = M_SOLDIER, MAN_KNEELS = M_SOLDIER + 4, MAN_STANDS, MAN_LIES, MAN_FALLS, MAN_RESTS };
static float grown(const State *s) { return mixf(1.7f, 1.05f, ease(s->world.cam.now.foot)); } // from above they are drawn larger, so that you see them. When you stand among them they are as tall as you
typedef struct { int id, how, turn, front, runs, falls; float x, y, z, way, part; } Man;
static const Downed *hit_by_you(const State *s, int id) { const Gunner *g = &s->gunner; if (!g->on) return NULL; for (int i = 0; i < DOWNED && i < (int)g->ndown; i++) if (g->down[i].id == id && s->world.play.tick - g->down[i].at < GUN_LIES + 300) return &g->down[i]; return NULL; }
static int man_at(const Fight *b, const Who *q, int i, float face, float risk, Man *m) { // one of the six of a group: where he is and what he does. 0: nowhere to be seen
    static const float OFF[6][2] = {{2.4f, .3f}, {.6f, 4.4f}, {1.2f, -4.6f}, {-2.6f, 2.2f}, {-3.2f, -2.4f}, {-5.2f, .2f}}; const State *s = b->s; const int front = b->fights && q->since < 0 && q->k < 30;
        const int id = q->k * 6 + i + 900 * q->e; const Downed *hit = q->e ? hit_by_you(s, id) : NULL; float ago = .7f * rnd(id, 1, 44), part = 0; int turn = 0, falls = 0; if (front) { leap(q->e, q->k, b->now - ago, &part, &turn); const float when = .2f + .26f * rnd(id, turn, 46); if (rnd(id, turn, 45) < risk && part > when) { falls = part < .64f ? 1 : 2; if (falls == 1) ago += (part - when) * (7.5f + 2 * rnd(q->k % 15, q->e, 41)); } }
        Pt p, was; if (!who_at(b, q, ago, &p)) return 0; if (!who_at(b, q, ago + .12f, &was)) was = p; float vx = (p.x - was.x) / .12f, vz = (p.z - was.z) / .12f; const uint32_t gone = hit ? s->world.play.tick - hit->at : 0; if (hit && gone < GUN_LIES) return 0; if (hit) falls = 2; if (falls == 2) { const float back = 26 * clampf(hit ? 1 - (float)(gone - GUN_LIES) / 300 : 1 - (part - .64f) / .24f, 0, 1), sign = q->e ? 1 : -1; p.x += b->f.n.x * back * sign; p.z += b->f.n.z * back * sign; if (back > 0) vx = -b->f.n.x * sign * 9, vz = -b->f.n.z * sign * 9; } // somebody else runs up and takes his place
        const float sx = 1.7f * OFF[i][0] + 1.6f * (rnd(id, 2, 44) - .5f), sz = 1.7f * OFF[i][1] + 1.6f * (rnd(id, 3, 44) - .5f), cs = cosf(face), sn = sinf(face), x = p.x + sx * cs - sz * sn, z = p.z + sx * sn + sz * cs, y = fmaxf(ground_at(s, x, z), -.8f); const int runs = falls != 1 && vx * vx + vz * vz > 5; const float way = runs ? atan2f(vz, vx) : face + .3f * (rnd(id, turn, 47) - .5f);
        int how; if (falls == 1) how = MAN_FALLS; else if (runs) how = MAN_RUNS + (int)(b->now * 8.5f + 4 * rnd(id, 5, 44)) % 4; else if (b->fights && q->since < 0) { const float r = rnd(id, turn, 48); how = part > .16f && part < .5f && front ? r < .5f ? MAN_KNEELS : r < .8f ? MAN_STANDS : MAN_LIES : r < .55f ? MAN_KNEELS : MAN_LIES; } else how = b->w->stage == WAR_WAITS && q->k < 15 ? i & 1 ? MAN_KNEELS : MAN_RESTS : MAN_RESTS;
    *m = (Man){id, how, turn, front, runs, falls, x, y, z, falls == 1 ? face + 2 * rnd(id, turn, 49) : way, part}; return 1;
}
static void soldiers(const Fight *b, Out *o, const Who *q, uint32_t c, float face, float risk) { // six of them, each a little later than the one before and with a mind of his own
    const float big = grown(b->s), u = big / 1.7f; for (int i = 0; i < 6; i++) { Man m; if (!man_at(b, q, i, face, risk, &m)) continue; const int id = m.id, how = m.how; const float x = m.x, y = m.y, z = m.z, way = m.way, part = m.part;
        show(o, how, x, y, z, way, big, big, c, c); if (!m.front || m.runs || m.falls || part < .17f || part > .5f) continue; const float every = .7f + .8f * rnd(id, 6, 44), r = b->now / every + rnd(id, 7, 44), a = (r - floorf(r)) * every; if (a < .09f) { const float h = u * (how == MAN_LIES ? .5f : how == MAN_KNEELS ? 1.9f : 2.6f); show(o, M_FLASH, x + cosf(way) * 2.9f * u, y + h, z + sinf(way) * 2.9f * u, way, .5f * u, .5f * u, 0, 0); }
    }
}
static float risk_of(const Siege *w, int e) { const float a = war_strength(w, OURS), b = war_strength(w, THEIRS); return a + b > 0 ? .06f + .3f * (e ? a : b) / (a + b) : 0; } // how likely it is that one of them falls the next time he runs up
int war_foes(const State *s, Foe out[FOES]) { // every enemy near enough for your rifle, exactly where he is drawn
    const Fight b = fight_of(s, 0); Who q[UNITS]; const int m = everyone(s, 0, q); const float face = atan2f(b.f.n.z, b.f.n.x) + 3.14159f, risk = risk_of(b.w, THEIRS), big = grown(s); int n = 0;
    for (int i = 0; i < m; i++) { Pt p; if (!q[i].e || q[i].gun || !who_at(&b, &q[i], 0, &p) || hyp(p.x - s->player.pos[0], p.z - s->player.pos[2]) > GUN_FAR + 20) continue;
        for (int j = 0; j < 6 && n < FOES; j++) { Man a; if (!man_at(&b, &q[i], j, face, risk, &a) || a.falls == 1) continue; out[n++] = (Foe){a.id, a.x, a.y, a.z, big * (a.how == MAN_LIES ? .5f : a.how == MAN_KNEELS ? 1.3f : 1.78f), big * (a.how == MAN_LIES ? .75f : a.runs ? .42f : .34f), !a.runs}; } }
    return n;
}
static void yours(const State *s, Out *o, float more) { // what only you see down there: your sandbags, your shots, and whoever you hit
    const Gunner *g = &s->gunner; if (!g->on) return; const Player *p = &s->player; const uint32_t now = s->world.play.tick; const float big = grown(s); show(o, M_BAGS, g->wx, ground_at(s, g->wx, g->wz) - .02f, g->wz, g->wturn, 1, 1, 0, 0);
    for (int i = 0; i < DOWNED && i < (int)g->ndown; i++) { const Downed *d = &g->down[i]; const float a = ((float)(now - d->at) + more) / 120, v = clampf(a / .22f, 0, 1); if (a > GUN_LIES / 120.f) continue; if (v < 1) show(o, MAN_STANDS, d->x, d->y - .9f * v * v, d->z, d->turn, big, big * (1 - .45f * v), 0xc23a26, 0xc23a26); else show(o, MAN_FALLS, d->x, d->y - .35f * clampf(a - GUN_LIES / 120.f + 1, 0, 1), d->z, d->turn, big, big, 0xc23a26, 0xc23a26); }
    if (g->spot_at) { const float a = ((float)(now - g->spot_at) + more) / 120, v = a / .5f; if (a >= 0 && v < 1) { const float h = (.08f + .22f * v) * (1 - v * v); show(o, M_PUFF, g->spot[0], g->spot[1] + .5f * v, g->spot[2], g->spot[0], h, h, 0, 0); } }
    if (g->shots && now - (g->next - GUN_EVERY) < 5) { const float yaw = p->yaw, c = cosf(p->pitch), X = sinf(yaw), Z = -cosf(yaw), l = 1.5f, side = .15f; show(o, M_FLASH, p->pos[0] + X * c * l - Z * side, p->pos[1] + 1.68f - DUCKED * g->duck - .1f + sinf(p->pitch) * l, p->pos[2] + Z * c * l + X * side, atan2f(Z, X), .075f, .075f, 0, 0); }
}
static void battle(const State *s, Out *o, float more) {
    const Siege *w = &s->world.siege; const uint32_t C[2] = {0x2fa84f, 0xc23a26}; const Fight b = fight_of(s, more); const float to = atan2f(b.f.n.z, b.f.n.x), t = b.now, tall = mixf(clampf(s->world.cam.now.dist / 120, 1, 7), 1, s->world.cam.now.foot); Unit ship[4]; const int n = fleet(&b, ship);
    for (int i = 0; i < n; i++) { const Unit *q = &ship[i]; const float big = q->id != 1 && q->id != 2 ? 1 : .8f; show(o, M_WARSHIP, q->x, 0, q->z, q->turn, big, big, C[1], C[1]); if (q->front) show(o, M_WAKE, q->x - cosf(q->turn) * 40, .12f, q->z - sinf(q->turn) * 40, q->turn, 46, 1, 0, 0); } boats(&b, o);
    Who q_[UNITS]; const int m = everyone(s, more, q_); for (int i = 0; i < m; i++) {
        const Who *q = &q_[i]; Pt p, was; if (!who_at(&b, q, 0, &p)) continue; const float face = q->e ? to + 3.14159f : to, g = fmaxf(ground_at(s, p.x, p.z), -.7f); const uint32_t c = C[q->e]; const int id = q->k + 100 * q->gun + 500 * q->e;
        if (!q->gun) { soldiers(&b, o, q, c, face, risk_of(w, q->e)); if (q->k % 3 == 0) show(o, M_FLAG, p.x - cosf(face) * 6, g, p.z - sinf(face) * 6, .5f + .25f * sinf(t * 1.7f + (float)q->k), tall, tall, c, c); if (w->stage == WAR_WAITS && q->k < 15) show(o, M_BAGS, p.x + cosf(face) * 7, g, p.z + sinf(face) * 7, face, 1.3f, 1.3f, 0, 0); continue; }
        if (!who_at(&b, q, .12f, &was)) was = p; const float vx = p.x - was.x, vz = p.z - was.z; const int rolls = vx * vx + vz * vz > .08f; const float turn = rolls ? atan2f(vz, vx) : face + .2f * (rnd(id, 4, 5) - .5f); show(o, M_GUN, p.x, g, p.z, turn, 1.9f, 1.9f, c, c); if (rolls || !b.fights) continue;
        const float every = 3.2f + 1.5f * rnd(id, 6, 5), r = t / every + rnd(id, 7, 5), a = (r - floorf(r)) * every, mx = p.x + cosf(turn) * 7.4f, mz = p.z + sinf(turn) * 7.4f, my = g + 4.4f; if (a < .11f) show(o, M_FLASH, mx, my, mz, turn, 2, 2, 0, 0); if (a < 2) { const float v = a / 2, h = (.45f + 1.1f * v) * (1 - v * v); show(o, M_PUFF, mx, my + 4 * v, mz, r, h, h, 0, 0); }
        const float land = a - .8f; if (land > 0 && land < 1.7f) { const float hit = 60 + 34 * rnd(id, (int)r, 11), X = p.x + cosf(face) * hit + 14 * (rnd(id, (int)r, 12) - .5f), Z = p.z + sinf(face) * hit + 14 * (rnd(id, (int)r, 13) - .5f), h = fmaxf(ground_at(s, X, Z), 0), v = land / 1.7f, e = land < .14f ? 1.8f : (.7f + 1.7f * v) * (1 - v * v); show(o, land < .14f ? M_FLASH : M_PUFF, X, h + 1 + 6 * v, Z, r, e, e, 0, 0); } // where it comes down
    }
}
// Bombers fly straight in from the sea over what they want to hit, turn round over land and leave again. Whoever is shot down glides on, burning. // raid_units says where they are, for the picture and for your clicks.
#define BEND 300.f
#define AWAY_ 1270.f
typedef struct { float x, z, g, high, way, back, t; } Flight; // what they fly to, how high, which way, where they turn round, and seconds since the bombs fell
static int flight(const State *s, float more, Flight *f) { // 0: nobody in the sky
    const Raid *r = &s->world.raid; const Yard *y = &s->town.port; if (!r->at || !raid_place(s, (int)r->target, &f->x, &f->z)) return 0; f->t = ((float)((int64_t)s->world.play.tick - (int64_t)r->at) + more) / 120;
    f->back = r->turned ? ((float)((int64_t)r->turned - (int64_t)r->at)) / 120 * RAID_FAST : 150; const float d = f->t * RAID_FAST; if (f->back < -RAID_FAR || d < -RAID_FAR || d > f->back + BEND * 3.1416f + AWAY_) return 0;
    f->way = atan2f(-y->oz, -y->ox) + .7f * (rnd((int)r->raids, 1, 6) - .5f); f->g = fmaxf(ground_at(s, f->x, f->z), 0); f->high = f->g + RAID_HIGH; for (float q = -500; q < 460; q += 40) f->high = fmaxf(f->high, ground_at(s, f->x + cosf(f->way) * q, f->z + sinf(f->way) * q) + 45); return 1;
}
static void along_way(const Flight *f, float d, float side, float *x, float *z, float *turn) {
    const float c = cosf(f->way), n = sinf(f->way); float ahead = d, over = side; *turn = f->way; if (d > f->back) { const float a = (d - f->back) / BEND; if (a < 3.1416f) ahead = f->back + sinf(a) * (BEND - side), over = BEND - cosf(a) * (BEND - side), *turn += a; else ahead = f->back - (d - f->back - BEND * 3.1416f), over = 2 * BEND - side, *turn += 3.1416f; }
    *x = f->x + c * ahead - n * over; *z = f->z + n * ahead + c * over;
}
static void place(int i, float *back, float *side) { const int row = (i + 1) / 2; *back = 27 * (float)row; *side = (i & 1 ? -25.f : 25.f) * (float)row; } // they fly like geese
static float falls(const Raid *r, int i) { return i < (int)r->early ? -2.1f + .5f * (float)i : i < (int)r->down ? 1.2f + .7f * (float)(i - (int)r->early) : 1e9f; } // the second in which it is hit
typedef struct { float x, y, z, turn, climb, burns; int down; } Plane; // burns: seconds since it was hit. down: it is on the ground
static Plane plane(const State *s, const Flight *f, int i) {
    const Raid *r = &s->world.raid; float back, side; place(i, &back, &side); Plane p = {.burns = f->t - falls(r, i)}; const float hit = f->t - fmaxf(p.burns, 0); if (p.burns <= 0) { along_way(f, f->t * RAID_FAST - back, side, &p.x, &p.z, &p.turn); p.y = f->high + 1.5f * sinf(f->t * 1.3f + (float)i); return p; }
    float b = 0; for (; b < p.burns; b += .05f) { const float v = fminf(b + .05f, p.burns); float x, z, t; along_way(f, (hit + v * (1 - .05f * v)) * RAID_FAST - back, side + 5 * v * v * (i & 1 ? -1.f : 1.f), &x, &z, &t); const float y = f->high - 7 * v * v, g = fmaxf(ground_at(s, x, z), 0); p.x = x; p.z = z; p.turn = t; p.y = y; if (y < g) { p.y = g; p.down = 1; p.burns -= v; break; } }
    p.climb = -fminf(b * 14 / RAID_FAST, .45f); return p;
}
int raid_units(const State *s, float more, Unit out[FLYERS]) {
    const Raid *r = &s->world.raid; Flight f; const int sky = flight(s, more, &f), guns = raid_guns(s) < STANDS ? raid_guns(s) : STANDS; int n = 0; Plane lead = {0}; if (sky) lead = plane(s, &f, (int)r->planes - 1);
    for (int i = 0; i < guns; i++) { const float x = s->stand[i].x, z = s->stand[i].z; const float turn = sky && f.t < 9 ? atan2f(lead.z - z, lead.x - x) : atan2f(s->town.port.oz, s->town.port.ox) + .8f * (rnd(i, 3, 6) - .5f); out[n++] = (Unit){x, ground_at(s, x, z), z, turn, UNIT_AIRGUN, OURS, i, 0, 0}; }
    for (int i = 0; sky && i < (int)r->planes; i++) { const Plane p = plane(s, &f, i); if (!p.down) out[n++] = (Unit){p.x, p.y, p.z, p.turn, UNIT_BOMBER, THEIRS, i, p.burns > 0, p.climb}; }
    return n;
}
static void fire(const State *s, Out *o, float x, float y, float z, float big, float much, int id, float t) { // flames, and a black column that leans with the wind
    (void)s; for (int i = 0; i < 4; i++) { const float q = t * 6 + (float)i * 2.1f, a = .8f + .2f * sinf(q) * sinf(q * 1.7f + (float)id); show(o, M_FLAME, x + 1.3f * big * cosf((float)i * 1.9f + (float)id), y - .3f, z + 1.3f * big * sinf((float)i * 1.9f + (float)id), (float)i * 1.3f, 1.15f * big * much, big * a * 1.5f * much, 0, 0); }
    const int n = 9; for (int i = 0; i < n; i++) { const float q = t / 6.5f + (float)i / (float)n + .13f * (float)id, v = q - floorf(q), p = big * (.6f + 1.6f * v) * fminf(v * 8, 1) * (1 - v * v * v) * much; show(o, M_SMOKE, x + 9 * big * v * v + sinf(q * 40) * .5f, y + big * (1 + 13 * v), z + 4 * big * v * v, floorf(q) * 1.7f + (float)i, p, p, 0, 0); }
}
static void raid(const State *s, Out *o, float more) {
    const Raid *r = &s->world.raid; const uint32_t C[2] = {0x2fa84f, 0xb8402c}; const float t = ((float)(s->world.play.tick % (DAY * 40)) + more) / 120; Unit u[FLYERS]; const int n = raid_units(s, more, u); Flight f; const int sky = flight(s, more, &f);
    for (int k = 0; k < HURTS; k++) { // what was hit burns until it is mended, less and less
        if (r->hurt[k] <= 0) continue; float x, z; if (!raid_place(s, k, &x, &z)) continue; const float much = clampf(r->hurt[k] / 24, .4f, 1), y = k < WORKS ? s->world.play.works[k].y : k < PLACE_PORT ? s->world.trade.power.plant[k - WORKS].y : k == PLACE_PORT ? s->town.port.y : fmaxf(ground_at(s, x, z), 0);
        if (k == PLACE_TRACK) { show(o, M_CRATER, x, y, z, .4f, 1.15f, 1.1f, 0, 0); show(o, M_RUBBLE, x + 3.4f, y, z + 2, 2, .5f, .6f, 0, 0); fire(s, o, x, y + .3f, z, .8f, much, k, t); continue; }
        const float big = k < WORKS ? 1.7f : 1.2f, wide = k < WORKS ? 15 : 8; for (int i = 0; i < 3; i++) { const float a = 2.1f * (float)i + (float)k, X = x + cosf(a) * wide, Z = z + sinf(a) * wide; show(o, i ? M_RUBBLE : M_CRATER, X, y, Z, a, i ? 1 : 1.4f, i ? 1 : 1.2f, 0, 0); if (i < 2) fire(s, o, x + cosf(a + .6f) * wide * .35f, y + (k == PLACE_PORT ? .5f : k < WORKS ? 7 : 3), z + sinf(a + .6f) * wide * .35f, big, much, k + i, t); } }
    for (int i = 0; i < n; i++) {
        const Unit *q = &u[i]; if (q->kind == UNIT_BOMBER) { const float d = f.t * RAID_FAST, big = 1.5f * ease(fminf((d + RAID_FAR) / 160, (f.back + BEND * 3.1416f + AWAY_ - d) / 160)); if (big < .02f) continue; show(o, M_BOMBER, q->x, q->y, q->z, q->turn, big, big, C[THEIRS], bent(q->deep, 0)); continue; }
        show(o, M_AIRGUN, q->x, q->y, q->z, q->turn, 1.7f, 1.7f, C[OURS], C[OURS]); show(o, M_BAGS, q->x + cosf(q->turn) * 5, q->y, q->z + sinf(q->turn) * 5, q->turn, 1.3f, 1.3f, 0, 0); if (!sky || f.t < -4.5f || f.t > 5) continue;
        const float every = .42f + .2f * rnd(i, 6, 6), e = t / every + rnd(i, 7, 6), a = (e - floorf(e)) * every; if (a < .1f) show(o, M_FLASH, q->x + cosf(q->turn) * 5.6f, q->y + 8.4f, q->z + sinf(q->turn) * 5.6f, q->turn, .8f, .8f, 0, 0);
        const int shot = (int)floorf(e); const float S = 60 * (rnd(shot, i, 12) - .5f), B = 90 * rnd(shot, i, 13), v = a / every; float x, z, w; along_way(&f, (f.t - a) * RAID_FAST - B, S * 1.4f, &x, &z, &w); const float p = v < .15f ? 1.1f : (1.2f + 1.6f * v) * (1 - v * v); show(o, v < .15f ? M_FLASH : M_SMOKE, x, f.high + 26 * (rnd(shot, i, 14) - .5f), z, e, p, p, 0, 0); } // shells burst around them
    if (!sky) return;
    for (int i = 0; i < (int)r->planes; i++) {
        const Plane p = plane(s, &f, i); if (p.burns > 0 && !p.down) for (int j = 0; j < 9; j++) { const float b = .09f * (float)j; if (b > p.burns) break; Flight g = f; g.t -= b; const Plane q = plane(s, &g, i); const float h = j ? .9f + .3f * (float)j : 1.5f; show(o, j ? M_SMOKE : M_FLASH, q.x, q.y + .5f, q.z, (float)j, h, h, 0, 0); }
        if (p.down && p.burns < 14) { if (p.burns < .3f) show(o, M_FLASH, p.x, p.y + 2, p.z, 0, 9, 9, 0, 0); else if (p.y > .3f) fire(s, o, p.x, p.y, p.z, 1.4f, 1 - ease((p.burns - 8) / 6), i, t); } if (r->turned || i < (int)r->early) continue;
        float back, side; place(i, &back, &side); for (int j = 0; j < 4; j++) { const float fall = 1.9f, over = f.t - back / RAID_FAST - .1f * ((float)j - 1.5f), v = (over + fall) / fall, aim = fminf(1, 22 / fmaxf(hyp(back, side), 1)); if (v < 0) continue; float x, z, w; // they drift together: the whole flight aims at one thing
            along_way(&f, over * RAID_FAST * (v < 1), side * mixf(1, aim, clampf(v, 0, 1)), &x, &z, &w); const float X = x + (v < 1 ? 0 : 9 * (rnd(i, j, 21) - .5f) + cosf(f.way) * 9 * ((float)j - 1.5f)), Z = z + (v < 1 ? 0 : 9 * (rnd(i, j, 22) - .5f) + sinf(f.way) * 9 * ((float)j - 1.5f)); if (v < 1) { show(o, M_BOMB, x, mixf(f.high - 2, f.g, v * v), z, w, 1.6f, 1.6f, 0, 0); continue; }
            const float a = over, y = fmaxf(ground_at(s, X, Z), 0); if (a < .22f) show(o, M_FLASH, X, y + 2, Z, (float)j, 6 + 14 * a, 6 + 14 * a, 0, 0); else if (a < 4) { const float e = (a - .22f) / 3.8f, h = (1.8f + 3 * e) * (1 - e * e); show(o, M_SMOKE, X, y + 3 + 11 * sqrtf(e), Z, (float)(i + j), h, h, 0, 0); if (j & 1) show(o, M_PUFF, X + 3, y + 1 + 4 * e, Z - 2, (float)i, h * .8f, h * .6f, 0, 0); } } }
}

void live(State *s, Mesh *m, int slot, float ahead) {
    Out o = {s, MOVER_0(slot), MOVER_0(slot) + MOVERS}; m->mover_0 = o.at; m->movers = 0; Play *p = &s->world.play; if (!p->made) { s->nbuilt = 0; return; }
    const Yard *y = &s->town.port; const float more = ahead * (float)p->speed / 120, t = ((float)(p->tick % (DAY * 40)) + ahead * (float)p->speed) / 120, along = atan2f(y->az, y->ax); float x, z, turn, h;

    Out b = {s, BUILT_0, BUILT_0 + BUILT}; for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (!w->on) continue; const float up = ease(1 - (float)w->rise / 960); if (w->size == FARM) { show(&b, M_FARM, w->x, w->y, w->z, w->turn, 1, .04f + .96f * up, 0xb5402c, 0xb5402c); for (int e = 0; e < PLOTS; e++) if (s->field[e].on) show(&b, M_FIELD, s->field[e].x, s->field[e].y, s->field[e].z, w->turn, 1, .1f + .9f * up, 0xffffff, 0xffffff); continue; } if (w->size == SCHOOL) { show(&b, M_SCHOOL, w->x, w->y, w->z, w->turn, 1, .04f + .96f * up, 0xf6f1e4, 0x2f86b0); continue; } if (w->size == BASE) { show(&b, M_BASE, w->x, w->y, w->z, w->turn, 1, .04f + .96f * up, 0x5b7040, 0x5b7040); continue; } show(&b, w->size == FORGE ? M_FORGE : w->size == SHELLS ? M_SHELLS : w->size == KILN ? M_KILN : w->size == MILL ? M_MILL : w->size == BIG ? M_BIGGER : M_CANNERY, w->x, w->y, w->z, w->turn, 1, w->size == BIG ? .62f + .38f * up : .04f + .96f * up, w->size == KILN ? 0x2f86b0 : w->size == MILL ? 0x77828d : PAINT[(k + 1) % BOATS], w->size == KILN ? 0x2f86b0 : w->size == MILL ? 0x77828d : PAINT[(k + 1) % BOATS]); } power(s, &b);
    for (int i = 0; i < s->town.nhome; i++) { const Home *q = &s->town.home[i]; if (!q->is) continue; float tall; const int model = grow_model(q, &tall, p->tick); show(&b, model, q->x, q->y, q->z, q->turn, q->kind == 5 ? .72f : q->kind == 4 ? .66f : 1, tall, q->a, q->b); } bed(s, &b); sidings(s, &b); drawn_track(s, &b); s->nbuilt = b.at - BUILT_0;

    for (int k = 0; k < BOATS; k++) { const Boat *q = &p->boat[k]; if (!q->on) continue; x = q->x + cosf(q->turn) * q->speed * more; z = q->z + sinf(q->turn) * q->speed * more; { const float big = play_boat_size(s); show(&o, M_TRAWLER, x, 0, z, q->turn, big, big, PAINT[k], PAINT[k]); }
        if (q->speed > 3) show(&o, M_WAKE, x - cosf(q->turn) * 5, .12f, z - sinf(q->turn) * 5, q->turn, fminf(q->speed, 21) * .75f, 1, 0, 0); if (q->doing == UNLOADING || q->doing == FISHING) gulls(&o, x, z, 8, 13, 5, t, (uint32_t)k + 40); }
    for (int k = 0; k < SHOALS; k++) { const Shoal *q = &p->shoal[k]; show(&o, M_BUOY, q->x, 0, q->z, 0, 1, 1, 0, 0); gulls(&o, q->x, q->z, 9, 26, 2 + (int)(7.f * (float)q->fish / (float)q->most), t, (uint32_t)k); }

    static const uint32_t LOADS[GOODS] = {[G_WHEAT] = 0xe6c98a, [G_CEMENT] = 0xd9dbd8, [G_ORE] = 0xb5522f, [G_STEEL] = 0xb9c6cf, [G_MACH] = 0xf2a02c, [G_AMMO] = 0x6f7d3f};
    for (int i = 0; i < LORRIES; i++) { const Lorry *l = &p->lorry[i]; const Loop *r = &s->loop[l->works]; const Works *w = &p->works[l->works]; if (!l->on || !w->on) continue; const uint32_t c = PAINT[(l->works + 1) % BOATS];
        if (l->doing != AT_WORKS && r->n) { on_loop(r, l->at + l->speed * more, &x, &h, &z, &turn); show(&o, w->size >= MILL ? M_HAULER : M_LORRY, x, h + .06f, z, turn, 1, 1, c, c);
            const int g = l->raw > 0 ? w->size == MILL ? G_ORE : is_shop(w->size) ? G_STEEL : -1 : l->cans > 0 ? w->size == MILL ? G_STEEL : is_shop(w->size) ? shop_good(w->size) : w->size == KILN ? G_CEMENT : w->size == FARM ? G_WHEAT : -1 : -1; if (g >= 0) show(&o, M_BOX, x - cosf(turn) * 1.3f, h + 2.35f, z - sinf(turn) * 1.3f, turn, .42f, .42f, LOADS[g], 0); /* a full truck looks full, in the colour of what it brings */ continue; }
        int slot_ = 0; for (int q = 0; q < i; q++) slot_ += p->lorry[q].on && p->lorry[q].works == l->works; const float side = slot_ & 1 ? -1 : 1, f = ease(l->spare / 240.f), px = side * (13 + 3.6f * (float)(slot_ / 2)), lx = mixf(0, px, f), lz = mixf(4, 9.5f, f * f), a = f * 1.5708f * (side > 0 ? 1 : -1) + (side > 0 ? 0 : 0), c1 = cosf(w->turn), s1 = sinf(w->turn);
        show(&o, w->size >= MILL ? M_HAULER : M_LORRY, w->x + lx * c1 - lz * s1, w->y + .06f, w->z + lx * s1 + lz * c1, w->turn + a, 1, 1, c, c); }


    const Ship *sh = &p->ship; float swing = 1, drop = 0; int hang = 0; if (sh->doing != AWAY) { const float u = ((float)sh->t + ahead * (float)p->speed) / 2400, left = sh->doing == ARRIVING ? 1 - u : sh->doing == DEPARTING ? u : 0, grow = ease((1 - left) * 25); ship_at(s, clampf(left, 0, 1), sh->doing == DEPARTING, &x, &z, &turn); show(&o, M_COASTER, x, 0, z, turn, fmaxf(grow, .02f), fmaxf(grow, .02f), 0xf4f1e8, 0); if (left > .25f) show(&o, M_WAKE, x - cosf(turn) * 14, .12f, z - sinf(turn) * 14, turn, 38 * grow, 1, 0, 0);
        if (sh->box && sh->hold > 0) { const float v = clampf(1 - ((float)sh->hold - ahead * (float)p->speed) / (float)play_box_time(p), 0, 1), full = clampf((v - .32f) / .68f, 0, 1), way = sh->box > 0 ? full : 1 - full; const uint32_t c = BOXES[sh->box > 0 ? 0 : 2]; // the empty hook comes back first, then the box goes over
            swing = ease(v < .32f ? sh->box > 0 ? 1 - v / .32f : v / .32f : way); drop = v < .32f ? 0 : mixf(y->y, 4.4f, way) + 7.5f * powf(sinf(full * 3.1416f), .5f); hang = 1;
            if (sh->crane == 1) { quay_at(s, -12.8f, mixf(17, -7.2f, swing), &x, &z); if (v < .32f) quay_at(s, -12.8f, sh->box > 0 ? 17 : -7.2f, &x, &z); } else hook(s, v < .32f ? sh->box > 0 ? 0 : 1 : swing, &x, &z); show(&o, M_BOX, x, v < .32f ? sh->box > 0 ? y->y : 4.4f : drop, z, along, 1, 1, c, 0); } }
    { // what loads it: a wooden boom that swings round, or the crane you bought
        const float top = y->y + (sh->crane == 1 ? 24 : 13.6f), low = hang && drop > 0 ? drop + 2.6f : top - 5; if (sh->crane == 1) quay_at(s, -12.8f, mixf(17, -7.2f, swing), &x, &z); else hook(s, swing, &x, &z);
        if (sh->crane <= 1) show(&o, M_ROPE, x, low, z, along, sh->crane ? 2 : 1, top - low, 0, 0); if (sh->crane == 1) show(&o, M_BOX, x, low, z, along, .42f, .12f, 0xf0a030, 0);
        if (!sh->crane) { float fx, fz; quay_at(s, FOOT_A, FOOT_B, &fx, &fz); show(&o, M_DERRICK, fx, y->y, fz, atan2f(z - fz, x - fx), 1, 1, 0, 0); }
        else { quay_at(s, y->half * -.22f, 11, &x, &z); show(&o, M_CRANE, x, y->y + .1f, z, atan2f(-y->ox, y->oz), 1, .03f + .97f * ease(1 - ((float)(sh->crane - 1) - (sh->crane > 1 ? (float)(p->tick % 120) / 120 : 0)) / 8), 0xe24a30, 0xf4efe2); } }
    train(s, &o, more, t); freight(s,&o,more); battle(s, &o, more); yours(s, &o, more); raid(s, &o, more);
    // What lies on the quay is what is really there: a box for every two tonnes of cans, a crate for every half tonne of fish, a stack of sacks for every tonne of wheat.
    for (int i = 0, n = (p->cans + 1999) / 2000; i < n && i < 18; i++) { quay_at(s, 16 + 12.8f * (float)(i % 3), 22.5f + 2.9f * (float)(i / 3 % 3), &x, &z); show(&o, M_BOX, x, y->y + 2.6f * (float)(i / 9), z, along, 1, 1, BOXES[(i * 5 + i / 3) % 6], 0); }
    for (int i = 0, n = (p->raw + 499) / 500; i < n && i < 60; i++) { quay_at(s, 21 + 2.5f * (float)(i % 12), 6.5f + 1.5f * (float)(i / 12 % 3), &x, &z); show(&o, M_BOX, x, y->y + .5f * (float)(i / 36), z, along, .19f, .19f, i % 3 ? 0x3f97c4 : 0xf0b04a, 0); }
    { static const uint32_t C[GOODS] = {[G_WHEAT] = 0xe6c98a, [G_FUEL] = 0x2b2d31, [G_CEMENT] = 0xc4c6c4, [G_COTTON] = 0xf4f1e8, [G_ORE] = 0x9c4f35, [G_COPPER] = 0xc9743f, [G_STEEL] = 0x8d979f, [G_MACH] = 0xf2a02c}; const Trade *q = &s->world.trade; int i = 0; for (int g = 0; g < GOODS; g++) for (int n = (q->stock[g] + 1999) / 2000, k = 0; k < n && i < 24; k++, i++) { quay_at(s, -20 - 7 * (float)(i % 4), 22.5f + 2.9f * (float)(i / 4 % 3), &x, &z); show(&o, M_BOX, x, y->y + 1.3f * (float)(i / 12), z, along, .5f, .5f, C[g], 0); } } // the goods of your orders, on the other half
    // A plan: the building where the mouse is, or the dashes of a road.
    const Ui *u = &s->ui; float half_[2]; const int plan_ = live_plan(s, half_); if (plan_) { const int plant = plan_ == 2; const float hx = half_[0], hz = half_[1]; const uint32_t c = u->ghost_why ? 0xe0452e : 0xffffff; const float c1 = cosf(u->ghost[2]), s1 = sinf(u->ghost[2]), gy = fmaxf(ground_at(s, u->ghost[0], u->ghost[1]), 1.9f) + .1f; show(&o, plan_ == 3 ? M_STATION : plant ? u->plan == PLAN_SOLAR ? M_SOLAR : M_GENERATOR : u->plan >= PLAN_MOVE ? MODEL_OF[s->world.play.works[(u->plan - PLAN_MOVE) % WORKS].size] : u->plan == PLAN_BASE ? M_BASE : u->plan == PLAN_SCHOOL ? M_SCHOOL : u->plan == PLAN_FORGE ? M_FORGE : u->plan == PLAN_SHELLS ? M_SHELLS : u->plan == PLAN_KILN ? M_KILN : u->plan == PLAN_MILL ? M_MILL : u->plan == PLAN_FARM || (u->show == 1 && u->start_size == FARM) ? M_FARM : M_CANNERY, u->ghost[0], gy, u->ghost[1], u->ghost[2], 1, 1, c, c);
        for (int i = 0; i < 28; i++) { const float e = (float)(i % 14) / 13 * 2 - 1, lx = i < 14 ? e * (hx - .5f) : i & 1 ? hx : -hx, lz = i < 14 ? hz : e * (hz - .5f); show(&o, M_MARK, u->ghost[0] + lx * c1 - lz * s1, gy, u->ghost[1] + lx * s1 + lz * c1, u->ghost[2] + (i < 14 ? 0 : 1.5708f), .8f, 1, c, c); } }
    if (u->show == 3) planned(s, &o, u->tie[0], u->tie[1]);
    for (int k = 0; k <= ZONES; k++) { const Zone *z = k < ZONES ? &s->world.play.zone[k] : &u->paint; if (!z->on || u->tool != TOOL_BUILD) continue; for (int e = 0; e < 2 * z->rows; e++) { float x, y, t; if (!zone_plot(z, e, &x, &y, &t) || (k < ZONES && zone_taken(&s->world.play, x, y))) continue; const float c1 = cosf(t), s1 = sinf(t); // the plots that wait for a factory
        for (int i = 0; i < 40; i++) { const float q = (float)(i / 2 % 10) / 9 * 2 - 1, lx = i < 20 ? q * 21.5f : i & 1 ? 22 : -22, lz = i < 20 ? i & 1 ? 17 : -17 : q * 16.5f, px = x + lx * c1 - lz * s1, pz = y + lx * s1 + lz * c1; show(&o, M_MARK, px, fmaxf(ground_at(s, px, pz), .5f) + .2f, pz, t + (i < 20 ? 0 : 1.5708f), 1.3f, 1.6f, 0xffffff, 0xffffff); } } }
    if ((u->tool == TOOL_BUILD && ((u->plan == PLAN_ROAD && (u->drew || u->sending)) || u->plan == PLAN_ZONE || u->plan == PLAN_RAIL)) || u->show == 2) for (int i = 0; i + 1 < u->way.n; i++) { const float *X = u->way.x, *Z = u->way.z; const uint32_t c = ((u->plan == PLAN_ROAD || u->plan == PLAN_RAIL) && u->show != 2 ? u->bad[i] : u->way_why) ? 0xe0452e : 0xffffff; show(&o, M_MARK, (X[i] + X[i + 1]) / 2, fmaxf(ground_at(s, (X[i] + X[i + 1]) / 2, (Z[i] + Z[i + 1]) / 2), .5f) + .3f, (Z[i] + Z[i + 1]) / 2, atan2f(Z[i + 1] - Z[i], X[i + 1] - X[i]), 1, 1, c, c); }
    { const int own = u->tool == TOOL_BUILD && (u->plan == PLAN_ROAD || u->plan == PLAN_RAIL) && u->drew, r = (int)u->look - desk_road_look(0); const Road *q = own || (u->tool == TOOL_BUILD && u->plan == PLAN_ROAD && u->sending) ? &u->way : u->tool == TOOL_NONE && r >= 0 && r < (int)s->world.play.nroad ? &s->world.play.road[r] : NULL; // both edges of the road you are drawing, or have clicked
      for (int i = 0; q == &u->way && i + 1 < q->n; i++) for (int e = 0; e < 2; e++) { const float t = .25f + .5f * (float)e, x = mixf(q->x[i], q->x[i + 1], t), z = mixf(q->z[i], q->z[i + 1], t); const uint32_t c = u->bad[i] ? 0xb8321c : 0x41474f; show(&o, M_MARK, x, fmaxf(ground_at(s, x, z), .5f) + .1f, z, atan2f(q->z[i + 1] - q->z[i], q->x[i + 1] - q->x[i]) + 1.5708f, 2.65f, 1, c, c); } // the road itself
      for (int i = 0; q && i + 1 < q->n; i++) for (int e = -1; e < 2; e += 2) { const float dx = q->x[i + 1] - q->x[i], dz = q->z[i + 1] - q->z[i], l = hypotf(dx, dz) + 1e-5f, x = (q->x[i] + q->x[i + 1]) / 2 - dz / l * 3.6f * (float)e, z = (q->z[i] + q->z[i + 1]) / 2 + dx / l * 3.6f * (float)e; const uint32_t c = q == &u->way && u->bad[i] ? 0xe0452e : 0xffffff; show(&o, M_MARK, x, fmaxf(ground_at(s, x, z), .5f) + .3f, z, atan2f(dz, dx), 1.55f, 1, c, c); } }
    m->movers = o.at - m->mover_0;
}

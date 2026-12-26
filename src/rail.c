// The train. It stands at one end until there is something worth taking, unloads, loads, and goes back: ore and fish out to your buildings, what they make to the ships.
#include <string.h>
#include "game.h"
#include "noise.h"
#include <math.h>
int rail_customers(const State *s, float x, float z) {
    int n = 0;
    for (int k = 0; k < WORKS; k++) {
        const Works *w = &s->world.play.works[k];
        if (w->on && w->linked && w->size != SCHOOL && hypotf(w->x - x, w->z - z) < RAIL_NEAR) n++;
    }
    return n;
}

int rail_nearest(const State *s, int k) {
    const Works *w = &s->world.play.works[k];
    const Rail *r = &s->world.trade.rail;
    if (!r->on || r->rise || !w->on || w->size == SCHOOL) return -1;
    int best = -1;
    float distance = 1e9f;
    for (int i = 0; i < s->track.n; i++) {
        const float d = hypotf(w->x - s->track.x[i], w->z - s->track.z[i]);
        if (d < distance) best = i, distance = d;
    }
    return best;
}

int rail_serves(const State *s, int k) {
    const Rail *r = &s->world.trade.rail;
    const Works *w = &s->world.play.works[k];
    if (s->world.railway.count) return s->rails.gate[k] >= 0 && w->on && !w->rise && w->size != SCHOOL;
    return r->on && !r->rise && w->on && w->linked && w->size != SCHOOL && !w->rise &&
        (s->world.trade.rail_link[k] || hypotf(w->x - r->x, w->z - r->z) < RAIL_NEAR);
}
int32_t rail_load(const Rail *r, int raw) { int32_t n = 0; for (int k = 0; k < WORKS; k++) n += raw ? r->raw[k] : r->cans[k]; return n; }
static int32_t wanted(const State *s, int32_t give[WORKS]) { // what lies at the port for the buildings at the station, shared out fairly, a few tonnes at a time
    const Play *p = &s->world.play; int32_t ore = deals_mix(s), parts = deals_parts(s), fish = p->raw - play_keeps(s), all = 0, room[WORKS]; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on) { if (p->works[p->lorry[i].works].size == MILL) ore -= p->lorry[i].space; else if (p->works[p->lorry[i].works].size == FORGE) parts -= p->lorry[i].space; else fish -= p->lorry[i].space; }
    for (int k = 0; k < WORKS; k++) give[k] = 0, room[k] = rail_serves(s, k) && !only_sends(p->works[k].size) ? play_room(p, k) : 0;
    for (int more = 1; more && all < WAGONS * WAGON;) { more = 0; for (int k = 0; k < WORKS && all < WAGONS * WAGON; k++) { int32_t *from = p->works[k].size == MILL ? &ore : p->works[k].size == FORGE ? &parts : &fish; if (room[k] - give[k] < 3000 || *from < 3000) continue; give[k] += 3000; *from -= 3000; all += 3000; more = 1; } } return all;
}
static int32_t ready(const State *s) { int32_t n = 0; for (int k = 0; k < WORKS; k++) if (rail_serves(s, k)) n += s->world.play.works[k].cans; return n; } // what waits at the station
static void collect(Rail *r, Play *p, int k, int32_t room) {
    const int32_t kg = p->works[k].cans < room ? p->works[k].cans : room;
    p->works[k].cans -= kg;
    r->cans[k] += kg;
    r->moved += kg;
}

// Each direct link transfers once as the middle of the train passes it.
// Clamp the exchange point for factories beside the buffers at either end.
static void pass_links(State *s, float before, float near, float far) {
    Rail *r = &s->world.trade.rail;
    Play *p = &s->world.play;
    for (int k = 0; k < WORKS; k++) {
        const int i = s->world.trade.rail_link[k] - 1;
        if (i < 0 || !rail_serves(s, k)) continue;
        const float at = clampf(2.f * i - TRAIN_LONG / 2, near + .2f, far - .2f);
        if (before < at && r->at >= at) {
            if (r->raw[k]) s->track.delivered[k] = p->tick;
            p->works[k].raw += r->raw[k];
            p->works[k].coming -= r->raw[k];
            r->raw[k] = 0;
        } else if (before > at && r->at <= at) {
            const int32_t room = WAGONS * WAGON - rail_load(r, 0);
            if (room > 0 && p->works[k].cans) s->track.collected[k] = p->tick;
            collect(r, p, k, room);
        }
    }
}

static void unload(State *s, int k) {
    Play *p = &s->world.play;
    Rail *r = &s->world.trade.rail;
    if (r->cans[k]) { const int32_t kg = r->cans[k]; r->cans[k] = 0; if (p->works[k].size == MILL) deals_steel(s, kg); else if (p->works[k].size == FARM) play_harvest(s, kg); else if (p->works[k].size == KILN) deals_cement(s, kg); else if (p->works[k].size == FORGE) deals_machines(s, kg); else p->cans += kg; }
}
static void load(State *s, int k, int32_t amount) {
    Play *p = &s->world.play;
    Rail *r = &s->world.trade.rail;
    if (amount) { int32_t kg = amount; if (p->works[k].size == MILL) kg = deals_load(s, kg); else if (p->works[k].size == FORGE) kg = deals_fit(s, kg); else p->raw -= kg; r->raw[k] += kg; p->works[k].coming += kg; r->moved += kg; }
}

// The track to a building is gone: what its train had on board is back at the building.
void rail_home(State *s) {
    Rail *r = &s->world.trade.rail;
    for (int k = 0; k < WORKS; k++) {
        Works *w = &s->world.play.works[k];
        if (!w->on || s->rails.gate[k] >= 0) continue;
        w->cans += r->cans[k]; w->raw += r->raw[k]; w->coming -= r->raw[k];
        if (w->coming < 0) w->coming = 0;
        r->cans[k] = r->raw[k] = 0;
        memset(&s->world.railway.train[k], 0, sizeof s->world.railway.train[k]);
    }
}

int rail_cars(const State *s, int k, float more, float d[CARS]) { // the engine is on the side of the factory
    const typeof(s->world.railway.train[0]) *f = &s->world.railway.train[k];
    if (!s->world.railway.count || !rail_serves(s,k)) return 0;
    const float at = fminf(fmaxf(f->at+(f->returning ? -1 : 1)*more*f->speed,0),s->rails.run[k]);
    for (int i = 0; i < CARS; i++) d[i] = at+48-(i ? 9.5f+(i-1)*8.5f : 0);
    return CARS;
}
int rail_spot(const State *s, int k, float d, float *x, float *z) {
    const RailMap *m = &s->rails;
    int a = m->gate[k];
    if (d > m->dist[a]) { // through the gate and into the factory
        const Works *w = &s->world.play.works[k];
        const float dx = w->x-m->x[a], dz = w->z-m->z[a], l = hypotf(dx,dz)+.01f, in = d-m->dist[a];
        *x = m->x[a]+dx*in/l; *z = m->z[a]+dz*in/l;
        return in < l-4;
    }
    while (m->prev[a] >= 0 && m->dist[m->prev[a]] > d) a = m->prev[a];
    const int b = m->prev[a] >= 0 ? m->prev[a] : a;
    const float f = fminf(fmaxf((m->dist[a]-d)/fmaxf(.001f,m->dist[a]-m->dist[b]),0),1);
    *x = m->x[a]+(m->x[b]-m->x[a])*f;
    *z = m->z[a]+(m->z[b]-m->z[a])*f;
    return 1;
}
int rail_inside(const State *s, int k, int other) { // also when it can't stop before it any more
    const typeof(s->world.railway.train[0]) *f = &s->world.railway.train[k];
    const float end = s->rails.share[k][other];
    return end >= 0 && f->at-(f->returning ? f->speed*f->speed/12 : 0) < end+TRAIN_APART;
}

// A train stands at its factory until there is something to fetch or bring. Track that
// two trains share is for one of them at a time: the other waits before the join, and who
// waits longest goes first. Ways only join towards the port and a train always has a free
// way back, so they can't block each other.
static void shuttles(State *s) {
    Railway *net = &s->world.railway;
    Rail *r = &s->world.trade.rail;
    Play *p = &s->world.play;
    int on[WORKS];
    for (int k = 0; k < WORKS; k++) on[k] = rail_serves(s,k);
    for (int k = 0; k < WORKS; k++) if (on[k]) for (int j = 0; j < k; j++) // new track, or an older save: one of them starts at its factory
        if (on[j] && rail_inside(s,k,j) && rail_inside(s,j,k)) {
            net->train[k].at = s->rails.run[k]; net->train[k].speed = 0; net->train[k].returning = 0;
        }
    for (int k = 0; k < WORKS; k++) {
        if (!on[k]) continue;
        typeof(net->train[0]) *f = &net->train[k];
        if (f->wait > 0) { f->wait--; continue; }
        Works *w = &p->works[k];
        const float end = s->rails.run[k];
        if (!f->returning && f->at >= end-.01f) { // at the factory
            f->at = end; f->speed = 0;
            if (p->strike) continue;
            w->raw += r->raw[k]; w->coming -= r->raw[k]; r->raw[k] = 0;
            int32_t give[WORKS];
            wanted(s,give);
            const int32_t load_ = give[k]+w->cans+r->cans[k];
            if (!load_ || (load_ < TRAIN_WORTH && (!give[k] || w->raw) && p->tick % DAY >= 61)) { f->wait = 60; continue; }
            collect(r,p,k,WAGONS*WAGON-r->cans[k]);
            f->returning = 1;
        }
        if (f->returning && f->at <= .01f) { // at the port
            f->at = 0; f->speed = 0;
            if (p->strike) continue;
            unload(s,k);
            int32_t give[WORKS];
            wanted(s,give);
            load(s,k,give[k]);
            f->returning = 0;
            r->trips++;
            f->wait = TICK_HZ;
            continue;
        }
        if (!f->at && !p->strike) { // whatever came to the port in the meantime goes along
            int32_t give[WORKS];
            wanted(s,give);
            load(s,k,give[k]);
        }
        float left = f->returning ? f->at : end-f->at;
        int held = 0;
        if (f->returning) for (int j = 0; j < WORKS; j++) {
            if (!on[j] || j == k || s->rails.share[k][j] < 0 || rail_inside(s,k,j)) continue;
            const int first = net->train[j].returning > f->returning && !net->train[j].speed && !net->train[j].wait;
            if (!rail_inside(s,j,k) && !first) continue;
            const float to = f->at-s->rails.share[k][j]-TRAIN_APART-.5f;
            if (to < left) left = fmaxf(to,0), held = 1;
        }
        f->speed = fminf(fminf(TRAIN_FAST,f->speed+5.f/TICK_HZ),sqrtf(12*left));
        if (held && left < .05f) { f->speed = 0; if (f->returning < 1000000) f->returning++; continue; }
        const float travel = fminf(left,f->speed/TICK_HZ);
        f->at += f->returning ? -travel : travel;
    }
}

void rail_tick(State *s) {
    if (s->world.railway.count) { shuttles(s); return; }
    Play *p = &s->world.play; Rail *r = &s->world.trade.rail; if (!r->on) return; if (r->rise > 0) { if (!--r->rise) play_news(p, NEWS_TRAIN, 0); return; }
    const float near = 2, far = s->track.len - TRAIN_LONG - 2; if (far < near) return;
    if (r->doing == TO_QUAY || r->doing == TO_STATION) { const float left = r->doing == TO_QUAY ? r->at - near : far - r->at, v = fminf(TRAIN_FAST, sqrtf(2 * 3.4f * fmaxf(left, 0))); r->speed += clampf(v - r->speed, -6.f / 120, 3.2f / 120); if (r->speed < .4f) r->speed = .4f; const float before = r->at; r->at += (r->doing == TO_QUAY ? -1 : 1) * fminf(r->speed / 120, fmaxf(left, 0)); pass_links(s, before, near, far); if (left < .1f) { r->speed = 0; r->doing = r->doing == TO_QUAY ? AT_PORTSIDE : AT_STATION; r->wait = 180; r->idle = 0; } return; }
    if (r->wait > 0) { r->wait--; return; } if (p->strike) { r->wait = 60; return; }
    static int32_t give[WORKS];
    if (r->doing == AT_STATION) { for (int k = 0; k < WORKS; k++) if (r->raw[k]) { p->works[k].raw += r->raw[k]; p->works[k].coming -= r->raw[k]; r->raw[k] = 0; } // unload, and see if a trip is worth it
        const int32_t out = ready(s), in = wanted(s, give), least = r->idle > 8 ? 1500 : 8000; if (out < least && in < least) { r->idle++; r->wait = 120; return; }
        int32_t room = WAGONS * WAGON; for (int k = 0; k < WORKS; k++) if (rail_serves(s, k) && !s->world.trade.rail_link[k]) {
            collect(r, p, k, room);
            room -= r->cans[k];
        } r->doing = TO_QUAY; r->wait = 0; r->trips++; return; }
    for (int k = 0; k < WORKS; k++) unload(s, k);
    const int32_t in = wanted(s, give), least = r->idle > 8 ? 1500 : 8000; if (in < least && ready(s) < least) { r->idle++; r->wait = 120; return; }
    for (int k = 0; k < WORKS; k++) load(s, k, give[k]); r->doing = TO_STATION;
}

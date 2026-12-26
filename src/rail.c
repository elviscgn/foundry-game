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
static int32_t wanted(const State *s, int32_t give[WORKS]) { // what lies at the port for the buildings at the station, a few tonnes at a time, and always to the one that would run dry first
    const Play *p = &s->world.play; int32_t ore = deals_mix(s), parts[2] = {deals_parts(s, FORGE), deals_parts(s, SHELLS)}, fish = p->raw, all = 0, room[WORKS]; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on) { if (p->works[p->lorry[i].works].size == MILL) ore -= p->lorry[i].space; else if (is_shop(p->works[p->lorry[i].works].size)) parts[p->works[p->lorry[i].works].size == SHELLS] -= p->lorry[i].space; else fish -= p->lorry[i].space; }
    for (int k = 0; k < WORKS; k++) give[k] = 0, room[k] = rail_serves(s, k) && !only_sends(p->works[k].size) ? play_room(p, k) : 0;
    int32_t *const from[4] = {&fish, &ore, &parts[0], &parts[1]}; int kind[WORKS]; float eats[WORKS]; for (int k = 0; k < WORKS; k++) { const int z = p->works[k].size; kind[k] = z == MILL ? 1 : z == FORGE ? 2 : z == SHELLS ? 3 : 0; eats[k] = room[k] ? fmaxf(flow_full(s, k), 1) : 1; }
    for (int more = 1; more && all < WAGONS * WAGON;) { more = 0; for (int j = 0; j < 4 && all < WAGONS * WAGON; j++) { if (*from[j] < 3000) continue; int at = -1; float least = 0; for (int k = 0; k < WORKS; k++) if (room[k] - give[k] >= 3000 && kind[k] == j) { const float lasts = (float)(p->works[k].raw + p->works[k].coming + give[k]) / eats[k]; if (at < 0 || lasts < least) at = k, least = lasts; } if (at < 0) continue; give[at] += 3000; *from[j] -= 3000; all += 3000; more = 1; } } return all;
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
    if (r->cans[k]) { const int32_t kg = r->cans[k]; r->cans[k] = 0; if (p->works[k].size == MILL) deals_steel(s, kg); else if (p->works[k].size == FARM) play_harvest(s, kg); else if (p->works[k].size == KILN) deals_cement(s, kg); else if (is_shop(p->works[k].size)) deals_shop(s, p->works[k].size, kg); else p->cans += kg; }
}
static void load(State *s, int k, int32_t amount) {
    Play *p = &s->world.play;
    Rail *r = &s->world.trade.rail;
    if (s->world.railway.count && amount > WAGONS*WAGON-r->raw[k]) amount = WAGONS*WAGON-r->raw[k]; // what is on board already takes room too
    if (amount > 0) { int32_t kg = amount; if (p->works[k].size == MILL) kg = deals_load(s, kg); else if (is_shop(p->works[k].size)) kg = deals_fit(s, p->works[k].size, kg); else p->raw -= kg; r->raw[k] += kg; p->works[k].coming += kg; r->moved += kg; }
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
    const float at = fminf(fmaxf(f->at+(f->returning ? -1 : 1)*more*f->speed,SHED_END),s->rails.run[k]);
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
static float ease(float t) { t = clampf(t,0,1); return t*t*(3-2*t); }
int rail_lane(const State *s, int k, float d, int out, float *x, float *z) {
    const RailMap *m = &s->rails;
    const int seen = rail_spot(s,k,d,x,z) && d > SHED_IN-4;
    const float wide = m->two[k] > 0 ? RAIL_LANE*ease((m->two[k]+m->fade[k]-d)/m->fade[k]) : 0;
    if (wide <= 0) return seen;
    float x0,z0,x1,z1;
    rail_spot(s,k,fmaxf(d-4,0),&x0,&z0); rail_spot(s,k,d+4,&x1,&z1);
    const float dx = x1-x0, dz = z1-z0, l = hypotf(dx,dz)+.001f;
    const float side = wide*(out ? 1 : -1);
    *x -= dz/l*side; *z += dx/l*side;
    return seen;
}
static int same_rails(const RailMap *m, int k, int j) { return m->both[k][j] >= 0 && m->share[k][j]-m->both[k][j] < 60; }
static int inside(const State *s, int k, int j) { return s->world.railway.train[k].at < s->rails.share[k][j]+TRAIN_APART; }

static float reach(float far, float v) { // seconds until a train is so far on, when nothing holds it back
    if (far <= 0) return 0;
    const float up = (TRAIN_FAST*TRAIN_FAST-v*v)/10;
    return far < up ? (sqrtf(v*v+10*far)-v)/5 : (TRAIN_FAST-v)/5+(far-up)/TRAIN_FAST;
}
static int clash(const State *s, int k, int j, float spare) { // would the one that leaves the quay (k) and the one that comes (j) be on their join together? spare: seconds between them. One that starts asks for more than one that drives, so what it decided stays right
    const typeof(s->world.railway.train[0]) *a = &s->world.railway.train[k], *b = &s->world.railway.train[j];
    const float x = s->rails.share[k][j], y = s->rails.share[j][k];
    return reach(x-JOIN_0-TRAIN_LONG-a->at,a->speed) < reach(b->at-y+JOIN_0+TRAIN_LONG,b->speed)+spare && reach(b->at-y-JOIN_1,b->speed) < reach(x+TRAIN_APART+1-a->at,a->speed)+spare;
}
// Trains flow. Shared track has a lane for each direction, so trains that meet pass side by
// side, and one that goes the same way as another follows it with a gap. In the shed at the quay
// there is room for all. Only where a way crosses the lane of the others does one let another
// past, before the join and never on it. If that join is near the quay it does so in the shed.
static float way_back(const State *s, const int *on, int k) { // how near to the port it can go now
    const Railway *net = &s->world.railway; const RailMap *m = &s->rails;
    const typeof(net->train[0]) *f = &net->train[k];
    float to = SHED_END;
    for (int j = 0; j < WORKS; j++) {
        if (!on[j] || j == k || m->share[k][j] < 0) continue;
        const typeof(net->train[0]) *o = &net->train[j];
        const float join = m->share[k][j]+TRAIN_APART+.5f;
        if (!same_rails(m,k,j)) { if (o->at > SHED_END+.1f && inside(s,j,k) && !inside(s,k,j) && f->returning < PATIENCE) to = fmaxf(to,join); continue; }
        if (o->returning && o->at > -40 && (o->at < f->at || (o->at == f->at && j < k))) to = fmaxf(to,fminf(o->at+TRAIN_LONG+TRAIN_GAP,join));
        if (m->side[k][j] <= 0 || f->returning >= PATIENCE) continue;
        const float at = m->share[k][j], hold = fminf(at+JOIN_1,m->run[k]-1);
        if (f->at < hold || f->at-f->speed*f->speed/12 < hold-.6f) { if (f->at < hold-.5f || f->speed > 1) continue; } // on its way over it already. A bit more than it drives in one tick at full speed, or it would never brake
        const int yields = o->at <= SHED_END+.1f && at-JOIN_0-TRAIN_LONG-1 < SHED_IN; // it stays in the shed until nobody comes
        if (!o->returning && !yields && o->at < at+JOIN_1 && o->at < m->run[j]-.1f && clash(s,j,k,.5f)) to = fmaxf(to,hold);
    }
    if (s->cut[k] >= 0 && f->at > s->cut[k]) to = fmaxf(to,s->cut[k]+2); // a bomb broke the track: it stops in front of the hole
    return to;
}
static float way_out(const State *s, const int *on, int k) { // how far it can go now
    const Railway *net = &s->world.railway; const RailMap *m = &s->rails;
    const float at = net->train[k].at;
    float to = m->run[k];
    for (int j = 0; j < WORKS; j++) {
        if (!on[j] || j == k || !same_rails(m,k,j)) continue;
        const typeof(net->train[0]) *o = &net->train[j];
        const float join = m->share[k][j], stop = join-JOIN_0-TRAIN_LONG-1;
        if (!o->returning && inside(s,j,k) && (o->at > at || (o->at == at && j < k))) to = fminf(to,o->at-TRAIN_LONG-TRAIN_GAP);
        if (!o->returning || m->side[k][j] >= 0 || o->at < join-JOIN_0-TRAIN_LONG) continue;
        if (at <= SHED_END+.1f) { if (clash(s,k,j,2)) to = fminf(to,SHED_END); } // it leaves the shed when its way is free to the end
        else if (stop > SHED_IN && o->at < m->share[j][k]+JOIN_1-1+(o->speed > 1 ? o->speed*o->speed/12 : 0) && at-.5f < stop-net->train[k].speed*net->train[k].speed/12) to = fminf(to,stop); // it could not brake any more
    }
    if (s->cut[k] >= 0 && at+TRAIN_LONG < s->cut[k]) to = fminf(to,s->cut[k]-TRAIN_LONG-2);
    return fmaxf(to,at);
}
static int joins_behind(const State *s, const int *on, int k) { // one comes past its gate that could not brake for it
    const Railway *net = &s->world.railway;
    for (int j = 0; j < WORKS; j++) if (on[j] && j != k && same_rails(&s->rails,k,j)) {
        const typeof(net->train[0]) *o = &net->train[j];
        if (!o->returning && o->at > SHED_END+.1f && o->at < s->rails.run[j]-.1f && s->rails.side[k][j] > 0 && clash(s,j,k,2)) return 1; // better to load a little longer than to stand on the way
        if (o->returning && o->speed > 1 && o->at >= net->train[k].at-2 && o->at < net->train[k].at+90) return 1;
    }
    return 0;
}
// New track, or an older save: of two trains in the same place one starts at its factory.
void rail_apart(State *s) {
    Railway *net = &s->world.railway;
    for (int k = 0; k < WORKS; k++) for (int j = 0; j < k; j++) {
        if (!rail_serves(s,k) || !rail_serves(s,j) || !same_rails(&s->rails,k,j) || !inside(s,k,j) || !inside(s,j,k)) continue;
        typeof(net->train[0]) *a = &net->train[k], *b = &net->train[j];
        if (fabsf(a->at-b->at) > TRAIN_LONG-2 || !a->returning != !b->returning || (a->at < -40 && b->at < -40)) continue;
        a->at = s->rails.run[k]; a->speed = 0; a->returning = 0;
    }
}

// Where broken track lies on the way of each train.
void rail_cuts(State *s) {
    const Raid *r = &s->world.raid; const RailMap *m = &s->rails; const int broken = r->hurt[PLACE_TRACK] > 0;
    for (int k = 0; k < WORKS; k++) {
        s->cut[k] = -1; float best = 4.5f*4.5f; if (!broken || !s->world.railway.count) continue;
        for (int a = m->gate[k]; a >= 0; a = m->prev[a]) { const float dx = m->x[a]-r->x, dz = m->z[a]-r->z, d = dx*dx+dz*dz; if (d < best) best = d, s->cut[k] = m->dist[a]; }
    }
}

// A train stands at its factory until there is something to fetch or bring.
static void shuttles(State *s) {
    Railway *net = &s->world.railway;
    Rail *r = &s->world.trade.rail;
    Play *p = &s->world.play;
    int on[WORKS];
    for (int k = 0; k < WORKS; k++) on[k] = rail_serves(s,k);
    for (int k = 0; k < WORKS; k++) {
        if (!on[k]) continue;
        typeof(net->train[0]) *f = &net->train[k];
        if (!f->at && !f->speed) f->at = SHED_END; // a new train begins in the shed, so its first trip is not empty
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
            if (joins_behind(s,on,k) || way_back(s,on,k) > end-20) { // nobody waits for one that can't leave yet
                f->wait = 30; continue; }
            collect(r,p,k,WAGONS*WAGON-r->cans[k]);
            f->returning = 1;
        }
        if (f->returning && f->at <= SHED_END+.01f) { // at the port
            f->at = SHED_END; f->speed = 0;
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
        if (f->at == SHED_END && !p->strike) { // whatever came to the port in the meantime goes along
            int32_t give[WORKS];
            wanted(s,give);
            load(s,k,give[k]);
        }
        const float left = fmaxf(f->returning ? f->at-way_back(s,on,k) : way_out(s,on,k)-f->at,0);
        const float soft = f->speed-12.f/TICK_HZ; // it never stops dead, also when something new is in its way
        f->speed = fminf(fminf(TRAIN_FAST,f->speed+5.f/TICK_HZ),sqrtf(12*left));
        float travel = fminf(left,f->speed/TICK_HZ);
        if (f->speed < soft) f->speed = soft, travel = fminf(soft/TICK_HZ,f->returning ? f->at-SHED_END : end-f->at);
        else if (left < .005f) { f->speed = 0; if (f->returning && f->returning < 1000000) f->returning++; continue; }
        f->at += f->returning ? -travel : travel;
    }
}

void rail_tick(State *s) {
    if (s->world.railway.count) { shuttles(s); return; }
    Play *p = &s->world.play; Rail *r = &s->world.trade.rail; if (!r->on) return; if (r->rise > 0) { if (!--r->rise) play_news(p, NEWS_TRAIN, 0); return; }
    const float near = 2, far = s->track.len - TRAIN_LONG - 2; if (far < near) return;
    if (r->doing == TO_QUAY || r->doing == TO_STATION) { const float left = r->doing == TO_QUAY ? r->at - near : far - r->at, v = fminf(TRAIN_FAST, sqrtf(2 * 3.4f * fmaxf(left, 0))); r->speed += clampf(v - r->speed, -6.f / 120, 3.2f / 120); if (r->speed < .4f) r->speed = .4f; const float before = r->at; r->at += (r->doing == TO_QUAY ? -1 : 1) * fminf(r->speed / 120, fmaxf(left, 0)); pass_links(s, before, near, far); if (left < .1f) { r->speed = 0; r->doing = r->doing == TO_QUAY ? AT_PORTSIDE : AT_STATION; r->wait = 180; r->idle = 0; } return; }
    if (r->wait > 0) { r->wait--; return; } if (p->strike || s->world.raid.hurt[PLACE_TRACK] > 0) { r->wait = 60; return; }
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

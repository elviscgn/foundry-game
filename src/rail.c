// The train. It stands at one end until there is something worth taking, unloads, loads, and goes back: ore and fish out to your buildings, what they make to the ships.
#include "game.h"
#include "noise.h"
#include <math.h>
int rail_serves(const State *s, int k) { const Rail *r = &s->world.trade.rail; const Works *w = &s->world.play.works[k]; return r->on && !r->rise && w->on && w->linked && w->size != SCHOOL && !w->rise && hypotf(w->x - r->x, w->z - r->z) < RAIL_NEAR; }
int32_t rail_load(const Rail *r, int raw) { int32_t n = 0; for (int k = 0; k < WORKS; k++) n += raw ? r->raw[k] : r->cans[k]; return n; }
static int32_t wanted(const State *s, int32_t give[WORKS]) { // what lies at the port for the buildings at the station, shared out fairly, a few tonnes at a time
    const Play *p = &s->world.play; int32_t ore = deals_mix(s), parts = deals_parts(s), fish = p->raw - play_keeps(s), all = 0, room[WORKS]; for (int i = 0; i < LORRIES; i++) if (p->lorry[i].on) { if (p->works[p->lorry[i].works].size == MILL) ore -= p->lorry[i].space; else if (p->works[p->lorry[i].works].size == FORGE) parts -= p->lorry[i].space; else fish -= p->lorry[i].space; }
    for (int k = 0; k < WORKS; k++) give[k] = 0, room[k] = rail_serves(s, k) && !only_sends(p->works[k].size) ? play_room(&p->works[k]) : 0;
    for (int more = 1; more && all < WAGONS * WAGON;) { more = 0; for (int k = 0; k < WORKS && all < WAGONS * WAGON; k++) { int32_t *from = p->works[k].size == MILL ? &ore : p->works[k].size == FORGE ? &parts : &fish; if (room[k] - give[k] < 3000 || *from < 3000) continue; give[k] += 3000; *from -= 3000; all += 3000; more = 1; } } return all;
}
static int32_t ready(const State *s) { int32_t n = 0; for (int k = 0; k < WORKS; k++) if (rail_serves(s, k)) n += s->world.play.works[k].cans; return n; } // what waits at the station
void rail_tick(State *s) {
    Play *p = &s->world.play; Rail *r = &s->world.trade.rail; if (!r->on) return; if (r->rise > 0) { if (!--r->rise) play_news(p, NEWS_TRAIN, 0); return; }
    const float near = 2, far = s->track.len - TRAIN_LONG - 2; if (far < near) return;
    if (r->doing == TO_QUAY || r->doing == TO_STATION) { const float left = r->doing == TO_QUAY ? r->at - near : far - r->at, v = fminf(TRAIN_FAST, sqrtf(2 * 3.4f * fmaxf(left, 0))); r->speed += clampf(v - r->speed, -6.f / 120, 3.2f / 120); if (r->speed < .4f) r->speed = .4f; r->at += (r->doing == TO_QUAY ? -1 : 1) * fminf(r->speed / 120, fmaxf(left, 0)); if (left < .1f) { r->speed = 0; r->doing = r->doing == TO_QUAY ? AT_PORTSIDE : AT_STATION; r->wait = 180; r->idle = 0; } return; }
    if (r->wait > 0) { r->wait--; return; } if (p->strike) { r->wait = 60; return; }
    static int32_t give[WORKS];
    if (r->doing == AT_STATION) { for (int k = 0; k < WORKS; k++) if (r->raw[k]) { p->works[k].raw += r->raw[k]; p->works[k].coming -= r->raw[k]; r->raw[k] = 0; } // unload, and see if a trip is worth it
        const int32_t out = ready(s), in = wanted(s, give), least = r->idle > 8 ? 1500 : 8000; if (out < least && in < least) { r->idle++; r->wait = 120; return; }
        int32_t room = WAGONS * WAGON; for (int k = 0; k < WORKS; k++) if (rail_serves(s, k)) { const int32_t kg = p->works[k].cans < room ? p->works[k].cans : room; p->works[k].cans -= kg; r->cans[k] += kg; room -= kg; r->moved += kg; } r->doing = TO_QUAY; r->wait = 0; r->trips++; return; }
    for (int k = 0; k < WORKS; k++) if (r->cans[k]) { const int32_t kg = r->cans[k]; r->cans[k] = 0; if (p->works[k].size == MILL) deals_steel(s, kg); else if (p->works[k].size == FARM) play_harvest(s, kg); else if (p->works[k].size == KILN) deals_cement(s, kg); else if (p->works[k].size == FORGE) deals_machines(s, kg); else p->cans += kg; }
    const int32_t in = wanted(s, give), least = r->idle > 8 ? 1500 : 8000; if (in < least && ready(s) < least) { r->idle++; r->wait = 120; return; }
    for (int k = 0; k < WORKS; k++) if (give[k]) { int32_t kg = give[k]; if (p->works[k].size == MILL) kg = deals_load(s, kg); else if (p->works[k].size == FORGE) kg = deals_fit(s, kg); else p->raw -= kg; r->raw[k] += kg; p->works[k].coming += kg; r->moved += kg; } r->doing = TO_STATION;
}

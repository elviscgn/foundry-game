// A pretend player: looks at the country the way you would and gives one order at a time. Used by the tests and for pictures of a game under way.
#include "game.h"
#include <math.h>
Order pilot(Pilot *a, const State *s) {
    if (!a->spots) a->spots = lay_spots(s, a->spot, a->road);
    const Play *p = &s->world.play; const Order none = {0}; if (p->tick < a->next) return none; a->next = p->tick + (uint32_t)a->lazy * 120; const int64_t c = p->cash; int boats = 0, works = 0, store = play_store(p), big = 0, small = -1;
    for (int k = 0; k < BOATS; k++) boats += p->boat[k].on;
    for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size != STORE) works++, big |= p->works[k].size == BIG, small = small < 0 && p->works[k].size == SMALL && !p->works[k].rise ? k : small;
    if (p->boat[0].on && p->boat[0].doing == IDLE) return (Order){.what = DO_SEND};
    for (int k = 0; k < WORKS; k++) if (p->works[k].on && !p->works[k].linked && c > 700000) { const Yard *y = &s->town.port; return (Order){.what = DO_ROAD, .who = (uint32_t)k, .x = y->x - y->ox * 53 - y->ax * 8, .z = y->z - y->oz * 53 - y->az * 8}; }
    if (store < 0 && p->eaten && c > COST_STORE + 400000) return (Order){.what = DO_STORE, .x = a->spot[0].x, .z = a->spot[0].z};
    if (!works && store >= 0 && c > COST_CANNERY + 400000) { Pt q[8]; float r[8]; const int n = lay_spots(s, q, r); if (n) return (Order){.what = DO_CANNERY, .x = q[0].x, .z = q[0].z}; }
    int starving = 0, crowded = 0; for (int k = 0; k < WORKS; k++) if (p->works[k].on && p->works[k].size != STORE && !p->works[k].rise) { starving += p->works[k].raw < 1000; crowded += play_room(&p->works[k]) < 5000; }
    if (works && boats < BOATS && starving && p->raw < 7000 && c > COST_BOAT + 400000) return (Order){.what = DO_BOAT};
    if (works && p->raw > 12000 && crowded && c > COST_BIGGER + 1500000) if (small >= 0) return (Order){.what = DO_BIGGER, .who = (uint32_t)small};
    if (works && !p->ship.crane && big && c > COST_CRANE + 1500000) return (Order){.what = DO_CRANE};
    return none;
}

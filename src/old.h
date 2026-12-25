// The shape of the country in saves up to version 10, when there was room for six buildings. Only here to open those saves: never change it.
#pragma once
#include "game.h"
typedef struct {
    uint32_t made, tick, speed; int64_t cash, pocket, abroad; int32_t raw, cans, wheat; double fish_price, bread_price, can_price; float hunger; uint8_t strike, unused[3]; int32_t storm, boom; float boom_by; uint32_t news, news_n; float makes; int64_t news_what; uint32_t news_at;
    Boat boat[6]; Shoal shoal[4]; Works works[6]; Lorry lorry[24]; Ship ship; uint32_t nroad, nlaid; uint8_t laid[30];
    int64_t counted[10], today[2], day[2]; Road road[24];
} OldPlay;
typedef struct { uint32_t made, own; Plant plant[10]; Wire wire[24]; float fuel; int32_t burnt; } OldPower;
typedef struct { OldPlay play; Abroad earth; Food food; Trade trade; uint64_t end; } Old;
_Static_assert(offsetof(State, world.play) % 8 == 0 && offsetof(State, world.play) + offsetof(Old, end) == 929104, "saves up to version 10 no longer open"); // the size of a version 10 save

static inline void old_open(State *s, const Old *o) { // everything after the land. What the save didn't have yet is zero
    Play *p = &s->world.play; const OldPlay *q = &o->play; memset(p, 0, sizeof *p);
    memcpy(p, q, offsetof(OldPlay, works)); memcpy(p->works, q->works, sizeof q->works); memcpy(p->lorry, q->lorry, sizeof q->lorry); p->ship = q->ship; p->nroad = q->nroad; p->nlaid = q->nlaid; memcpy(p->laid, q->laid, sizeof q->laid);
    memcpy(&p->landed, q->counted, sizeof q->counted + sizeof q->today + sizeof q->day); memcpy(p->road, q->road, sizeof q->road);
    for (int i = 0; i < 24; i++) if (p->road[i].works >= 6) p->road[i].works = WORKS; // a road that belongs to no building
    s->world.earth = o->earth; s->world.food = o->food; s->world.trade = o->trade;
    OldPower w; memcpy(&w, &o->trade.power, sizeof w); Power *n = &s->world.trade.power; memset(n, 0, 4096); n->made = w.made; n->own = w.own; memcpy(n->plant, w.plant, sizeof w.plant); memcpy(n->wire, w.wire, sizeof w.wire); n->fuel = w.fuel; n->burnt = w.burnt;
    for (int i = 0; i < 24; i++) { Wire *l = &n->wire[i]; if (l->a >= 6) l->a += WORKS - 6; if (l->b >= 6) l->b += WORKS - 6; } // lines count the buildings first, then the plants
}
static inline void old_write(Old *o, const State *s) { // the other way round, for the tests: a country with no more in it than fitted then
    const Play *p = &s->world.play; OldPlay *q = &o->play; memset(o, 0, sizeof *o);
    memcpy(q, p, offsetof(OldPlay, works)); memcpy(q->works, p->works, sizeof q->works); memcpy(q->lorry, p->lorry, sizeof q->lorry); q->ship = p->ship; q->nroad = p->nroad; q->nlaid = p->nlaid; memcpy(q->laid, p->laid, sizeof q->laid);
    memcpy(q->counted, &p->landed, sizeof q->counted + sizeof q->today + sizeof q->day); memcpy(q->road, p->road, sizeof q->road); for (int i = 0; i < 24; i++) if (q->road[i].works == WORKS) q->road[i].works = 6;
    o->earth = s->world.earth; o->food = s->world.food; o->trade = s->world.trade; const Power *n = &s->world.trade.power; OldPower w = {.made = n->made, .own = n->own, .fuel = n->fuel, .burnt = n->burnt}; memcpy(w.plant, n->plant, sizeof w.plant); memcpy(w.wire, n->wire, sizeof w.wire);
    for (int i = 0; i < 24; i++) { Wire *l = &w.wire[i]; if (l->a >= WORKS) l->a -= WORKS - 6; if (l->b >= WORKS) l->b -= WORKS - 6; } memset(&o->trade.power, 0, 4096); memcpy(&o->trade.power, &w, sizeof w);
}
static inline size_t old_size(uint32_t version) { const size_t at = offsetof(State, world.play); return at + (version == 7 ? offsetof(Old, earth) : version == 8 ? offsetof(Old, food) : version == 9 ? offsetof(Old, trade) : offsetof(Old, end)); }

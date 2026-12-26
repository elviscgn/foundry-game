// Bombers over your island, the guns that shoot at them, and the people who mend what they hit. The planes are part of a war: see war.c.
// You know a day before where they fly to. Every anti-air gun stops one of them, wherever it is. Nothing here is quicker than an hour, so everything happens on the hour.
#include "game.h"
#include "noise.h"
#include <math.h>
#include <string.h>

static uint32_t roll(Raid *r, uint32_t n) { r->dice = r->dice * 1664525u + 1013904223u; return (r->dice >> 8) % n; }
static void tell(State *s, int what, int64_t how) { play_news(&s->world.play, what, how); }

// ---- places ----
static int track(const State *s) { for (int k = 0; k < WORKS; k++) if (rail_serves(s, k)) return 1; return 0; } // is there a train that drives
int raid_place(const State *s, int k, float *x, float *z) { // where it is. 0: there is nothing
    *x = *z = 0; if (k < 0 || k >= HURTS) return 0; if (k < PLACE_PORT) return power_end(s, k, x, z);
    if (k == PLACE_PORT) { quay_at(s, 0, 30, x, z); return s->town.port.half > 0; }
    *x = s->world.raid.x; *z = s->world.raid.z; return track(s) && (*x || *z);
}
static float matters(const State *s, int k) { // how much it hurts when it stands still
    static const float WORTH[BASE + 1] = {[SMALL] = 1, [BIG] = 2.5f, [MILL] = 4, [FARM] = 1.5f, [KILN] = 2, [FORGE] = 5, [SHELLS] = 5, [BASE] = 3}; const Play *p = &s->world.play; float x, z;
    if (k == PLACE_TRACK) return track(s) ? 3 : 0; if (!raid_place(s, k, &x, &z)) return 0; if (k == PLACE_PORT) return 4;
    if (k >= WORKS) return s->world.trade.power.plant[k - WORKS].rise ? 0 : 3; return p->works[k].rise ? 0 : WORTH[p->works[k].size];
}
static int lost(const State *s, int k) { float x, z; return raid_place(s, k, &x, &z) && war_taken(s, x, z); } // the enemy holds the land it stands on
int raid_target(const State *s, int k) { const Raid *r = &s->world.raid; return r->at && !r->turned && (int)r->target == k && s->world.play.tick < r->at; } // do they fly there now
int raid_guns(const State *s) { return (int)floorf(s->world.raid.guns + .01f); } // how many can shoot. Each stops one bomber, wherever it flies

static int near_camp(const State *s, float x, float z) { for (int i = 0; i < SQUADS; i++) if (hyp(s->camp[i].x - x, s->camp[i].z - z) < 6) return 1; return 0; }
void raid_ready(State *s) { // the guns stand round your base, and reach the whole country from there. Without a base one stands beside the port, then one beside each building, and round again
    if (raid_guns(s) <= 0) return; int n = 0; const int b = play_first(&s->world.play, BASE); if (b >= 0) { const Works *w = &s->world.play.works[b]; for (float far = 32; far < 120 && n < STANDS; far += 9) for (int i = 0; i < 16 && n < STANDS; i++) { const float a = .3927f * (float)i + w->turn + .19f, x = w->x + cosf(a) * far, z = w->z + sinf(a) * far; if (!near_camp(s, x, z) && war_room(s, x, z, s->stand, n, 13)) s->stand[n++] = (Pt){x, z}; } }
    for (int turn = 0; turn < STANDS && n < STANDS; turn++) for (int q = 0; q <= PLACE_PORT && n < STANDS; q++) { const int k = q ? q - 1 : PLACE_PORT; float X, Z; if (!raid_place(s, k, &X, &Z)) continue; int found = 0;
        for (float far = k == PLACE_PORT ? 40 : k < WORKS ? 31 : 22; far < 90 && !found; far += 7) for (int i = 0; i < 12 && !found; i++) { const float a = 2.618f * (float)i + far + (float)k, x = X + cosf(a) * far, z = Z + sinf(a) * far; if (war_room(s, x, z, s->stand, n, 11)) s->stand[n++] = (Pt){x, z}, found = 1; } }
    while (n < STANDS) s->stand[n] = n ? s->stand[n - 1] : (Pt){s->town.port.x, s->town.port.z}, n++;
}

// ---- mending ----
static void parts(const State *s, int k, int32_t need[WAR_PARTS]) { // machines, steel and cement for one hour of work: more for what was dear to build
    const int big = k < PLACE_PORT ? play_level(s, k) : 1, plant = k >= WORKS && k < PLACE_PORT; const float by = (k == PLACE_TRACK ? 1 : k == PLACE_PORT ? 3 : plant ? 1 : matters(s, k)) * (1 + LEVEL_MORE * (float)(big - 1));
    need[0] = (int32_t)(by * (plant || k == PLACE_PORT ? 40 : k == PLACE_TRACK ? 0 : 20)); need[1] = (int32_t)(by * (k == PLACE_TRACK ? 700 : 150)); need[2] = (int32_t)(by * (k == PLACE_TRACK ? 200 : 500)); need[3] = 0;
}
int64_t raid_bill(const State *s, int k) { int32_t need[WAR_PARTS]; parts(s, k, need); const int n = (int)ceilf(s->world.raid.hurt[k]); for (int i = 0; i < WAR_PARTS; i++) need[i] *= n; return war_parts(s, need); } // cents, until it runs again
int raid_mends(const State *s) { // what they work on now: what you want first, or else what matters most. -1: nothing
    const Raid *r = &s->world.raid; if (r->first && r->first <= HURTS && r->hurt[r->first - 1] > 0 && !lost(s, (int)r->first - 1)) return (int)r->first - 1;
    int at = -1; float most = -1; for (int k = 0; k < HURTS; k++) if (r->hurt[k] > 0 && !lost(s, k)) { const float v = matters(s, k); if (v > most) most = v, at = k; } return at;
}
float raid_wait(const State *s, int k) { // hours until it runs again: one thing after the other
    const Raid *r = &s->world.raid; float h = r->hurt[k]; if (h <= 0 || r->first == (uint32_t)k + 1) return h; const float v = matters(s, k);
    for (int j = 0; j < HURTS; j++) if (j != k && r->hurt[j] > 0 && !lost(s, j)) { const float w = matters(s, j); if (r->first == (uint32_t)j + 1 || w > v || (w == v && j < k)) h += r->hurt[j]; } return h;
}
static void mend(State *s) {
    Raid *r = &s->world.raid; const int k = raid_mends(s); if (k < 0) return; int32_t need[WAR_PARTS]; parts(s, k, need); const int64_t c = war_parts(s, need); const int can = c <= s->world.play.cash && !s->world.play.strike;
    if (can) war_take(s, need, c); r->hurt[k] -= can ? 1 : .5f; /* without money they clear it by hand and use what is lying around */ if (r->hurt[k] > 0) return;
    r->hurt[k] = 0; if (r->first == (uint32_t)k + 1) r->first = 0; if (k == PLACE_TRACK) rail_cuts(s); tell(s, NEWS_MENDED, k);
}

// ---- the planes ----
static int somewhere(State *s) { // a place on the track, well away from both ends
    Raid *r = &s->world.raid; if (!s->world.railway.count) { const Track *t = &s->track; if (t->n < 60) return 0; const int i = 30 + (int)roll(r, (uint32_t)(t->n - 59)); r->x = t->x[i]; r->z = t->z[i]; return 1; }
    int k = -1, n = 0; for (int i = 0; i < WORKS; i++) if (rail_serves(s, i) && s->rails.dist[s->rails.gate[i]] > 150 && roll(r, (uint32_t)++n) == 0) k = i; if (k < 0) return 0;
    const float far = s->rails.dist[s->rails.gate[k]]; return rail_spot(s, k, 105 + (far - 140) * (float)roll(r, 1000) / 1000, &r->x, &r->z);
}
static void choose(State *s) { // they go for something that still works and that you would miss
    Raid *r = &s->world.raid; Play *p = &s->world.play; float v[HURTS], sum = 0; for (int k = 0; k < HURTS; k++) { v[k] = r->hurt[k] > 0 || lost(s, k) ? 0 : matters(s, k); if (r->raids && k == (int)r->target) v[k] *= .3f; sum += v[k]; }
    r->next = p->tick + (30 + roll(r, 24)) * HOUR; if (sum <= 0) return; float at = sum * (float)roll(r, 10000) / 10000; int k = -1; for (int i = 0; i < HURTS; i++) { if (v[i] <= 0) continue; k = i; if ((at -= v[i]) < 0) break; }
    if (k == PLACE_TRACK && !somewhere(s)) k = PLACE_PORT; if (r->hurt[k] > 0) return;
    r->target = (uint32_t)k; r->at = p->tick + RAID_WARN; r->next += RAID_WARN; r->planes = r->left; r->early = r->down = 0; r->turned = 0; if (!r->raids++ && p->speed > 1) p->speed = 1; tell(s, NEWS_RAID, k);
}
static void shoot(State *s) { Raid *r = &s->world.raid; const uint32_t guns = (uint32_t)raid_guns(s); r->down = r->early = guns < r->planes ? guns : r->planes; } // before they drop anything
static void bombs(State *s) {
    Raid *r = &s->world.raid; const int k = (int)r->target; const float n = (float)(r->planes - r->early); float x, z; r->left -= r->down; r->shot += r->down;
    if (n > 0 && raid_place(s, k, &x, &z)) { r->hurt[k] = fminf(n * BOMB_HOURS, BOMB_MOST); r->hits++; if (k == PLACE_TRACK) rail_cuts(s); tell(s, NEWS_BOMBED, k + 100 * (int64_t)r->down); } else tell(s, NEWS_MISSED, k + 100 * (int64_t)r->down);
}
void raid_hour(State *s) {
    Raid *r = &s->world.raid; const Siege *w = &s->world.siege; const Play *p = &s->world.play; if (!r->dice) r->dice = 0xb0b5 ^ p->tick;
    const float guns = fminf(r->new_guns, fmaxf(r->new_guns / 8, .25f)); r->guns += guns; r->new_guns -= guns; raid_ready(s); mend(s);
    const int war = w->stage && w->stage != WAR_LEAVES; if (war && !r->on) { r->on = 1; r->raids = r->shot = r->hits = 0; r->next = 0; r->came = r->left = (uint32_t)clampf(2 + w->came[0] / 1000, 2, PLANES); }
    if (!war && r->on) { r->on = 0; if (r->at && p->tick + RAID_SHOOTS < r->at) r->turned = p->tick; } // peace: whoever is on the way turns round
    if (r->at) { if (r->turned) { if (p->tick - r->turned > RAID_WARN) r->at = r->turned = 0; } else if (p->tick + RAID_SHOOTS == r->at) shoot(s); else if (p->tick == r->at) bombs(s); else if (p->tick >= r->at + RAID_STAYS) { r->at = 0; if (!r->left) tell(s, NEWS_LAST_PLANE, r->came); } return; }
    if ((w->stage != WAR_WAITS && w->stage != WAR_FIGHT) || !r->left) return; if (!r->next) r->next = p->tick + 12 * HOUR; else if (p->tick >= r->next) choose(s);
}
int raid_obey(State *s, const Order *o) { // 1: it was for the guns or for those who mend
    Raid *r = &s->world.raid;
    if (o->what == DO_AIR) { const int n = (int)clampf(o->x, 0, 200); const int64_t c = war_air_cost(s, n); if (n <= 0 || !play_afford(&s->world.play, c)) return 1; war_take(s, (int32_t[WAR_PARTS]){AIR_MACH * n, AIR_STEEL * n, 0, AIR_AMMO * n}, c); r->new_guns += (float)n; return 1; }
    if (o->what == DO_MEND) { if (o->who < HURTS && r->hurt[o->who] > 0) r->first = o->who + 1; return 1; }
    return 0;
}

// Checks the islands, walking, digging, the camera and the menus. Every bug that was fixed has its check here.
// One part per run, so that they can run side by side: worlds KIND SEEDS, foot, dig, camera, menus, play, build, names.
#include "game.h"
#include "countries.h"
#include "portrait.h"
#include "noise.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const GameApi *g; static State *s, *r; static Mesh m; static Type type; static int fails; static const char *part;
static void check(int ok, const char *how, ...) __attribute__((format(printf, 2, 3)));
static void check(int ok, const char *how, ...) { if (ok || ++fails > 25) return; printf("FAIL %s, island %u-%u: ", part, s->world.kind, s->world.seed); va_list v; va_start(v, how); vprintf(how, v); va_end(v); printf("\n"); }
static void go(uint32_t kind, uint32_t seed) { g->start(s, kind, seed); check(g->build(s, &m) == 0, "too many triangles"); }
// The tests' own dice: system libraries draw from rand() too, and then no two runs are alike.
static uint32_t dice = 1; static int throw_(void) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (int)(dice >> 1); } // up to RAND_MAX
static float roll(float a, float b) { return a + (b - a) * (float)(throw_() % 10001) / 10000; }
static float turn(float x, float z) { return atan2f(x, -z); } // the yaw that looks along (x, z)
static void rest(int n) { Input none = {0}; for (int i = 0; i < n; i++) g->tick(s, &none); }

static int within(const Block *b, float x, float z, float more) { float dx = x - b->x, dz = z - b->z; return fabsf(dx * b->c + dz * b->s) < b->hw + more && fabsf(-dx * b->s + dz * b->c) < b->hd + more; }
static float out_of(const Yard *y, float x, float z) { const float dx = x - y->x, dz = z - y->z, a = fabsf(dx * y->ax + dz * y->az) - y->half, o = -(dx * y->ox + dz * y->oz), b = fmaxf(-o, o - y->deep); return fmaxf(a, b) < 0 ? fmaxf(a, b) : hyp(fmaxf(a, 0), fmaxf(b, 0)); } // metres outside the port
static int inside(const State *w, float x, float z, float more) { for (int i = 0; i < w->nblocks; i++) if (within(&w->blocks[i], x, z, more)) return 1; return 0; }
static int overlap(const Block *a, const Block *b, float slack) { // do two buildings stand in each other?
    const float axis[4][2] = {{a->c, a->s}, {-a->s, a->c}, {b->c, b->s}, {-b->s, b->c}}, dx = b->x - a->x, dz = b->z - a->z;
    for (int i = 0; i < 4; i++) { const float x = axis[i][0], z = axis[i][1]; if (fabsf(dx * x + dz * z) > a->hw * fabsf(a->c * x + a->s * z) + a->hd * fabsf(a->c * z - a->s * x) + b->hw * fabsf(b->c * x + b->s * z) + b->hd * fabsf(b->c * z - b->s * x) - slack) return 0; }
    return 1;
}
static uint64_t print_of(const State *w) { // one number for everything that grows from the seed
    uint64_t h = 1469598103934665603u; const struct { const void *p; size_t n; } PIECE[] = {{w->h, sizeof w->h}, {w->land, sizeof w->land}, {w->soil, sizeof w->soil}, {w->inst, w->ninst * sizeof *w->inst}, {w->what, w->ninst * sizeof *w->what}, {w->blocks, (size_t)w->nblocks * sizeof *w->blocks}, {w->decks, (size_t)w->ndecks * sizeof *w->decks}, {&w->site, sizeof w->site}, {&w->town, sizeof w->town}, {w->roads, sizeof w->roads}, {w->ore, sizeof w->ore}, {&w->world.cam, sizeof w->world.cam}};
    for (size_t k = 0; k < sizeof PIECE / sizeof *PIECE; k++) { const uint8_t *p = PIECE[k].p; size_t i = 0; for (; i + 8 <= PIECE[k].n; i += 8) { uint64_t q; memcpy(&q, p + i, 8); h = (h ^ q) * 1099511628211u; h ^= h >> 29; } for (; i < PIECE[k].n; i++) h = (h ^ p[i]) * 1099511628211u; }
    return h;
}

// ---- the islands ----
static void ships(void) { // containers must stand on the deck, never hang over the side
    static const int SHIP[2] = {M_SHIP, M_COASTER}; for (int k = 0; k < 2; k++) for (int l = 0; l < MLOD; l++) { const Span o = m.model[SHIP[k]].lod[l]; if (!o.count) continue; int crates = 0; float worst = -99;
        for (uint32_t i = o.first; i < o.first + o.count; i++) { const Vtx *v = &m.v[m.ix[i]]; const int style = v->c[3] & 127; if (v->n[3] != MAT_WALL || style < W_BOX || style > W_BOXTOP) continue; crates++;
            float before = -1e9f, after = 1e9f, wb = 0, wa = 0; for (uint32_t e = o.first; e < o.first + o.count; e++) { const Vtx *q = &m.v[m.ix[e]]; if (q->n[3] != MAT_SOLID || q->p[1] > 12 || q->p[1] < 2 || fabsf(q->p[2]) < .1f) continue; const float x = q->p[0], w = fabsf(q->p[2]); if (x <= v->p[0] && (x > before + .01f || (x > before - .01f && w > wb))) before = x, wb = w; if (x >= v->p[0] && (x < after - .01f || (x < after + .01f && w > wa))) after = x, wa = w; }
            worst = fmaxf(worst, fabsf(v->p[2]) - fmaxf(wb, wa)); }
        check(crates > 0 && worst < .3f, "ship %d at level %d: containers reach %.2f m over the side", k, l, worst); }
}
static void worlds(uint32_t kind, uint32_t seeds) {
    static float map[SKETCH][SKETCH]; int most_things = 0, most_blocks = 0; uint32_t most_corners = 0; float tallest = 0; int homes[2] = {1 << 30, 0};
    for (uint32_t seed = 1; seed <= seeds; seed++) {
        go(kind, seed); const Town *t = &s->town; char name[40]; land_name(kind, seed, name); check(strlen(name) > 3 && strlen(name) < 30, "odd name '%s'", name);
        if (seed == 1) { // the same numbers always give the same island, whatever was open before
            const uint64_t was = print_of(s); ships(); go((kind + 1) % LANDS, seed + 4); go(kind, seed); check(print_of(s) == was, "looks different after visiting another island"); }

        // Land.
        float top = -99, px = 0, pz = 0; int odd = 0, dry_edge = 0; for (int j = 0; j < GRID; j++) for (int i = 0; i < GRID; i++) { const float h = s->h[j][i]; odd += !isfinite(h); if (h > top) top = h, px = i * CELL - WORLD / 2, pz = j * CELL - WORLD / 2; if (!i || !j || i == GRID - 1 || j == GRID - 1) dry_edge += h > 0; }
        check(!odd && !dry_edge, "%d broken heights, %d dry spots at the edge of the world", odd, dry_edge); check(top > 12 && top < DIG_Y0 + BY * BRICK + 200, "highest point %.0f m", top); tallest = fmaxf(tallest, top);

        // A town that works: a port, a mine, streets, people.
        check(t->port.half > 0, "no port"); check((t->mine.half > 0) == (kind != LAND_ZANZIBAR), "a mine at home, or none abroad"); check(t->nway >= 3, "only %d roads", t->nway); check(t->homes > 60 && t->jobs > 60, "%d people, %d jobs", t->homes, t->jobs); homes[0] = t->homes < homes[0] ? t->homes : homes[0]; homes[1] = t->homes > homes[1] ? t->homes : homes[1];
        if (kind == LAND_ZANZIBAR) { int close = 0; for (int i = 0; i < s->nblocks; i++) close += s->blocks[i].top < 20 && out_of(&t->port, s->blocks[i].x, s->blocks[i].z) > 0 && out_of(&t->port, s->blocks[i].x, s->blocks[i].z) < 110; check(close < 4, "%d houses stand where you will build, by the port", close); Pt spot[8]; float way[8]; const int n = lay_spots(s, spot, way); check(n >= 6 && way[0] < 160 && way[3] < 260, "%d places for a factory by the port, the first %.0f m of road away, the fourth %.0f m", n, way[0], way[3]); check(play_gdp(s) > 200 && play_gdp(s) < 500, "a poor country makes $%.0f a person", play_gdp(s)); }
        if (kind == LAND_ZANZIBAR) { uint32_t in = 1; for (int turn = 0; turn < t->nway; turn++) for (int a = 0; a < t->nway; a++) if (in >> a & 1) for (int b = 0; b < t->nway; b++) if (!(in >> b & 1)) for (int i = 0; i < t->way[a].n; i++) for (int j = 0; j < t->way[b].n; j++) if (hyp(t->way[a].x[i] - t->way[b].x[j], t->way[a].z[i] - t->way[b].z[j]) < 4) in |= 1u << b; check(in == (1u << t->nway) - 1, "some roads do not lead to the port: %x of %d", in, t->nway); }
        int road = 0; for (int i = 0; i < t->nway; i++) road |= t->way[i].kind == ROAD; check(road || t->mine.half <= 0, "no road to the mine");
        for (int a = 0; a < s->nblocks; a++) for (int b = a + 1; b < s->nblocks; b++) if (overlap(&s->blocks[a], &s->blocks[b], .4f)) check(0, "buildings %d and %d stand in each other at %.0f %.0f", a, b, s->blocks[a].x, s->blocks[a].z);
        int wet = 0, hang = 0, sunk = 0; for (uint32_t i = 0; i < s->ninst; i++) { const Inst *k = &s->inst[i]; const int w = s->what[i]; for (int e = 0; e < 3; e++) odd += !isfinite(k->p[e]); if (w < M_HOUSE || w > M_HALL) continue; const float y = ground_at(s, k->p[0], k->p[2]); wet += y < 1; hang += k->p[1] > y + 1; sunk += k->p[1] < y - 2.5f; }
        check(!odd && !wet && !hang && !sunk, "%d things at no place, %d buildings in the water, %d in the air, %d buried", odd, wet, hang, sunk);
        if (t->mine.half > 0) for (uint32_t i = 0; i < s->ninst; i++) { const int w = s->what[i]; if (w != M_HEAD && w != M_ORE && w != M_SHED + 1) continue; const Yard *y = &t->mine; const float dx = s->inst[i].p[0] - y->x, dz = s->inst[i].p[2] - y->z, a = dx * y->ax + dz * y->az, o = -(dx * y->ox + dz * y->oz); if (hyp(a, o) > 120) continue;
            check(fabsf(a) < y->half && o > 0 && o < y->deep, "the mine's building %d stands off its yard", w); check(fabsf(ground_at(s, s->inst[i].p[0], s->inst[i].p[2]) - y->y) < .5f, "the mine's yard is not flat"); }

        // Umbrellas only on open sand, never on a pier.
        for (uint32_t i = 0; i < s->ninst; i++) if (s->what[i] == M_PARASOL) { const float x = s->inst[i].p[0], z = s->inst[i].p[2]; const int sand = s->soil[(int)lrintf((z + WORLD / 2) / CELL)][(int)lrintf((x + WORLD / 2) / CELL)][0]; check(sand >= 128, "an umbrella off the sand at %.0f %.0f (%d)", x, z, sand);
            for (int k = 0; k < s->ndecks; k++) { const Deck *d = &s->decks[k]; const float dx = d->x1 - d->x0, dz = d->z1 - d->z0, l = hyp(dx, dz), f = ((x - d->x0) * dx + (z - d->z0) * dz) / l, off = fabsf((x - d->x0) * dz - (z - d->z0) * dx) / l; check(!(f > -1 && f < l + 1 && off < d->hw + 1), "an umbrella on a pier at %.0f %.0f", x, z); } }
        // No green above the snow.
        { float line = m.pal[P_TOP][3]; int green = 0; for (uint32_t i = 0; i < s->ninst; i++) green += is_plant(s->what[i]) && s->inst[i].p[1] > line + 21; check(!green, "%d plants up in the snow", green); }
        // Things are sorted by the piece of land they stand on.
        { int lost = 0; for (int q = 0; q < NPATCH * NPATCH; q++) for (uint32_t i = s->cell[q]; i < s->cell[q + 1]; i++) lost += (int)((s->inst[i].p[2] + WORLD / 2) / (PATCH * CELL)) * NPATCH + (int)((s->inst[i].p[0] + WORLD / 2) / (PATCH * CELL)) != q; check(!lost && s->cell[NPATCH * NPATCH + 1] == s->ninst, "%d things filed in the wrong place", lost); }
        { static uint8_t need[MODELS]; memset(need, 0, sizeof need); for (int k = 0; k < M_END; k++) { const Span p = m.model[k].lod[0]; for (uint32_t e = 0; e < p.count; e++) { const Vtx *v = &m.v[m.ix[p.first + e]]; if (v->n[3] == MAT_PAINT) need[k] |= 1; if (v->n[3] == MAT_TRIM) need[k] |= 2; if (v->n[3] == MAT_WALL && (v->c[3] & 127) < W_BOX) need[k] |= v->c[3] & W_B ? 2 : 1; } }
          int bare[MODELS] = {0}; for (uint32_t k = 0; k < s->ninst; k++) { const Inst *o = &s->inst[k]; const int w = s->what[k]; bare[w] += ((need[w] & 1) && !(o->a & 0xffffff)) || ((need[w] & 2) && !(o->b & 0xffffff)); } for (int k = 0; k < M_END; k++) check(!bare[k], "%d copies of model %d have walls or paint but no colour, so they are black", bare[k], k); }
        most_things = (int)s->ninst > most_things ? (int)s->ninst : most_things; most_blocks = s->nblocks > most_blocks ? s->nblocks : most_blocks; most_corners = m.nv > most_corners ? m.nv : most_corners; check(s->ninst < MAX_INST * .95 && s->nblocks < MAX_BLOCKS && s->ndecks < MAX_DECKS && t->nway <= WAYS, "nearly full: %u things, %d buildings, %d decks, %d roads", s->ninst, s->nblocks, s->ndecks, t->nway);

        // Ore: as much as this kind of island should have, on land, and the map shows it where it is.
        int have[3] = {0}; for (int i = 0; i < s->nveins; i++) { const Vein *v = &s->veins[i]; have[v->mat - IRON]++; const int a = (int)((v->x + WORLD / 2) / WORLD * OMAP), b = (int)((v->z + WORLD / 2) / WORLD * OMAP);
            check(ground_at(s, v->x, v->z) > 0 && v->tons > 0 && v->top >= 0, "deposit %d: %.0f tonnes, %.1f m down, land %.1f m", i, v->tons, v->top, ground_at(s, v->x, v->z)); check(ore_at(s, v->x, v->y, v->z) > 0 && s->ore[b][a][v->mat - IRON] > 127, "deposit %d is not where the map shows it", i); }
        for (int k = 0; k < 3; k++) check(have[k] == RICH[kind][k], "%s: %d deposits, not %d", MAT_NAME[IRON + k], have[k], RICH[kind][k]);

        // Zanzibar is the real one: its coast, its villages, a road to each of them, cloves on the hills and mangroves in the bays.
        if (kind == LAND_ZANZIBAR) {
            static const float LAND[8][2] = {{-440, -1700}, {-600, -400}, {-700, 330}, {0, 330}, {-60, -600}, {500, 1300}, {700, 1000}, {-540, 1000}}, SEA[6][2] = {{-1500, 300}, {600, -900}, {390, 200}, {-300, 1500}, {-1300, -1200}, {1300, 1000}};
            for (int i = 0; i < 8; i++) check(ground_at(s, LAND[i][0], LAND[i][1]) > 0, "sea at %.0f %.0f", LAND[i][0], LAND[i][1]); for (int i = 0; i < 6; i++) check(ground_at(s, SEA[i][0], SEA[i][1]) < 0, "land at %.0f %.0f", SEA[i][0], SEA[i][1]);
            for (int k = 0; k < VILLAGES; k++) { const Pt v = t->village[k]; float road = 1e9f; int near = 0; for (int q = 0; q < t->nway; q++) for (int e = 0; e < t->way[q].n; e++) road = fminf(road, hyp(t->way[q].x[e] - v.x, t->way[q].z[e] - v.z)); for (int b = 0; b < s->nblocks; b++) near += hyp(s->blocks[b].x - v.x, s->blocks[b].z - v.z) < 120; check((v.x || v.z) && road < 12 && near >= 4, "village %d: road %.0f m away, %d houses", k, road, near); }
            int clove = 0, mud = 0, dhow = 0, kinds[MODELS] = {0}; for (uint32_t i = 0; i < s->ninst; i++) { const int w = s->what[i]; kinds[w]++; clove += w == M_CLOVE || w == M_CLOVE + 1; mud += w == M_MANGROVE || w == M_MANGROVE + 1; dhow += w == M_DHOW; if (w == M_DHOW) check(ground_at(s, s->inst[i].p[0], s->inst[i].p[2]) < -.4f, "a dhow on land"); }
            printf("Zanzibar: %d clove trees, %d mangroves, %d dhows, %d houses\n", clove, mud, dhow, s->nblocks); check(clove > 3000 && mud > 500 && dhow > 30, "too few of something");
            printf("Zanzibar: houses of each kind"); for (int k = M_STONE; k < M_DHOW; k++) printf(" %d", kinds[k]); putchar(10);
            for (int k = M_STONE; k < M_DHOW; k++) if (k >= M_WONDERS) check(kinds[k] >= 1, "a kind of house that never gets built"); int tall = 0, sorts = 0; for (int k = M_STONE; k < M_WONDERS; k++) tall += kinds[k], sorts += kinds[k] > 0; check(tall > 14 && tall < 60 && sorts > 6, "%d stone houses of %d kinds: a small old quarter is what you start with", tall, sorts); }

        // The small map in the picker is the same island.
        float at[2]; shape_sketch(kind, seed, map, at); int same = 0; for (int j = 0; j < SKETCH; j++) for (int i = 0; i < SKETCH; i++) same += (map[j][i] > 0) == (ground_at(s, ((i + .5f) / SKETCH - .5f) * land_size(kind), ((j + .5f) / SKETCH - .5f) * land_size(kind)) > 0); check(same > SKETCH * SKETCH * .97, "the small map shows other land: %.1f%% the same", same * 100. / SKETCH / SKETCH); check(hyp(at[0] - s->site.harbour[0], at[1] - s->site.harbour[1]) < 160, "the small map puts the town %.0f m away", hyp(at[0] - s->site.harbour[0], at[1] - s->site.harbour[1]));

        // The first look at it: over the sea, with the port in the picture and nothing in the way.
        View3 v; float q[2]; g->view(s, 1, 0, 0, &v); check(v.foot == 0 && v.eye[1] > fmaxf(ground_at(s, v.eye[0], v.eye[2]), 0) + 5, "the first look is from %.1f m above the ground", v.eye[1] - ground_at(s, v.eye[0], v.eye[2])); if (t->port.half > 0) check(cam_point(&v, t->port.x, t->port.y, t->port.z, q) && fabsf(q[0]) < 1.6f && fabsf(q[1]) < 1, "the port is not in the first picture");

        // Dropping in: on the ground wherever you point, also on top of the highest mountain, never inside a building.
        for (int i = 0; i < 260; i++) { const Block *b = &s->blocks[throw_() % s->nblocks]; float x = i == 0 ? px : i < 130 ? b->x + roll(-9, 9) : roll(-900, 900), z = i == 0 ? pz : i < 130 ? b->z + roll(-9, 9) : roll(-900, 900); if (ground_at(s, x, z) < .4f) continue;
            g->place(s, x, z, 0, 0); const float *p = s->player.pos, y = p[1]; check(y > ground_at(s, p[0], p[2]) - .02f && y < ground_at(s, p[0], p[2]) + 9, "dropped in %.1f m above the ground at %.0f %.0f", y - ground_at(s, p[0], p[2]), x, z); check(!inside(s, p[0], p[2], -.05f), "dropped into a building at %.0f %.0f", x, z); rest(20); check(fabsf(p[1] - y) < 1.2f, "fell %.1f m after dropping in at %.0f %.0f", y - p[1], x, z); }
    }
    // Every corner of every model is a real place, and every triangle has its corners.
    int odd = 0; for (uint32_t i = 0; i < m.nv; i++) for (int k = 0; k < 3; k++) odd += !isfinite(m.v[i].p[k]); for (uint32_t i = 0; i < m.nix; i++) odd += m.ix[i] >= m.nv; check(!odd, "%d broken corners", odd);
    printf("%-14s %2u islands: %d to %d people, highest %.0f m, up to %d things, %d buildings, %u corners\n", LAND_NAME[kind], seeds, homes[0], homes[1], tallest, most_things, most_blocks, most_corners);
}

// ---- on foot ----
static int walk_to(float x, float z, float secs) { Player *p = &s->player; for (int t = 0; t < TICK_HZ * secs; t++) { const float dx = x - p->pos[0], dz = z - p->pos[2]; if (hyp(dx, dz) < 2.5f) return 1; Input in = {K_FWD, remainderf(turn(dx, dz) - p->yaw, 6.2831853f)}; g->tick(s, &in); } return 0; }
static void foot(void) {
    // Ten minutes of button mashing in two towns: never under the ground, never in a building, and the same keys always end at the same place.
    for (int land = 0; land < 2; land++) { go(land ? LAND_TOWERS : LAND_RED, 1); memcpy(r, s, sizeof *s); dice = 1 + (uint32_t)land; Input in = {0}; int in_walls = 0, under = 0;
        for (int i = 0; i < TICK_HZ * 300; i++) {
            if (i % 40 == 0) in.keys = throw_() & (K_FWD | K_LEFT | K_RIGHT | K_RUN | K_JUMP | (i % 4000 == 0 ? K_ADMIN : 0)), in.yaw = roll(-.02f, .02f), in.pitch = roll(-.01f, .01f);
            if (i % 6000 == 0) { const Way *a = &s->town.way[throw_() % s->town.nway]; const int e = throw_() % a->n; g->place(s, a->x[e], a->z[e], 0, 0); g->place(r, a->x[e], a->z[e], 0, 0); in.keys = 0; }
            g->tick(s, &in); g->tick(r, &in); const float *p = s->player.pos; check(isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]), "you are nowhere at tick %d", i);
            if (p[1] < ground_at(s, p[0], p[2]) - .02f && !under++) check(0, "tick %d: %.2f m under the ground at %.1f %.1f", i, ground_at(s, p[0], p[2]) - p[1], p[0], p[2]);
            if (!s->player.fly && inside(s, p[0], p[2], -.1f) && !in_walls++) check(0, "tick %d: inside a building at %.1f %.1f", i, p[0], p[2]);
        }
        check(!memcmp(&s->player, &r->player, sizeof(Player)), "the same keys ended somewhere else"); }
    // On every kind of island you can walk the front street, and the road from the town to the mine.
    for (uint32_t kind = 0; kind < LANDS; kind++) { go(kind, 2); const Town *t = &s->town; float far = 0;
        for (int k = 0; k < t->nway; k++) { const Way *a = &t->way[k]; if (k && a->kind != ROAD) continue; g->place(s, a->x[2], a->z[2], 0, 0); for (int e = 4; e < a->n - 2; e += 2) { if (!walk_to(a->x[e], a->z[e], 12)) { check(0, "stuck on road %d at %.1f %.1f %.1f, %d of %d", k, s->player.pos[0], s->player.pos[1], s->player.pos[2], e, a->n); break; } check(fabsf(s->player.pos[1] - a->y[e]) < 1.6f, "%.1f m off road %d at %.0f %.0f", s->player.pos[1] - a->y[e], k, a->x[e], a->z[e]); far += hyp(a->x[e] - a->x[e - 2], a->z[e] - a->z[e - 2]); } }
        printf("%s: walked %.0f m of road\n", LAND_NAME[kind], far);
        for (int k = 0; k < s->ndecks; k++) if (s->decks[k].kind == DECK_PIER) { const Deck *d = &s->decks[k]; g->place(s, mixf(d->x0, d->x1, .3f), mixf(d->z0, d->z1, .3f), 0, 0); check(walk_to(mixf(d->x0, d->x1, .93f), mixf(d->z0, d->z1, .93f), 20) && fabsf(s->player.pos[1] - d->y1) < .1f, "can't walk along pier %d", k); } }
    // Flying needs admin mode. Sprinting is faster than walking and lasts until W is released.
    { go(LAND_RED, 1); Input none = {0}, up = {K_JUMP}, adm = {K_ADMIN}, w = {K_FWD}, ws = {K_FWD | K_RUN}, down = {K_DOWN}; Player *p = &s->player; const Way *a = &s->town.way[0]; const int e = a->n / 2; const float x = a->x[e], z = a->z[e], along = turn(a->x[e + 1] - x, a->z[e + 1] - z); float d[2];
      #define DOUBLE() for (int i = 0; i < 24; i++) g->tick(s, (i / 6) & 1 ? &none : &up)
      g->place(s, x, z, 0, 0); DOUBLE(); check(!p->fly, "flying without admin mode"); g->tick(s, &adm); rest(121); DOUBLE(); check(p->fly, "admin mode does not fly"); for (int i = 0; i < 600; i++) g->tick(s, &down); check(!p->fly, "never landed");
      for (int q = 0; q < 2; q++) { g->place(s, x, z, along, 0); rest(60); g->tick(s, q ? &ws : &w); for (int i = 0; i < 120; i++) g->tick(s, &w); d[q] = hyp(p->pos[0] - x, p->pos[2] - z); }
      printf("one second: walk %.1f m, sprint %.1f m\n", d[0], d[1]); check(d[0] > 6 && d[1] > 12, "too slow"); }
    // Sprinting downhill keeps your feet on the ground.
    { int air = 0, hills = 0; Input none = {0}, ws = {K_FWD | K_RUN}; for (int n = 0; n < 4000 && hills < 12; n++) { const float x = roll(-800, 800), z = roll(-800, 800), h = ground_at(s, x, z), dx = ground_at(s, x + 4, z) - ground_at(s, x - 4, z), dz = ground_at(s, x, z + 4) - ground_at(s, x, z - 4), l = hyp(dx, dz); if (h < 12 || l / 8 < .25f || l / 8 > .5f || inside(s, x, z, 30)) continue; int even = 1; for (int q = 1; q < 14; q++) { const float f = ground_at(s, x - dx / l * q * 2.5f, z - dz / l * q * 2.5f) - h, want = -l / 8 * q * 2.5f; even &= fabsf(f - want) < 2.2f; } if (!even) continue;
          hills++; g->place(s, x, z, turn(-dx, -dz), 0); g->tick(s, &none); for (int i = 0; i < 200; i++) { g->tick(s, &ws); air += !s->player.grounded; } }
      printf("in the air for %d of %d ticks running down %d hills\n", air, hills * 200, hills); check(hills > 3 && air < hills * 200 / 10, "hopping down hills"); }
    // New code keeps you exactly where you were.
    { const Player was = s->player; g->wake(s); check(!memcmp(&was, &s->player, sizeof was), "a reload moved you"); }
}

// ---- digging ----
static void dig(void) {
    go(LAND_RED, 1); Player *p = &s->player; const Yard *y = &s->town.mine; const float a = 9, back = y->deep - 1, x0 = y->x + y->ax * a - y->ox * back, z0 = y->z + y->az * a - y->oz * back;
    // A tunnel into the hill behind the mine: every metre of ground that goes lands in the bag, and nothing else does.
    enum { SIDE = 190 }; static float before[BY * BRICK][SIDE][SIDE]; const int X0 = (int)(x0 - y->ox * 40) + (int)(WORLD / 2) - SIDE / 2, Z0 = (int)(z0 - y->oz * 40) + (int)(WORLD / 2) - SIDE / 2;
    #define EACH for (int j = 0; j < BY * BRICK; j++) for (int k = 0; k < SIDE; k++) for (int i = 0; i < SIDE; i++)
    #define HERE solid_at(s, i + X0 - WORLD / 2, j + DIG_Y0, k + Z0 - WORLD / 2)
    EACH before[j][k][i] = HERE;
    g->place(s, x0, z0, turn(-y->ox, -y->oz), -.12f); const float yaw = p->yaw; int stuck = 0; for (int i = 0; i < TICK_HZ * 30; i++) { Input in = {K_DIG | K_FWD, 0, -.45f + .65f * sinf(i * .02f) - p->pitch}; in.yaw = remainderf(yaw - p->yaw, 6.2831853f); g->tick(s, &in); if (i % 2) g->update(s, &m, i % 3, 0); stuck += p->pos[1] < DIG_Y0 || solid_at(s, p->pos[0], p->pos[1] + 1.5f, p->pos[2]) > 0; }
    uint32_t bag = 0, gone = 0; for (int i = 0; i < NMAT; i++) bag += s->world.bag[i]; EACH gone += before[j][k][i] > 0 && HERE <= 0; const float roof = ground_at(s, p->pos[0], p->pos[2]) - p->pos[1], deep = hyp(p->pos[0] - x0, p->pos[2] - z0);
    printf("tunnel: %.0f m in half a minute, %.0f m of rock above, %u units in the bag (%u iron), %u metres gone\n", deep, roof, bag, s->world.bag[IRON], gone); check(!stuck, "head in the rock for %d ticks", stuck); check(bag > 50 && bag == gone, "%u in the bag but %u gone", bag, gone); check(deep > 8 && roof > 3, "no tunnel"); check(s->world.bag[IRON] > 0, "no iron behind the iron mine");
    // Every hole is drawn, and what is drawn is what you walk on.
    { float worst = 0; for (uint32_t q = 0; q < m.ndug; q++) { const Span c = m.col[m.dug[q]]; for (uint32_t i = c.first; i < c.first + c.count; i++) { const float *v = m.v[i].p; worst = fmaxf(worst, isfinite(v[0] + v[1] + v[2]) ? fabsf(solid_at(s, v[0], v[1], v[2])) : 99); } } check(m.ndug > 0 && worst < .3f, "%u columns drawn, up to %.2f m off", m.ndug, worst); }
    // New code keeps the tunnel and the bag, and draws the same land again.
    { World *was = malloc(sizeof *was); memcpy(was, &s->world, sizeof *was); const uint32_t cols = m.ndug, print = (uint32_t)print_of(s); g->wake(s); g->build(s, &m); g->update(s, &m, 0, 0); check(!memcmp(was, &s->world, sizeof *was), "a reload changed the world"); check(m.ndug == cols, "%u columns after a reload, %u before", m.ndug, cols); check((uint32_t)print_of(s) == print, "a reload changed what stands on the land"); free(was); }
    const float down[3] = {0, -1, 0};
    // Not under a building, not by the sea.
    { const uint64_t was = s->world.dug[EARTH]; const Block *b = NULL; for (int i = 0; i < s->nblocks && !b; i++) if (ground_at(s, s->blocks[i].x, s->blocks[i].z) > 6) b = &s->blocks[i]; const float ex = b->x + b->c * (b->hw + 1), ez = b->z + b->s * (b->hw + 1); float e[3] = {ex, ground_at(s, ex, ez) + 1.7f, ez}; s->note = 0; check(dig_strike(s, e, down, 1) == 0 && s->note == NOTE_BLOCKED, "dug under a building");
      const Site *t = &s->site; float o = 0; while (o < 200 && ground_at(s, t->harbour[0] + t->inland[0] * o, t->harbour[1] + t->inland[1] * o) < 1.2f) o += .5f; e[0] = t->harbour[0] + t->inland[0] * o; e[2] = t->harbour[1] + t->inland[1] * o; e[1] = ground_at(s, e[0], e[2]) + 1.7f; s->note = 0; check(dig_strike(s, e, down, 1) == 0 && s->note, "dug on the beach"); check(s->world.dug[EARTH] == was, "refused, but it still filled the bag"); }
    // Beside a tree you can dig. Undermined it falls, and it is still gone after a reload.
    { int cut = 0; for (uint32_t i = 0; i < s->ninst && cut < 12; i += 97) { if (!is_plant(s->what[i])) continue; const float x = s->inst[i].p[0], z = s->inst[i].p[2], h = ground_at(s, x, z); if (h < 9 || inside(s, x, z, 9) || fabsf(ground_at(s, x + 3, z) - h) > 1 || fabsf(ground_at(s, x, z + 3) - h) > 1) continue;
          float e[3] = {x + 1.1f, h + 1.5f, z}; check(dig_strike(s, e, down, 1) > 0, "can't dig beside the tree at %.0f %.0f (%u)", x, z, s->note); e[0] = x; for (int k = 0; k < 4 && s->inst[i].h > 0; k++) e[1] = h + 1.5f - k, dig_strike(s, e, down, 1.4f); check(s->inst[i].h == 0 && s->inst[i].c == 0 && s->inst[i].s == 0, "a tree stands on nothing at %.0f %.0f", x, z); cut++; }
      check(cut > 5, "found only %d trees", cut); Inst *was = malloc(sizeof s->inst); memcpy(was, s->inst, sizeof s->inst); g->wake(s); check(!memcmp(was, s->inst, s->ninst * sizeof *was), "trees came back after a reload"); free(was); printf("%d trees cut down\n", cut); }
    // Digging where the survey shows ore gives that ore.
    for (uint32_t kind = 0; kind < LANDS; kind++) { if (kind == LAND_ZANZIBAR) continue; // nothing to dig for
        go(kind, 3); int tried = 0; for (int i = 0; i < s->nveins; i++) { const Vein *v = &s->veins[i]; float low = 99; for (int q = 0; q < 9; q++) low = fminf(low, ground_at(s, v->x + (float)(q % 3 - 1) * 4, v->z + (float)(q / 3 - 1) * 4)); if (low < 3 || inside(s, v->x, v->z, 4)) continue; const uint32_t had = s->world.bag[v->mat]; const float h = ground_at(s, v->x, v->z); for (float e = h + 1; e > v->y; e -= 1) { float eye[3] = {v->x, e, v->z}; dig_strike(s, eye, down, 1.6f); } tried++; check(s->world.bag[v->mat] > had, "no %s where the survey shows it, %.0f m down", MAT_NAME[v->mat], v->top); } check(tried > 2, "only %d deposits tried", tried); }
    // Lots of digging must survive the drawing space filling up.
    { go(LAND_CANYON, 1); float cx = 0, cz = 0; int found = 0; for (int n = 0; n < 9000 && !found; n++) { cx = roll(-700, 700); cz = roll(-700, 700); found = 1; for (int q = 0; q < 25 && found; q++) found = ground_at(s, cx + (float)(q % 5 - 2) * 32, cz + (float)(q / 5 - 2) * 32) > 7; found = found && !inside(s, cx, cz, 75); } check(found, "nowhere to dig");
      int halves = 0; uint32_t h = m.half; for (int i = 0; i < 2600; i++) { const float t = i * .37f; float e[3] = {cx + 9 * cosf(t) * (float)(i % 7), 0, cz + 9 * sinf(t) * (float)(i % 5)}; e[1] = ground_at(s, e[0], e[2]) + 1.5f - (float)(i / 100) * .5f; dig_strike(s, e, down, 1.6f); g->update(s, &m, 0, 0); if (m.half != h) halves++, h = m.half; }
      printf("2600 more strikes: %u columns, %u bricks, swapped halves %d times\n", m.ndug, s->world.nbricks, halves); check(s->note != NOTE_FULL && halves > 0, "note %u, %d swaps", s->note, halves); }
}

// ---- the view from above ----
static void camera(void) {
    Cam *c = &s->world.cam; Input in = {0}; float a[3], b[3]; View3 v; const Input tab = {K_SWAP};
    #define KEEP_DOWN(n) do { Input z_ = {0}; z_.cx = in.cx; z_.cy = in.cy; for (int i_ = 0; i_ < (n); i_++) g->tick(s, &z_); } while (0)
    for (uint32_t kind = 0; kind < LANDS; kind++) { go(kind, 1); in = (Input){0}; check(c->mode == CAM_ABOVE, "does not start above"); KEEP_DOWN(300);
        // Drag: the spot you grab stays under the cursor.
        in = (Input){.keys = K_GRAB, .cx = -.3f, .cy = -.2f}; check(cam_pick(s, in.cx, in.cy, a), "nothing under the cursor"); for (int i = 0; i < 120; i++) { in.cx += .005f; in.cy += .002f; g->tick(s, &in); } for (int i = 0; i < 60; i++) g->tick(s, &in);
        cam_pick(s, in.cx, in.cy, b); const float slip = hyp(a[0] - b[0], a[2] - b[2]); check(slip < 4, "dragging slipped %.1f m", slip);
        // Two fingers on the touchpad: the land follows them one to one, also when they point at the sky. A twist turns the land the way the fingers turn.
        KEEP_DOWN(200); in = (Input){.cx = .2f, .cy = -.3f}; cam_pick(s, in.cx, in.cy, a); { Input go_ = in; go_.slide[0] = .004f; go_.slide[1] = -.003f; for (int i = 0; i < 60; i++) g->tick(s, &go_); } cam_pick(s, in.cx + .24f, in.cy - .18f, b); const float miss = hyp(a[0] - b[0], a[2] - b[2]); check(miss < c->now.dist * .06f, "two fingers slipped %.1f m", miss);
        { const Pose was = c->now; Input sky = {.cx = 0, .cy = .98f, .slide = {0, -.004f}}; for (int i = 0; i < 60; i++) g->tick(s, &sky); const float went = hyp(c->now.at[0] - was.at[0], c->now.at[2] - was.at[2]); check(went > was.dist * .03f && went < was.dist * 1.6f, "pointing at the sky moves %.0f m from %.0f m", went, was.dist); }
        { float p0[2], p1[2]; KEEP_DOWN(200); g->view(s, 1, 0, 0, &v); cam_pick(s, .5f, 0, a); cam_point(&v, a[0], a[1], a[2], p0); Input twist = {.yaw = -.002f}; for (int i = 0; i < 40; i++) g->tick(s, &twist); KEEP_DOWN(60); g->view(s, 1, 0, 0, &v); cam_point(&v, a[0], a[1], a[2], p1); check(p1[1] > p0[1] + .01f, "a twist to the left turns the land to the right"); }
        // Zoom: towards the cursor, all the way to the street and back out.
        KEEP_DOWN(200); in = (Input){.zoom = .02f, .cx = .3f, .cy = -.1f}; cam_pick(s, in.cx, in.cy, a); const float d0 = c->now.dist; for (int i = 0; i < 60; i++) g->tick(s, &in); KEEP_DOWN(200); cam_pick(s, in.cx, in.cy, b); const float off = hyp(a[0] - b[0], a[2] - b[2]); check(c->now.dist < d0 * .4f && off < d0 * .2f, "zooming from %.0f to %.0f m slipped %.0f m", d0, c->now.dist, off);
        printf("%s: drag slipped %.1f m, zoom from %.0f to %.0f m slipped %.1f m\n", LAND_NAME[kind], slip, d0, c->now.dist, off); for (int i = 0; i < 600; i++) g->tick(s, &in); check(c->now.dist < 10, "stopped at %.0f m", c->now.dist); in.zoom = -.02f; for (int i = 0; i < 900 && c->now.dist < 1650; i++) g->tick(s, &in); check(c->now.dist > 1600, "only out to %.0f m", c->now.dist);
        // Drop in on the highest mountain: you stand on it, not in the sky. Climb back out.
        float top = -99, px = 0, pz = 0; for (int j = 8; j < GRID - 8; j += 2) for (int i = 8; i < GRID - 8; i += 2) if (s->h[j][i] > top && fabsf(i * CELL - WORLD / 2) < 900 && fabsf(j * CELL - WORLD / 2) < 900) top = s->h[j][i], px = i * CELL - WORLD / 2, pz = j * CELL - WORLD / 2;
        in = (Input){.go = {px, pz, 160}}; g->tick(s, &in); in = (Input){0}; KEEP_DOWN(900); check(hyp(c->now.at[0] - px, c->now.at[2] - pz) < 2 && fabsf(c->now.dist - 160) < 8, "did not fly to the place that was picked"); cam_pick(s, 0, 0, a); g->tick(s, &tab);
        check(c->mode == CAM_FOOT && hyp(s->player.pos[0] - a[0], s->player.pos[2] - a[2]) < 8 && fabsf(s->player.pos[1] - ground_at(s, s->player.pos[0], s->player.pos[2])) < 1, "dropped in at %.0f %.0f %.0f, not %.0f %.0f %.0f", s->player.pos[0], s->player.pos[1], s->player.pos[2], a[0], a[1], a[2]);
        KEEP_DOWN(200); g->view(s, 1, 0, 0, &v); check(v.foot == 1 && fabsf(v.eye[1] - s->player.pos[1] - 1.68f) < .01f, "eyes at %.2f m", v.eye[1] - s->player.pos[1]); g->tick(s, &tab); check(c->mode == CAM_ABOVE && fabsf(c->now.at[0] - s->player.pos[0]) < 1, "came up somewhere else"); KEEP_DOWN(200); g->view(s, 1, 0, 0, &v); check(v.foot == 0, "still on foot");
        // The sea refuses.
        c->goal.at[0] = s->site.bay[0] - s->site.inland[0] * 200; c->goal.at[2] = s->site.bay[1] - s->site.inland[1] * 200; c->goal.dist = 80; c->goal.tilt = 1.4f; KEEP_DOWN(400); g->tick(s, &tab); check(c->mode == CAM_ABOVE && s->note == NOTE_SEA, "dropped into the sea"); }
    // Mashing for five minutes on two islands: never underground, never jumps, never inside a building, and plays back the same.
    for (int land = 0; land < 2; land++) { go(land ? LAND_PINES : LAND_RED, 1); memcpy(r, s, sizeof *s); dice = 5 + (uint32_t)land; float last[3], worst = 0; g->view(s, 1, 0, 0, &v); memcpy(last, v.eye, sizeof last); int swaps = 0, under = 0, walls = 0;
        for (int i = 0; i < TICK_HZ * 300; i++) {
            if (i % 40 == 0) { in = (Input){.keys = (uint32_t)throw_() & (K_FWD | K_BACK | K_LEFT | K_RIGHT | K_DOWN | K_TURNL | K_TURNR | (throw_() % 3 ? 0 : K_GRAB)), .yaw = roll(-.015f, .015f), .pitch = roll(-.015f, .015f), .zoom = roll(-.029f, .031f), .cx = roll(-1.6f, 1.6f), .cy = roll(-1, 1), .slide = {roll(-.02f, .02f), roll(-.02f, .02f)}}; if (throw_() % 25 == 0) in.keys |= K_SWAP; if (throw_() % 20 == 0) { const Block *b = &s->blocks[throw_() % s->nblocks]; in.go[0] = b->x + roll(-90, 90); in.go[1] = b->z + roll(-90, 90); in.go[2] = roll(60, 900); } }
            const uint32_t was = c->mode; g->tick(s, &in); g->tick(r, &in); swaps += was != c->mode; g->view(s, 1, 0, 0, &v); check(isfinite(v.eye[0] + v.eye[1] + v.eye[2] + v.yaw + v.pitch) && fabsf(v.at[0]) <= WORLD / 2 && fabsf(v.at[2]) <= WORLD / 2, "looking at %.0f %.0f", v.at[0], v.at[2]);
            if (v.foot == 0) { const float y = fmaxf(ground_at(s, v.eye[0], v.eye[2]), 0); if (v.eye[1] < y + .5f && !under++) check(0, "tick %d: the eye is at %.1f, the ground at %.1f", i, v.eye[1], y); for (int k = 0; k < s->nblocks; k++) if (within(&s->blocks[k], v.eye[0], v.eye[2], 0) && v.eye[1] < s->blocks[k].top - 1.6f && !walls++) check(0, "tick %d: the eye is %.1f m deep in a building", i, s->blocks[k].top - v.eye[1]);
                const float dx = v.eye[0] - last[0], dy = v.eye[1] - last[1], dz = v.eye[2] - last[2]; const float jump = sqrtf(dx * dx + dy * dy + dz * dz) / (v.dist + 20); if (jump > .15f) printf("  tick %d: %.1f along, %.1f up, from %.0f m, lift %.1f to %.1f\n", i, hyp(dx, dz), dy, v.dist, c->prev.lift, c->now.lift); worst = fmaxf(worst, jump); }
            memcpy(last, v.eye, sizeof last); }
        printf("mashing: %d swaps, biggest jump in one tick %.3f of the distance\n", swaps, worst); check(swaps > 2 && worst < .2f, "%d swaps, jumped %.2f", swaps, worst); check(!memcmp(c, &r->world.cam, sizeof *c) && !memcmp(&s->player, &r->player, sizeof(Player)), "the same input ended somewhere else"); }
    { const Cam was = *c; g->wake(s); check(!memcmp(&was, c, sizeof was), "a reload moved the camera"); }
}

// ---- the menus ----
typedef struct { char text[96]; float x0, y0, x1, y1, size, solid; } Word;
static Quad quads[QUADS]; static Word words[400]; static int nwords; static Did did;
static void read_back(void) { // what the menus say, read from the letters they draw
    nwords = 0; int open = 0; for (uint32_t i = 0; i < did.n; i++) { const Quad *q = &quads[i]; if (q->kind != Q_TEXT) { open = 0; continue; }
        int c = -1; for (int f = 0; f < FONTS && c < 0; f++) for (int e = 0; e < GLYPHS && c < 0; e++) if (type.g[f][e].u1 > type.g[f][e].u0 && !memcmp(&type.g[f][e].u0, q->tex, sizeof q->tex)) c = e;
        if (c < 0 || (!open && nwords == 400)) { open = 0; continue; } // an icon
        if (!open) words[nwords++] = (Word){.x0 = 1e9f, .y0 = 1e9f, .x1 = -1e9f, .y1 = -1e9f, .size = q->p, .solid = 1}, open = 1;
        Word *w = &words[nwords - 1]; const size_t l = strlen(w->text); if (l < sizeof w->text - 1) w->text[l] = c < 95 ? (char)(c + 32) : '\''; const float in = LETTER_REACH * q->p; w->x0 = fminf(w->x0, q->box[0] + in); w->y0 = fminf(w->y0, q->box[1] + in); w->x1 = fmaxf(w->x1, q->box[2] - in); w->y1 = fmaxf(w->y1, q->box[3] - in); w->solid = fminf(w->solid, (float)(q->col >> 24) / 255); }
}
static const Word *said(const char *text) { for (int i = 0; i < nwords; i++) if (!strcmp(words[i].text, text) && words[i].solid > .3f) return &words[i]; return NULL; } // without its spaces
static int has(const char *text) { for (int i = 0; i < nwords; i++) if (strstr(words[i].text, text) && words[i].solid > .3f) return 1; return 0; }
static void show(Face f, int frames, float dt) { View3 v; f.dt = dt; for (int i = 0; i < frames; i++) { g->view(s, 1, 0, 0, &v); g->ui(s, &type, &f, &v, quads, &did); f.click = f.key = 0; } read_back(); }
static void press(Face f, int key) { f.key = key; show(f, 1, 1 / 60.f); }
static void click(Face f, float x, float y) { f.x = x; f.y = y; show(f, 1, 1 / 60.f); f.click = 1; show(f, 1, 1 / 60.f); }
static void tidy(const Face *f, const char *where) { // every word on the screen, none on top of another, no line through a word
    for (uint32_t i = 0; i < did.n; i++) for (int k = 0; k < 4; k++) check(isfinite(quads[i].box[k]), "%s: broken piece %u", where, i);
    check(did.n < QUADS * .9, "%s: %u pieces", where, did.n);
    for (int i = 0; i < nwords; i++) { const Word *a = &words[i]; if (a->solid < .3f) continue; check(a->x0 > 0 && a->y0 > 0 && a->x1 < f->w && a->y1 < f->h, "%s at %.0fx%.0f: '%s' leaves the screen (%.0f %.0f %.0f %.0f)", where, f->w, f->h, a->text, a->x0, a->y0, a->x1, a->y1);
        for (int k = i + 1; k < nwords; k++) { const Word *b = &words[k]; if (b->solid > .3f && a->x0 < b->x1 - 1 && a->x1 > b->x0 + 1 && a->y0 < b->y1 - 1 && a->y1 > b->y0 + 1) check(0, "%s at %.0fx%.0f: '%s' on top of '%s'", where, f->w, f->h, a->text, b->text); }
        for (uint32_t k = 0; k < did.n; k++) { const Quad *q = &quads[k]; if (q->kind != Q_ROUND || q->q > 0 || q->box[2] - q->box[0] > 4 || q->box[3] - q->box[1] < 8 || q->col >> 24 < 80) continue; const float x = (q->box[0] + q->box[2]) / 2; if (x > a->x0 && x < a->x1 && q->box[1] < a->y1 - 2 && q->box[3] > a->y0 + 2) check(0, "%s at %.0fx%.0f: a line through '%s'", where, f->w, f->h, a->text); } }
}
static float in_the_way(const float e[3], float x, float y, float z) { // how far something stands above the straight line to a place. Below 0: clear
    float most = -1e9f; for (float t = .02f; t < .965f; t += .003f) { const float px = mixf(e[0], x, t), py = mixf(e[1], y, t), pz = mixf(e[2], z, t); float top = ground_at(s, px, pz); for (int i = 0; i < s->nblocks; i++) if (within(&s->blocks[i], px, pz, -.5f) && !within(&s->blocks[i], x, z, 1)) top = fmaxf(top, s->blocks[i].top); most = fmaxf(most, top - py); } return most;
}
static void menus(uint32_t from, uint32_t to) { // on some kinds of island; the first part also tries the mouse and the keys
    static uint8_t picture[LETH][LETW]; g->letters(&type, picture[0]); int thin = 0; for (int f = 0; f < FONTS; f++) for (int e = 1; e < GLYPHS; e++) { const Glyph *q = &type.g[f][e]; uint8_t most = 0; for (int y = (int)q->v0; y < (int)q->v1; y++) for (int x = (int)q->u0; x < (int)q->u1; x++) most = picture[y][x] > most ? picture[y][x] : most; thin += most < 140 || q->adv < .1f || q->adv > 1.6f; } check(!thin, "%d letters are missing", thin);
    for (int i = 0; i < ICONS; i++) { check(type.layers[i] >= 1 && type.layers[i] <= LAYERS && type.ink[i * LAYERS] >= 'a', "icon %d has %d layers", i, type.layers[i]); for (int l = 0; l < type.layers[i]; l++) check(type.icon[i * LAYERS + l].u1 > type.icon[i * LAYERS + l].u0 && type.icon[i * LAYERS + l].v1 <= LETH, "icon %d, layer %d is empty", i, l); }
    static const float SIZE[4][2] = {{1280, 800}, {1728, 1050}, {1180, 720}, {2056, 1290}};
    int ever = 0;
    for (uint32_t kind = from; kind < to; kind++) for (uint32_t seed = 1; seed < (kind == LAND_ZANZIBAR ? 2 : 3); seed++) { go(kind, seed); dice = 77 + kind * 100 + seed; Cam *c = &s->world.cam; const Pose first = c->now;
        for (int z = 0; z < 4; z++) { Face f = {.w = SIZE[z][0], .h = SIZE[z][1], .x = -1, .y = -1};
            // The title, then the island from above, then the survey, the landing pin and the picker.
            memset(&s->ui, 0, sizeof s->ui); c->now = c->prev = c->goal = first; show(f, 90, 1 / 60.f); tidy(&f, "title"); check(nwords >= 2, "no title");
            show(f, 60, .1f); tidy(&f, "above"); check(has("people") && (has("GDP") || has("jobs") || !s->world.play.made) && said("Earth") && !!said("Survey") == !s->world.play.made && !!said("Islands") == !s->world.play.made, "the menus are missing"); if (z == 0 && s->town.port.half > 0) check(said("Port") != NULL, "the port has no name in the first picture, %.0f x %.0f", f.w, f.h);
            press(f, KEY_SURVEY); show(f, 80, .1f); tidy(&f, "survey"); check(s->ui.tool == TOOL_SURVEY && did.scan[3] > .99f && said("Underthisisland"), "no survey"); Pose far = {.at = {0, 0, 0}, .yaw = first.yaw, .tilt = .9f, .dist = 1500}; c->now = c->prev = c->goal = far; show(f, 80, .1f); tidy(&f, "chart");
            press(f, KEY_ESC); show(f, 40, .1f); check(s->ui.tool == TOOL_NONE && did.scan[3] == 0 && !said("Underthisisland"), "Esc does not close the survey"); press(f, KEY_WALK); show(f, 40, .1f); tidy(&f, "walk"); check(said("Clickwhereyouwanttoland") != NULL, "no landing"); press(f, KEY_WORLDS); show(f, 60, .1f); tidy(&f, "islands"); check((did.hot & HOT_COVER) && said("Youarehere"), "no picker"); press(f, KEY_ESC); show(f, 60, .1f); check(!(did.hot & HOT_COVER), "the picker stays open");
            if (s->world.play.made) { press(f, KEY_RANK); show(f, 60, .1f); tidy(&f, "ranking"); check(s->ui.tool == TOOL_RANK && (did.hot & HOT_COVER) && said("48thof48") && said("Nordmark") && has("Nexttopass"), "no ranking"); { const Word *w = said("Nordmark"); if (w) { const float wx = (w->x0 + w->x1) / 2, wy = (w->y0 + w->y1) / 2; int names_ = 0; click(f, wx, wy); show(f, 60, .1f); tidy(&f, "ranking, one more"); for (int i = 0; i < nwords; i++) names_ += !strcmp(words[i].text, "Nordmark"); check(names_ == 2, "a click puts nobody in the graph"); for (int j = 0; j < 9; j++) { f.x = f.w * (.1f + .1f * (float)j); f.y = f.h * .5f; show(f, 20, .1f); tidy(&f, "ranking, pointing"); } f.x = f.y = -1; } } press(f, KEY_ESC); show(f, 60, .1f); check(s->ui.tool == TOOL_NONE && !(did.hot & HOT_COVER), "Esc does not close the ranking"); }
            press(f, KEY_ESC); show(f, 60, .1f); tidy(&f, "menu"); check(s->ui.tool == TOOL_MENU && said("Paused") && said("Resume") && said("Quit") && said("Fullscreen") && !said("Survey"), "no Esc menu"); s->ui.tool = TOOL_SURE; show(f, 60, .1f); tidy(&f, "sure"); s->ui.tool = TOOL_NONE; Face b = f; b.front = 1; b.since = 9; show(b, 60, .1f); tidy(&b, "start"); check(has("FOUNDRY") && said("Quit") && (said("Play") || said("Continue")), "no start screen"); show(f, 60, .1f); }
        // From anywhere: words stay apart, and a place behind a building or a hill loses its name.
        Face f = {.w = 1280, .h = 800, .x = -1, .y = -1}; const Town *t = &s->town; const Pt mid = {s->site.harbour[0] + s->site.inland[0] * 70, s->site.harbour[1] + s->site.inland[1] * 70}; int hidden = 0, shown = 0;
        const struct { const char *name; float x, y, z; int on; } PLACE[4] = {{"Port", t->port.x - t->port.ax * t->port.half * .22f - t->port.ox * 11, t->port.y + 28, t->port.z - t->port.az * t->port.half * .22f - t->port.oz * 11, t->port.half > 0}, {"Mine", t->mine.x - t->mine.ox * 16, t->mine.y + 18, t->mine.z - t->mine.oz * 16, t->mine.half > 0}, {"Yourhouse", t->hall.x, ground_at(s, t->hall.x, t->hall.z) + 15, t->hall.z, t->hall.x || t->hall.z}, {"Lighthouse", t->light.x, ground_at(s, t->light.x, t->light.z) + 21, t->light.z, t->light.x || t->light.z}};
        for (int n = 0; n < 40; n++) { Pose q = {.at = {mid.x + roll(-260, 260), 0, mid.z + roll(-260, 260)}, .yaw = roll(-3.1f, 3.1f), .tilt = roll(.14f, .9f), .dist = roll(60, 600)}; q.at[1] = fmaxf(ground_at(s, q.at[0], q.at[2]), 0); c->mode = CAM_ABOVE; c->now = c->prev = c->goal = q; rest(200); show(f, 40, .1f); tidy(&f, "anywhere"); View3 v; g->view(s, 1, 0, 0, &v);
            for (int k = 0; k < 4; k++) if (PLACE[k].on) { const float up = in_the_way(v.eye, PLACE[k].x, PLACE[k].y, PLACE[k].z); const int is = said(PLACE[k].name) != NULL; shown += is; if (up > 3) { hidden++; check(!is, "'%s' shows through %.0f m of something", PLACE[k].name, up); } }
            if (n % 4 == 0) { press(f, KEY_SURVEY); show(f, 60, .1f); tidy(&f, "survey anywhere"); press(f, KEY_ESC); show(f, 40, .1f); } }
        printf("%s %u: names shown %d times, hidden %d times\n", LAND_NAME[kind], seed, shown, hidden); check(shown > 20, "names shown %d times", shown); ever += hidden; }
    check(ever > 2 || from == LAND_ZANZIBAR, "no name was ever behind anything: this tests nothing");
    if (from) return;
    // The mouse and the keys.
    { go(LAND_ZANZIBAR, 1); Face f = {.w = 1280, .h = 800, .x = -1, .y = -1}; s->world.play.tick = 999; s->ui.open = 99; show(f, 60, .1f); const Word *w; // the Esc menu and the start screen
      f.since = 9; f.fade = .5f; s->ui.open = 0; show(f, 3, 1 / 60.f); check(!said("Zanzibar") && has("FOUNDRY"), "the island's name flashes behind the logo"); f.fade = 0; s->ui.open = 99; show(f, 60, .1f);
      #define CLICK(text) do { w = said(text); check(w != NULL, "no '%s'", text); if (w) click(f, (w->x0 + w->x1) / 2, (w->y0 + w->y1) / 2); } while (0)
      press(f, KEY_ESC); show(f, 30, .1f); check(s->ui.tool == TOOL_MENU, "Esc does not open the menu"); press(f, KEY_BUILD); press(f, KEY_PAUSE); check(s->ui.tool == TOOL_MENU && !did.order.what, "keys get through the menu"); press(f, KEY_ESC); check(s->ui.tool == TOOL_NONE && did.go_on, "Esc does not close the menu"); show(f, 30, .1f); check(!said("Paused") && said("Earth"), "the menu stays"); press(f, KEY_ESC); show(f, 30, .1f); CLICK("Otherislands"); show(f, 60, .1f); check(s->ui.tool == TOOL_WORLDS && (did.hot & HOT_COVER), "Other islands opens nothing"); press(f, KEY_ESC); show(f, 60, .1f);
      CLICK("Menu"); show(f, 30, .1f); CLICK("Quit"); check(did.quit, "Quit does nothing"); CLICK("Fullscreen"); check(did.full, "Full screen does nothing"); CLICK("Newgame"); show(f, 5, .1f); check(!did.fresh && s->ui.tool == TOOL_SURE, "New game does not ask first"); press(f, KEY_ENTER); check(!did.fresh && s->ui.tool == TOOL_MENU, "Enter starts again: too easy to do by mistake"); show(f, 5, .1f); CLICK("Newgame"); show(f, 5, .1f); CLICK("Yes,startagain"); check(did.fresh && s->ui.tool == TOOL_NONE, "can't start again");
      f.front = 1; f.since = 9; show(f, 30, .1f); CLICK("Continue"); check(did.go_on, "Continue does nothing"); CLICK("Newgame"); show(f, 5, .1f); press(f, KEY_ESC); check(s->ui.tool == TOOL_NONE && !did.fresh && !did.go_on, "Esc does not go back"); show(f, 5, .1f); CLICK("Quit"); check(did.quit, "can't quit from the start screen"); s->world.play.tick = 0; show(f, 5, .1f); check(said("Play") && !said("Newgame"), "a new player is asked to continue"); }
    { go(LAND_RED, 1); Cam *c = &s->world.cam; const Pose first = c->now; Face f = {.w = 1280, .h = 800, .x = -1, .y = -1}; show(f, 60, .1f); const Word *w = said("Survey"); click(f, w->x0 + 10, w->y0 - 30); check(s->ui.tool == TOOL_SURVEY, "clicking Survey does nothing"); w = said("Survey"); click(f, w->x0 + 10, w->y0 - 30); check(s->ui.tool == TOOL_NONE, "clicking Survey again does not close it");
      w = said("Port"); click(f, (w->x0 + w->x1) / 2, (w->y0 + w->y1) / 2); check(did.go[2] > 0 && hyp(did.go[0] - s->town.port.x, did.go[1] - s->town.port.z) < 60, "clicking a name does not take you there"); check(did.hot & HOT_HAND, "no hand over a name");
      press(f, KEY_HIDE); show(f, 60, .1f); check(nwords == 0 || !has("people"), "H does not hide the menus"); press(f, KEY_HIDE); show(f, 60, .1f); check(has("people"), "H does not bring them back");
      // Landing: water keeps the pin in your hand, land takes it.
      press(f, KEY_WALK); show(f, 30, .1f); check(did.hot & HOT_AIM, "not aiming"); float sea[2] = {-1, -1}, land[2] = {-1, -1}, hit[3]; for (int y = 200; y < 600; y += 20) for (int x = 100; x < 1200; x += 20) if (cam_pick(s, ((float)x - 640) / 400, (400 - (float)y) / 400, hit)) { const float h = ground_at(s, hit[0], hit[2]); if (h < -3) sea[0] = (float)x, sea[1] = (float)y; if (h > 5) land[0] = (float)x, land[1] = (float)y; }
      check(sea[0] > 0 && land[0] > 0, "no sea or no land in the first picture"); click(f, sea[0], sea[1]); check(did.drop && s->ui.tool == TOOL_WALK, "the pin was lost at sea"); click(f, land[0], land[1]); check(did.drop && s->ui.tool == TOOL_NONE, "can't land");
      // The picker: arrows choose, Enter goes. Where you already are, it just closes.
      press(f, KEY_WORLDS); show(f, 60, .1f); press(f, KEY_ENTER); show(f, 30, .1f); check(s->ui.tool == TOOL_NONE && !did.start, "Enter leaves the island you are on"); press(f, KEY_WORLDS); show(f, 60, .1f); press(f, KEY_DOWN); press(f, KEY_RIGHT); check(s->ui.kind == 1 && s->ui.seed == 2, "arrows chose %u-%u", s->ui.kind, s->ui.seed); press(f, KEY_LEFT); press(f, KEY_LEFT); check(s->ui.seed == 9999, "before the first comes %u", s->ui.seed); press(f, KEY_RIGHT); press(f, KEY_ENTER); show(f, 30, 1 / 60.f); check(did.start && did.kind == 1 && did.seed == 1, "Enter does not go there");
      // Hints go away once you know them, and stay away on the next island. On foot only what you need.
      go(LAND_RED, 1); show(f, 60, .1f); check(said("Swipewithtwofingerstomove") != NULL, "no hint for moving"); Input drag = {.keys = K_GRAB}; for (int i = 0; i < 200; i++) g->tick(s, &drag); show(f, 60, .1f); check(!said("Swipewithtwofingerstomove"), "the hint stays"); go(LAND_CHAIN, 1); show(f, 60, .1f); check(!said("Swipewithtwofingerstomove"), "the hint came back"); (void)first;
      go(LAND_RED, 1); const Way *a = &s->town.way[0]; g->place(s, a->x[a->n / 2], a->z[a->n / 2], 0, 0); s->world.bag[IRON] = 1234; show(f, 60, .1f); tidy(&f, "on foot"); check(said("Tab") && said("1,234") && said("Iron") && !has("people") && !said("Survey"), "wrong things on the screen on foot"); }
}

// ---- your country: the first 20 minutes ----
static int64_t coins(const Play *p) { return p->cash + p->pocket + p->abroad; }
static void add_up(const Play *p, const char *when) { // every fish and every can is somewhere, or was eaten, spoilt, canned or sold
    int64_t fish = p->raw + p->eaten + p->rotted + p->canned, cans = p->cans + p->shipped + (p->ship.box > 0 ? p->ship.box : 0); for (int k = 0; k < WORKS; k++) fish += p->works[k].raw, cans += p->works[k].cans; for (int k = 0; k < LORRIES; k++) fish += p->lorry[k].raw, cans += p->lorry[k].cans; for (int k = 0; k < BOATS; k++) fish += p->boat[k].fish;
    check(fish == p->landed, "%s: %lld kg of fish caught, %lld found", when, (long long)p->landed, (long long)fish); check(cans == p->tinned, "%s: %lld kg of cans made, %lld found", when, (long long)p->tinned, (long long)cans);
    check(p->raw >= 0 && p->cans >= 0 && p->wheat >= 0 && p->pocket >= 0, "%s: less than nothing in store", when);
}
typedef struct { float paid, hungry, low, high, jump; int boats, lorries; int64_t cash, sold; } Run;
static Run played(int minutes, int lazy, Order *say) { // lazy below 0: nobody plays. say: the orders, one for each tick
    go(LAND_ZANZIBAR, 1); Play *p = &s->world.play; Pilot a = {.lazy = lazy}; Run o = {.paid = -1, .hungry = -1, .low = 1e9f}; const int64_t all = coins(p); double was = 0; check(p->made, "Zanzibar has no country"); int32_t days = 0;
    for (int t = 0; t < minutes * 60 * TICK_HZ; t++) { Input in = {0}; if (lazy >= 0) in.order = g->pilot(&a, s); if (say) say[t] = in.order; g->tick(s, &in); if (coins(p) != all) { check(0, "tick %d: %lld cents came from nowhere", t, (long long)(coins(p) - all)); break; }
        if (o.paid < 0 && p->sold > 0) o.paid = t / 7200.f; if (o.hungry < 0 && t > 4 * (int)DAY && p->hunger > .1f) o.hungry = t / 7200.f; if (t % 7200 == 0) add_up(p, "each minute");
        if (p->tick / DAY != (uint32_t)days) { days = (int32_t)(p->tick / DAY); if (days > 6) { o.low = fminf(o.low, (float)p->fish_price); o.high = fmaxf(o.high, (float)p->fish_price); o.jump = fmaxf(o.jump, fabsf((float)(p->fish_price / was) - 1)); } was = p->fish_price; } }
    add_up(p, "at the end"); for (int k = 0; k < BOATS; k++) o.boats += p->boat[k].on; for (int k = 0; k < LORRIES; k++) o.lorries += p->lorry[k].on; o.cash = p->cash; o.sold = p->sold; return o;
}
static void play(void) {
    const int N = 20 * 60 * TICK_HZ; Order *say = malloc((size_t)N * sizeof *say); const Run a = played(20, 8, say); printf("playing: paid after %.1f minutes, sold $%lld, $%lld left, %d boats, %d lorries, fish %.0f to %.0f cents, at most %.0f%% a day\n", a.paid, (long long)a.sold / 100, (long long)a.cash / 100, a.boats, a.lorries, a.low, a.high, a.jump * 100);
    check(a.paid > 2 && a.paid < 8, "the first pay comes after %.1f minutes", a.paid); check(a.sold > 6000000 && a.boats > 1 && a.lorries > 1, "nothing grows"); check(a.hungry < 0, "people go hungry though someone cares"); check(a.low > 30 && a.high < 130 && a.jump < .3f, "the price of fish jumps about");
    // The same orders give the same world. And a saved game comes back as it was: land, roads, buildings and the ways of the lorries.
    printf("GDP per person: $%.0f\n", play_gdp(s)); check(play_gdp(s) > 600, "twenty minutes of work leave everyone at $%.0f", play_gdp(s));
    memcpy(r, s, sizeof *r); g->start(s, LAND_ZANZIBAR, 1); for (int t = 0; t < N; t++) { Input in = {.order = say[t]}; g->tick(s, &in); } check(!memcmp(&r->world.play, &s->world.play, sizeof(Play)), "the same orders gave another country");
    { State *q = calloc(1, sizeof *q); q->world = r->world; g->wake(q); check(!memcmp(&q->world.play, &r->world.play, sizeof(Play)), "loading changes the country"); check(!memcmp(q->h, r->h, sizeof q->h), "loading changes the land"); check(!memcmp(q->land, r->land, sizeof q->land), "loading changes the ground"); check(!memcmp(q->roads, r->roads, sizeof q->roads), "loading changes the roads"); check(q->nblocks == r->nblocks && !memcmp(q->blocks, r->blocks, (size_t)q->nblocks * sizeof *q->blocks), "loading moves buildings"); check(!memcmp(q->loop, r->loop, sizeof q->loop), "loading changes the ways of the lorries");
      memcpy(s, q, sizeof *s); check(g->build(s, &m) == 0, "too many triangles after loading"); for (int i = 0; i < 7200; i++) { Input none = {0}; g->tick(s, &none); g->tick(r, &none); } check(!memcmp(&r->world.play, &s->world.play, sizeof(Play)), "after loading the country goes another way"); free(q); }
    // A hut that stands on your road or in your yard, because the town was drawn differently when you built there, goes away. Nothing else does.
    { g->start(s, LAND_ZANZIBAR, 1); const int before = s->nblocks; int b = -1; for (int i = 0; i < before; i++) if (s->blocks[i].hw < 6 && s->blocks[i].hd < 5 && s->blocks[i].x > -600 && out_of(&s->town.port, s->blocks[i].x, s->blocks[i].z) > 250) { b = i; break; } const Block o = s->blocks[b]; Play *p = &s->world.play; p->road[0] = (Road){.n = 12}; for (int i = 0; i < 12; i++) { p->road[0].x[i] = o.x + (i - 6) * 4 * o.c; p->road[0].z[i] = o.z + (i - 6) * 4 * o.s; } p->nroad = p->nlaid = 1; p->laid[0] = 100; lay_wake(s); check(s->nblocks < before && s->nblocks > before - 6, "%d houses went for one road", before - s->nblocks); for (int i = 0; i < 12; i++) check(!inside(s, p->road[0].x[i], p->road[0].z[i], 1), "a house stands on your road"); }
    // Slow players get somewhere too. Doing nothing does not pay.
    const Run b = played(20, 30, NULL), c = played(20, -1, NULL); printf("slowly: sold $%lld, $%lld left. nobody: $%lld left, sold nothing\n", (long long)b.sold / 100, (long long)b.cash / 100, (long long)c.cash / 100); check(b.sold > 4000000, "a slow player gets nowhere"); check(s->world.play.bought > 0, "the bread does not come by itself"); check(c.hungry > 0 && b.hungry < 0, "people eat well though nobody sends a boat, or go hungry though someone did"); check(!c.sold && c.cash < 4600000 && c.cash > 1000000, "doing nothing pays, or ruins you"); free(say);
}
// ---- the other countries ----
static double purse(const Nations *n) { double m = 0; for (int i = 1; i < NATIONS; i++) m += n->of[i].homes + n->of[i].firms + n->of[i].state; return m; }
static void abroad(void) {
    go(LAND_ZANZIBAR, 1); Abroad *e = &s->world.earth; Nations *n = &e->n; check(n->made && n->place == NATIONS && e->buyer > 0 && e->buyer < NATIONS, "you start in place %u", n->place); check(fabsf(e->cans - 1) < .001f, "a can costs %.2f at first", e->cans);
    float low = 1e9f, high = 0; for (int i = 1; i < NATIONS; i++) low = fminf(low, world_gdp(s, i)), high = fmaxf(high, world_gdp(s, i)); printf("at the start: you $%.0f, the others $%.0f to $%.0f a person\n", world_gdp(s, 0), low, high); check(world_gdp(s, 0) < low * .6f, "you are not clearly the poorest"); check(high > 20000 && high < 45000, "the richest have $%.0f", high);
    // Two years out there: money comes only from the world bank, cargo that left arrives, nothing goes below nothing.
    int wars = 0; for (int d = 0; d < 730; d++) { const double had = purse(n), given = n->issued; const int day = n->day; for (int t = 0; t < EARTH_DAY; t++) { const Order none = {0}; abroad_tick(s, &none); } check(n->day == day + 1, "%d days passed in one", n->day - day); const double off = purse(n) - had - (n->issued - given); if (fabs(off) > had * 1e-9) { check(0, "day %d: %g of money came from nowhere", d, off / had); break; }
        for (int i = 1; i < NATIONS; i++) for (int q = 0; q < GOODS; q++) { const Nation *x = &n->of[i]; double sea = 0; for (int k = 0; k < SEA_DAYS; k++) sea += x->sea[q][k]; if (fabs(sea - x->onway[q]) > 1e-6 * (1 + sea) || x->S[q] < 0 || !(x->p[q] > 0) || x->K[q] < 0) { check(0, "%s, %s: %g at sea, %g expected, %g on the shelves, price %g", COUNTRY[i].name, GOOD_NAME[q], sea, x->onway[q], x->S[q], x->p[q]); d = 730; i = NATIONS; break; } }
        for (int k = 0; k < WARS; k++) wars += n->war[k].on; }
    check(wars > 200, "two years of peace: that can't be"); check(e->cans > .7f && e->cans < 1.6f, "after two years a can costs %.2f times as much", e->cans);
    // The same orders at the same moments give the same world, others give another one.
    Nations *a = malloc(sizeof *a), *b = malloc(sizeof *b); Past *w = malloc(sizeof *w); for (int k = 0; k < 3; k++) { go(LAND_ZANZIBAR, 1); s->world.play.speed = 4; for (int t = 0; t < 9000; t++) { Input in = {0}; if (t == 5000) in.order = (Order){.what = k < 2 ? DO_BOAT : DO_SPEED}; if (t == 5000 && k == 2) in.order.who = 4; if (t == 5100 && k == 2) in.order = (Order){.what = DO_BOAT}; g->tick(s, &in); } if (!k) *a = *n, *w = e->past; else if (k == 1) check(!memcmp(a, n, sizeof *a) && !memcmp(w, &e->past, sizeof *w), "the same orders gave another world"); else check(a->dice != n->dice, "what you do changes nothing out there"); }
    // The graph: days in order, never too many, one from today, and passing somebody is news.
    Past *q = &e->past; const int from = (int)q->n; check(q->day[0] < -30 && q->of[0][0] > 200, "the graph does not begin before you"); for (int t = 0; t < 420; t++) { s->world.play.tick = (uint32_t)(DAY * (12 + t)); n->next = EARTH_DAY - 1; const Order none = {0}; s->world.play.speed = 1; if (t == 20) s->world.play.makes = 9e7f; *b = *n; abroad_tick(s, &none); check(q->n <= PAST && q->day[q->n - 1] <= (float)(12 + t), "the graph has %u points", q->n); if (t > 20) s->world.play.makes = 9e7f; }
    for (uint32_t i = 1; i < q->n; i++) check(q->day[i] > q->day[i - 1], "the graph goes back in time at %u", i); check(q->n > 70 && q->every > 1 && from > BEFORE, "the graph has %u points, %.0f days apart", q->n, q->every); int passed = 0; for (int i = 0; i < TALES; i++) passed += n->tale[i].what == TALE_PASSED; check(n->place < NATIONS && n->best == n->place && s->world.play.news == NEWS_PASSED, "getting rich is no news: place %u, best %u", n->place, n->best); (void)passed; free(a); free(b); free(w);
}
static void names(void) { // a name that goes away while you look around must not pop straight back: that blinks
    static const char *const NAME[] = {"Port", "Yourhouse", "Lighthouse", "Nungwi", "Chwaka", "Makunduchi", "Paje", "Matemwe", "Kizimkazi", "Jambiani", "Kiwengwa", "Mkokotoni", "Mahonda", "Fumba"}; enum { N = sizeof NAME / sizeof *NAME };
    static uint8_t picture[LETH][LETW]; g->letters(&type, picture[0]); go(LAND_ZANZIBAR, 1); Cam *c = &s->world.cam; const Pose from = c->now; const Face f = {.w = 1280, .h = 800, .x = -1, .y = -1}; s->ui.open = 99; show(f, 60, .05f);
    { s->world.play.tick = 9000; const Pt h = {from.at[0], from.at[2]}; memset(s->pops, 0, sizeof s->pops); for (int i = 0; i < 3; i++) s->pops[(i + 7) % 8] = (Pop){h.x, from.at[1], h.z, 723100, 8990 - 25 * (uint32_t)i}; show(f, 1, 1 / 60.f); // payments that come quickly must not be printed over each other
        float y[8]; int n = 0; const Glyph *plus = &type.g[F_BIG]['+' - ' ']; for (uint32_t i = 0; i < did.n; i++) if (quads[i].kind == Q_TEXT && !memcmp(quads[i].tex, &plus->u0, sizeof quads[i].tex) && n < 8) y[n++] = quads[i].box[1]; check(n == 3, "%d of 3 payments can be seen", n);
        for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) check(fabsf(y[i] - y[j]) > 26, "two payments are printed over each other, %.0f points apart", fabsf(y[i] - y[j])); memset(s->pops, 0, sizeof s->pops); }
    int on[N] = {0}, gone[N], seen = 0, went = 0, back = 0; for (int i = 0; i < N; i++) gone[i] = -999;
    for (int t = 0; t < 2400; t++) { const float a = (float)t / 60; Pose p = from; p.yaw += .9f * sinf(a * .55f) + .10f * sinf(a * 2.3f); p.tilt += .10f * sinf(a * .8f); p.dist *= 1.6f + .8f * sinf(a * .37f); p.at[0] += 220 * sinf(a * .31f); c->now = c->prev = c->goal = p; show(f, 1, 1 / 60.f);
        for (int i = 0; i < N; i++) { const Word *w = said(NAME[i]); const int now = w != NULL; if (now && !on[i]) { seen++; back += gone[i] >= 0; check(t - gone[i] > 30, "'%s' blinks: back after %d frames", NAME[i], t - gone[i]); } if (!now && on[i]) gone[i] = t, went++; on[i] = now; } }
    printf("names came %d times and went %d times, %d of them came back\n", seen, went, back); check(went > 4 && back > 4, "names went %d times but came back only %d times", went, back);
}
static void earth(void) { // the real world from far above, in every look, with countries open
    // Two who look for ways by turns, one small piece each: this once went on for ever.
    int n, tries = 0, found = 0; for (; tries < 400 && found < 2; tries++) { found = 0; int one = 1; found += route(34, 25, &n, &one) && n > 2; one = 1; found += route(5, 44, &n, &one) && n > 2; } check(found == 2, "two who ask for ways by turns never get one");
    for (int a = 0; a < COUNTRIES; a++) for (int b = a + 1; b < COUNTRIES; b++) { int all = 9999; check(route(a, b, &n, &all) && n > 1, "no way from %s to %s", COUNTRY[a].name, COUNTRY[b].name); }
    static uint8_t picture[LETH][LETW]; g->letters(&type, picture[0]); go(LAND_ZANZIBAR, 1); const Nations *w = &s->world.earth.n; int pages = 0; static const float SIZE[4][2] = {{1280, 800}, {1440, 900}, {1920, 1080}, {1024, 640}};
    for (int i = 0; i < PORTRAITS; i++) check(m.model[PORTRAIT[i].model].lod[0].count > 0 && portrait(PORTRAIT[i].icon) == i, "button %d has no model to show", PORTRAIT[i].icon);
    for (int z = 0; z < 4; z++) for (int look = 0; look < 5; look++) { Globe *e = &s->globe; const int flat = look == 4; Face f = {.w = SIZE[z][0], .h = SIZE[z][1], .x = -1, .y = -1}; memset(&s->ui, 0, sizeof s->ui); s->ui.open = 9; e->on = 1; e->mix = e->mix_prev = 1; e->hover = 255; e->view = (uint32_t)(flat ? 0 : look); e->flat = (uint32_t)flat; e->opened = e->opened_prev = (float)flat; e->now = e->prev = e->goal = (GlobePose){flat ? .2f : -.07f, flat ? .2f : .66f, flat ? 4.35f : 2.2f};
        show(f, 60, .1f); tidy(&f, "earth"); check(said("TheEarth") && said("Ranking") && said("Gohome") && said("Atwarnow"), "the Earth lacks its words");
        for (int c = 0; c < COUNTRIES; c += 1 + z * 2) { s->ui.nation = (uint32_t)c + 1; show(f, 40, .1f); tidy(&f, COUNTRY[c].name); check(said("Sells") && said("Buys") && has("each,"), "%s has no page", COUNTRY[c].name); pages++; }
        s->ui.nation = 0; show(f, 40, .1f); for (int i = 0; i < WARS; i++) if (w->war[i].on) { char say[64]; snprintf(say, sizeof say, "%sattacked", COUNTRY[w->war[i].by].name); for (int k = 0; k < nwords; k++) { const Word *q = &words[k]; if (strncmp(q->text, say, 8)) continue; click(f, (q->x0 + q->x1) / 2, (q->y0 + q->y1) / 2); check(s->ui.nation == w->war[i].at + 1u, "a click on a war shows country %u", s->ui.nation); break; } break; }
        s->ui.nation = 0; press(f, KEY_RANK); show(f, 60, .1f); tidy(&f, "ranking over the earth"); check(s->ui.tool == TOOL_RANK && said("48thof48"), "no ranking on the Earth"); press(f, KEY_ESC); show(f, 60, .1f); check(s->ui.tool == TOOL_NONE && s->globe.on && said("TheEarth"), "Esc does not lead back to the Earth"); }
    printf("%d country pages\n", pages);
}
static void build_menu(void) { // the first minutes with the mouse
    #define DO(face, x, y) do { click(face, x, y); Input in_ = {.order = did.order}; g->tick(s, &in_); } while (0)
    #define WAIT(n) do { for (int i_ = 0; i_ < (n); i_++) { Input in_ = {0}; g->tick(s, &in_); } } while (0)
    static const float SIZE[3][2] = {{1280, 800}, {1180, 720}, {2056, 1290}}; static uint8_t picture[LETH][LETW]; g->letters(&type, picture[0]);
    for (int z = 0; z < 3; z++) { go(LAND_ZANZIBAR, 1); Play *p = &s->world.play; Cam *c = &s->world.cam; Face f = {.w = SIZE[z][0], .h = SIZE[z][1], .x = -1, .y = -1}; const float k = fminf(f.h / 800, f.w / 1180); const Word *w; show(f, 80, .1f); tidy(&f, "start"); check(said("Day1") && said("$46,000") && said("Feedyourpeople"), "no money, day or goal"); check(said("Build") && said("Treasury"), "no Build button or no word for the money"); check(!said("Survey") && !said("Walk"), "buttons nobody needs yet");
        { const int64_t had = p->cash; float shown = s->ui.shown_cash; int moved = 0; for (int i = 0; i < 600; i++) { p->cash -= 1500; show(f, 1, 1 / 60.f); moved += s->ui.shown_cash != shown; shown = s->ui.shown_cash; } check(moved > 0 && moved < 13, "your money changed %d times in 10 seconds", moved); // it must not flicker
          p->cash += 500000; show(f, 1, 1 / 60.f); check(fabs(s->ui.shown_cash * 100. - (double)p->cash) < 100, "a payment does not show at once"); p->cash = had; show(f, 1, 1 / 60.f); }
        #define DO_MID DO(f, (w->x0 + w->x1) / 2, (w->y0 + w->y1) / 2)
        #define NEAR(X, Z) do { c->now = c->prev = c->goal = (Pose){.at = {X, ground_at(s, X, Z), Z}, .yaw = c->now.yaw, .tilt = c->now.tilt, .dist = 260}; show(f, 60, .1f); } while (0)
        // One thing at a time, one click each: build it, link it.
        check(said("Hungry:theyneedfish") != NULL, "hungry people do not show"); w = said("Feedyourpeople"); if (!w) return; WAIT(600); check(p->boat[0].doing == IDLE && !p->eaten, "the boat left without you"); DO_MID; check(p->boat[0].doing != IDLE, "the goal does not send the boat"); show(f, 60, .1f); tidy(&f, "wait for fish"); check(said("Waitforyourfirstfish") && play_aim(p) == AIM_FISH, "the next thing is not the fish");
        int fed = 0; while (!p->eaten && fed < 90 * 120) { WAIT(10); fed += 10; } printf("first fish eaten after %.0f seconds\n", fed / 120.f); check(p->eaten > 0 && fed < 75 * 120, "the first fish takes too long"); WAIT(120 * 30); check(p->hunger < .1f, "people stay hungry with fish at the harbour"); show(f, 60, .1f); tidy(&f, "fed"); check(play_aim(p) == AIM_FISHERY && has("offishaday"), "after the people comes the fishery");
        w = said("Buildafishery"); if (!w) return; click(f, (w->x0 + w->x1) / 2, (w->y0 + w->y1) / 2); check(did.go[2] > 0 && s->ui.spots > 3, "the goal does not take you to a good place"); NEAR(did.go[0], did.go[1]); tidy(&f, "the first sign"); w = said("Buildafisheryhere"); check(w != NULL, "no sign over the best place"); if (!w) return;
        DO_MID; check(p->works[0].on && s->ui.tool == TOOL_NONE, "the sign does not build the fishery"); check(p->cash < 1700000, "the fishery was free"); check(play_aim(p) == AIM_ROAD, "the next thing is not the road"); show(f, 60, .1f); tidy(&f, "link it"); NEAR(p->works[0].x, p->works[0].z); w = said("Linkittotheport"); for (int i = 0; i < nwords; i++) if (!strcmp(words[i].text, "Linkittotheport") && words[i].y0 > 100 * k) w = &words[i]; check(w && w->y0 > 100 * k, "no sign that offers the road"); if (!w) return;
        { const int64_t had = p->cash; DO_MID; check(p->works[0].linked && p->nroad == 1, "the sign does not link the fishery to the port"); check(p->cash < had && p->cash > 0, "the road took $%lld", (long long)(had - p->cash) / 100); } check(play_aim(p) == AIM_CANS, "the next thing is not the cans"); show(f, 60, .1f); tidy(&f, "linked"); check(said("Waitforyourfirstcans") != NULL && said("Nothingtodo:boatandtrucksworkalone") != NULL, "waiting for the first cans reads like a job"); check(said("Build") != NULL, "no Build button after the first road");
        // The same by hand, from the Build menu.
        go(LAND_ZANZIBAR, 1); show(f, 80, .1f); press(f, KEY_BUILD); show(f, 40, .1f); tidy(&f, "build"); check(said("Fishery") && said("Road") && said("needsafishery") && said("Crane"), "no build menu");
        w = said("Fishery"); if (!w) return; click(f, (w->x0 + w->x1) / 2, w->y0 - 20 * k); check(s->ui.plan == PLAN_CANNERY && s->ui.spots > 3 && did.go[2] > 0, "no good places for a fishery"); NEAR(s->ui.spot[0].x, s->ui.spot[0].z); tidy(&f, "places"); w = said("Bestplace"); check(w != NULL, "no sign over the best place"); if (!w) return;
        DO_MID; check(p->works[0].on && s->ui.tool == TOOL_NONE, "the sign does not place the fishery"); press(f, KEY_BUILD); show(f, 20, .1f); w = said("Road"); check(w != NULL, "no Road in the menu"); if (!w) return; click(f, (w->x0 + w->x1) / 2, w->y0 - 20 * k); check(s->ui.plan == PLAN_ROAD, "Road does nothing"); show(f, 40, .1f); tidy(&f, "road");
        // The first road under the pointer that meets another one, and one that does not.
        int joins = 0, ends = 0; for (int i = 0; i < 160 && !(joins && ends); i++) { f.x = f.w * (.15f + .05f * (float)(i % 14)); f.y = f.h * (.2f + .05f * (float)(i / 14)); show(f, 2, .06f); if (!s->ui.way.n || s->ui.way_why) continue; int j = 0, e = 0; for (int q = 0; q < nwords; q++) j |= strstr(words[q].text, "joinstheroad") != NULL, e |= strstr(words[q].text, "meetsnoroadyet") != NULL; if (!j && !e) continue; check(j == s->ui.way.joined, "the road says the wrong thing about where it ends"); ends |= e; if (j && !joins) { joins = 1; const float x = f.x, y = f.y; if (!ends) { joins = 0; ends |= e; if (i < 100) continue; joins = 1; } DO(f, x, y); check(p->works[0].linked, "the road joins and yet no lorry can go"); break; } }
        check(p->works[0].linked, "no road found with the mouse"); f.x = f.y = -1; show(f, 30, .1f); check(s->ui.tool == TOOL_NONE, "the menu stays open"); tidy(&f, "lorry"); WAIT(30 * TICK_HZ); show(f, 40, .1f); tidy(&f, "after 30 s");
        press(f, KEY_BUILD); show(f, 40, .1f); check(!said("Lorry") && !has("wheat") && !has("goesfirst"), "Build sells what should run by itself"); check(has("Boatscatchfish") && has("Shipsbuythem"), "it does not say how you make money"); press(f, KEY_BUILD); show(f, 40, .1f);
        { const Ship was = p->ship; const int32_t had = p->cans; p->ship = (Ship){.doing = ARRIVING, .t = 1200}; p->cans = 2600; show(f, 3, .1f); check(has("Ashipiscomingin:"), "it does not say that a ship is coming"); p->ship.doing = AWAY; p->cans = 0; show(f, 3, .1f); check(has("Comeswhen"), "it does not say what the ship waits for"); p->ship = was; p->cans = had; } // waiting must not look broken
        const uint32_t t = p->tick; press(f, KEY_PAUSE); { Input in = {.order = did.order}; g->tick(s, &in); } WAIT(100); check(p->speed == 0 && p->tick <= t + 1, "P does not stop the days"); show(f, 30, .1f); tidy(&f, "paused"); check(said("Paused") != NULL, "it does not say Paused"); }
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0); part = argc > 1 ? argv[1] : ""; g = game_api(); s = calloc(1, sizeof *s); r = calloc(1, sizeof *r); m.v = malloc(VCAP * sizeof *m.v); m.ix = malloc(ICAP * sizeof *m.ix); dice = 1;
    if (!strcmp(part, "worlds")) worlds(argc > 2 ? (uint32_t)atoi(argv[2]) : 0, argc > 3 ? (uint32_t)atoi(argv[3]) : 2); else if (!strcmp(part, "foot")) foot(); else if (!strcmp(part, "earth")) earth(); else if (!strcmp(part, "dig")) dig(); else if (!strcmp(part, "camera")) camera(); else if (!strcmp(part, "play")) play(); else if (!strcmp(part, "build")) build_menu(); else if (!strcmp(part, "names")) names(); else if (!strcmp(part, "abroad")) abroad(); else if (!strcmp(part, "menus")) menus(argc > 2 ? (uint32_t)atoi(argv[2]) : 0, argc > 3 ? (uint32_t)atoi(argv[3]) : LANDS); else { printf("which part?\n"); return 2; }
    if (fails) printf("%s: %d checks failed\n", part, fails); return fails > 0;
}

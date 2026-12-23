// Runs the world and player with Apple's memory checkers on.
#include "game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    const GameApi *g = game_api(); State *s = calloc(1, sizeof *s), *r = calloc(1, sizeof *r); static Mesh m; m.cap = VCAP; m.v = malloc(m.cap * sizeof(Vtx));
    g->init(s, 0); assert(g->build(s, &m) == 0); assert(m.nv < dyn_first(0) * 97 / 100); int houses = s->nblocks; assert(houses > 15);
    for (uint32_t i = 0; i < m.nv; i++) for (int k = 0; k < 3; k++) assert(isfinite(m.v[i].p[k]));
    uint32_t end = 0; for (uint32_t i = 0; i < m.nchunk; i++) { assert(m.chunk[i].first == end); end = m.chunk[i].first + m.chunk[i].count + m.chunk[i].dcount; } assert(end == m.water_first);
    // The drawn ground and the walked ground must be the same.
    for (uint32_t c = 0; c < m.nchunk - 1; c++) { const Vtx *v = m.v + m.chunk[c].first; float x = 0, y = 0, z = 0; for (int k = 0; k < 3; k++) x += v[k].p[0] / 3, y += v[k].p[1] / 3, z += v[k].p[2] / 3; if (fabsf(v[0].p[0] / CELL - roundf(v[0].p[0] / CELL)) < 1e-5f) assert(fabsf(ground_at(s, x, z) - y) < .01f); }
    srand(1); Input in = {0}; int inside = 0; memcpy(r, s, sizeof *s);
    static Input log[TICK_HZ * 600]; // ten minutes of button mashing
    for (int i = 0; i < TICK_HZ * 600; i++) {
        if (i % 40 == 0) in.keys = rand() & (K_FWD | K_LEFT | K_RIGHT | K_RUN | K_JUMP | (i % 4000 == 0 ? K_ADMIN : 0)) , in.yaw = (rand() % 100 - 50) * .0004f, in.pitch = (rand() % 100 - 50) * .0002f;
        if (i % 6000 == 0) g->place(s, 60 + rand() % 60, rand() % 80 - 40, 0, 0), g->place(r, s->player.pos[0], s->player.pos[2], 0, 0), log[i].keys = 0;
        log[i] = in; g->tick(s, &in); g->tick(r, &log[i]); const float *p = s->player.pos;
        assert(isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2])); if (p[1] <= ground_at(s, p[0], p[2]) - .02f) { Player *q = &s->player; printf("FAIL: tick %d under the ground at %.2f %.3f %.2f (ground %.3f), was %.2f %.3f %.2f, vy %.2f fly %u\n", i, p[0], p[1], p[2], ground_at(s, p[0], p[2]), q->prev[0], q->prev[1], q->prev[2], q->vy, q->fly); return 1; }
        for (int b = 0; b < s->nblocks && !s->player.fly; b++) { const Block *k = &s->blocks[b]; float dx = p[0] - k->x, dz = p[2] - k->z; inside += fabsf(dx * k->c + dz * k->s) < k->hw - .1f && fabsf(-dx * k->s + dz * k->c) < k->hd - .1f; }
    }
    assert(!memcmp(&s->player, &r->player, sizeof(Player))); // same inputs, same result
    if (inside) { printf("FAIL: %d ticks inside a house\n", inside); return 1; }
    // You can walk from the start, down the track, to the village.
    static const float way[][2] = {{22, 140}, {38, 116}, {66, 84}, {92, 40}, {98, 4}, {112, -30}, {116, -62}}; g->init(s, 0); g->build(s, &m);
    for (unsigned w = 0; w < 7; w++) { int t = 0; for (; t < TICK_HZ * 40; t++) { Player *p = &s->player; float dx = way[w][0] - p->pos[0], dz = way[w][1] - p->pos[2]; if (hypotf(dx, dz) < 2.5f) break; Input q = {K_FWD, remainderf(atan2f(dx, -dz) - p->yaw, 6.2831853f), 0}; g->tick(s, &q); }
        if (t == TICK_HZ * 40) { printf("FAIL: stuck before waypoint %u at %.1f %.1f %.1f\n", w, s->player.pos[0], s->player.pos[1], s->player.pos[2]); return 1; } }
    // Flying needs admin mode; sprint is faster than walking and lasts until W is released.
    { Input none = {0}, up = {K_JUMP, 0, 0}, adm = {K_ADMIN, 0, 0}, w = {K_FWD, 0, 0}, ws = {K_FWD | K_RUN, 0, 0}; Player *p = &s->player; float d[2];
      #define DOUBLE() for (int i = 0; i < 24; i++) g->tick(s, (i / 6) & 1 ? &none : &up)
      g->init(s, 0); DOUBLE(); assert(!p->fly); g->tick(s, &adm); g->tick(s, &none); for (int i = 0; i < 120; i++) g->tick(s, &none); DOUBLE(); assert(p->fly);
      Input down = {K_DOWN, 0, 0}; for (int i = 0; i < 600; i++) g->tick(s, &down); assert(!p->fly);
      for (int q = 0; q < 2; q++) { g->place(s, 92, 40, 0, 0); for (int i = 0; i < 60; i++) g->tick(s, &none); g->tick(s, q ? &ws : &w); float z = p->pos[2]; for (int i = 0; i < 120; i++) g->tick(s, &w); d[q] = z - p->pos[2]; }
      printf("one second: walk %.1f m, sprint %.1f m\n", d[0], d[1]); assert(d[0] > 6 && d[1] > 12); }
    // Sprinting downhill keeps your feet on the ground.
    { Player *p = &s->player; g->place(s, 22, 140, 2.6f, 0); Input ws = {K_FWD | K_RUN, 0, 0}, none = {0}; int air = 0; g->tick(s, &none); for (int i = 0; i < 240; i++) { g->tick(s, &ws); air += !p->grounded; } printf("airborne ticks running downhill: %d of 240\n", air); assert(air < 24); }
    // A reload from an older layout must not turn junk into admin powers.
    s->size = 1; s->player.admin = 77; g->init(s, 1); assert(!s->player.admin);
    // Digging: every metre of ground removed lands in the bag, and nothing else does.
    { g->init(s, 0); g->build(s, &m); Player *p = &s->player; static float before[BY * BRICK][60][60]; int X0 = 545, Z0 = 325; // around the tunnel
      for (int y = 0; y < BY * BRICK; y++) for (int z = 0; z < 60; z++) for (int x = 0; x < 60; x++) before[y][z][x] = solid_at(s, x + X0 - 400, y + DIG_Y0, z + Z0 - 400);
      g->place(s, 172, -22, .05f, -.12f); Input in = {K_DIG | K_FWD, 0, 0}; float z0 = p->pos[2];
      for (int i = 0; i < TICK_HZ * 40; i++) { in.pitch = -.45f + .65f * sinf(i * .02f) - p->pitch; g->tick(s, &in); if (i % 2) g->update(s, &m, i % 3); assert(p->pos[1] > DIG_Y0 && solid_at(s, p->pos[0], p->pos[1] + 1.5f, p->pos[2]) <= 0); }
      uint32_t bag = 0, gone = 0; for (int i = 0; i < NMAT; i++) bag += s->world.bag[i];
      for (int y = 0; y < BY * BRICK; y++) for (int z = 0; z < 60; z++) for (int x = 0; x < 60; x++) gone += before[y][z][x] > 0 && solid_at(s, x + X0 - 400, y + DIG_Y0, z + Z0 - 400) <= 0;
      printf("tunnel: %.0f m in 40 s, roof %.0f m thick, %u units dug, %u metres gone\n", z0 - p->pos[2], ground_at(s, p->pos[0], p->pos[2]) - p->pos[1], bag, gone); assert(bag > 50 && bag == gone); assert(ground_at(s, p->pos[0], p->pos[2]) - p->pos[1] > 4);
      // Every hole is drawn, and the drawn surface is the real one.
      assert(m.ndug > 0); for (uint32_t q = 0; q < m.ndug; q++) { Chunk c = m.col[m.dug[q]]; for (uint32_t i = c.first; i < c.first + c.count; i++) { const float *v = m.v[i].p; assert(isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2])); assert(fabsf(solid_at(s, v[0], v[1], v[2])) < .3f); } }
      // Reloading the code keeps the tunnel and the bag, and redraws the same land.
      World *w = malloc(sizeof *w); memcpy(w, &s->world, sizeof *w); uint32_t cols = m.ndug; g->init(s, 1); g->build(s, &m); assert(!memcmp(w, &s->world, sizeof *w)); assert(m.ndug == cols); free(w);
      // No digging under a house, a palm or the beach.
      uint64_t was = s->world.dug[0]; float down[3] = {0, -1, 0}, e1[3] = {s->blocks[0].x + s->blocks[0].hw + 1.0f, 0, s->blocks[0].z}, e2[3] = {s->props[5].x + .8f, 0, s->props[5].z}, e3[3] = {36, 0, 10};
      float *es[3] = {e1, e2, e3}; for (int i = 0; i < 3; i++) { es[i][1] = ground_at(s, es[i][0], es[i][2]) + 1.7f; assert(dig_strike(s, es[i], down, 1) == 0); assert(s->note); } assert(s->world.dug[0] == was);
      // Lots of digging must survive the mesh space filling up and swapping halves.
      int halves = 0; uint32_t h = m.half; for (int i = 0; i < 1500; i++) { float a = i * .37f, e[3] = {150 + 9 * cosf(a) * (i % 7), 0, 60 + 9 * sinf(a) * (i % 5)}; e[1] = ground_at(s, e[0], e[2]) + 1.5f - (i / 100) * .5f; dig_strike(s, e, down, 1.6f); g->update(s, &m, 0); if (m.half != h) halves++, h = m.half; }
      printf("1500 more strikes: %u columns, %u bricks, swapped halves %d times\n", m.ndug, s->world.nbricks, halves); assert(s->note != NOTE_FULL); }
    // Reload keeps you where you were.
    Player before = s->player; g->init(s, 1); assert(!memcmp(&before, &s->player, sizeof before));
    printf("ok: %u vertices, %d houses, hill-to-mine walk, 10 min random input, replay identical\n", m.nv, houses); return 0;
}

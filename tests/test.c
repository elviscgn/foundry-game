// Runs the world and player with Apple's memory checkers on.
#include "game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    const GameApi *g = game_api(); State *s = calloc(1, sizeof *s), *r = calloc(1, sizeof *r); Mesh m = {.cap = 3000000}; m.v = malloc(m.cap * sizeof(Vtx));
    g->init(s, 0); assert(g->build(s, &m) == 0); assert(m.nv < m.cap * 9 / 10); int houses = s->nblocks; assert(houses > 15);
    for (uint32_t i = 0; i < m.nv; i++) for (int k = 0; k < 3; k++) assert(isfinite(m.v[i].p[k]));
    uint32_t end = 0; for (uint32_t i = 0; i < m.nchunk; i++) { assert(m.chunk[i].first == end); end = m.chunk[i].first + m.chunk[i].count + m.chunk[i].dcount; } assert(end == m.water_first);
    // The drawn ground and the walked ground must be the same.
    for (uint32_t c = 0; c < m.nchunk - 1; c++) { const Vtx *v = m.v + m.chunk[c].first; float x = 0, y = 0, z = 0; for (int k = 0; k < 3; k++) x += v[k].p[0] / 3, y += v[k].p[1] / 3, z += v[k].p[2] / 3; if (fabsf(v[0].p[0] / CELL - roundf(v[0].p[0] / CELL)) < 1e-5f) assert(fabsf(ground_at(s, x, z) - y) < .01f); }
    srand(1); Input in = {0}; int inside = 0; memcpy(r, s, sizeof *s);
    static Input log[TICK_HZ * 600]; // ten minutes of button mashing
    for (int i = 0; i < TICK_HZ * 600; i++) {
        if (i % 40 == 0) in.keys = rand() & (K_FWD | K_LEFT | K_RIGHT | K_RUN | K_JUMP | (i % 4000 == 0 ? K_FLY : 0)) , in.yaw = (rand() % 100 - 50) * .0004f, in.pitch = (rand() % 100 - 50) * .0002f;
        if (i % 6000 == 0) g->place(s, 60 + rand() % 60, rand() % 80 - 40, 0, 0), g->place(r, s->player.pos[0], s->player.pos[2], 0, 0), log[i].keys = 0;
        log[i] = in; g->tick(s, &in); g->tick(r, &log[i]); const float *p = s->player.pos;
        assert(isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2])); assert(p[1] > ground_at(s, p[0], p[2]) - .02f);
        for (int b = 0; b < s->nblocks && !s->player.fly; b++) { const Block *k = &s->blocks[b]; float dx = p[0] - k->x, dz = p[2] - k->z; inside += fabsf(dx * k->c + dz * k->s) < k->hw - .1f && fabsf(-dx * k->s + dz * k->c) < k->hd - .1f; }
    }
    assert(!memcmp(&s->player, &r->player, sizeof(Player))); // same inputs, same result
    if (inside) { printf("FAIL: %d ticks inside a house\n", inside); return 1; }
    // You can walk from the start, down the track, to the village.
    static const float way[][2] = {{22, 140}, {38, 116}, {66, 84}, {92, 40}, {98, 4}, {112, -30}, {116, -62}}; g->init(s, 0); g->build(s, &m);
    for (unsigned w = 0; w < 7; w++) { int t = 0; for (; t < TICK_HZ * 40; t++) { Player *p = &s->player; float dx = way[w][0] - p->pos[0], dz = way[w][1] - p->pos[2]; if (hypotf(dx, dz) < 2.5f) break; Input q = {K_FWD, remainderf(atan2f(dx, -dz) - p->yaw, 6.2831853f), 0}; g->tick(s, &q); }
        if (t == TICK_HZ * 40) { printf("FAIL: stuck before waypoint %u at %.1f %.1f %.1f\n", w, s->player.pos[0], s->player.pos[1], s->player.pos[2]); return 1; } }
    // Reload keeps you where you were.
    Player before = s->player; g->init(s, 1); assert(!memcmp(&before, &s->player, sizeof before));
    printf("ok: %u vertices, %d houses, hill-to-mine walk, 10 min random input, replay identical\n", m.nv, houses); return 0;
}

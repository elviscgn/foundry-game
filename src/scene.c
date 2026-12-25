// What a camera sees: which land patches at which detail, and which copies of which models.
#include "game.h"
#include "noise.h"
#include "models.h"
#include <string.h>

void scene_patch(State *s, int a, int b) { // measured when the land changes: how tall this patch is, and what simplifying it would cost
    int i0 = a * PATCH, j0 = b * PATCH; float lo = 1e9f, hi = -1e9f;
    for (int j = 0; j <= PATCH; j++) for (int i = 0; i <= PATCH; i++) { float h = s->h[j0 + j][i0 + i]; lo = fminf(lo, h); hi = fmaxf(hi, h); }
    s->peak[b][a] = hi; s->err[b][a][0] = 0;
    for (int l = 1; l < NLOD; l++) {
        int k = 1 << l; float worst = 0;
        for (int j = 0; j < PATCH; j++) for (int i = 0; i < PATCH; i++) {
            int i1 = i / k * k, j1 = j / k * k; float u = (float)(i - i1) / k, v = (float)(j - j1) / k, *q = &s->h[j0 + j1][i0 + i1], *r = &s->h[j0 + j1 + k][i0 + i1];
            float at = mixf(mixf(q[0], q[k], u), mixf(r[0], r[k], u), v), is = s->h[j0 + j][i0 + i], e = fabsf(is - at); if ((is > 0) != (at > 0)) e = fmaxf(e, .5f); // keep the shoreline
            worst = fmaxf(worst, e);
        }
        s->err[b][a][l] = worst;
    }
    for (uint32_t n = s->cell[b * NPATCH + a]; n < s->cell[b * NPATCH + a + 1]; n++) hi = fmaxf(hi, s->inst[n].p[1] + 34);
    s->low[b][a] = lo - 1; s->high[b][a] = hi + 1;
}
void scene_ready(State *s) { for (int b = 0; b < NPATCH; b++) for (int a = 0; a < NPATCH; a++) scene_patch(s, a, b); }

static int visible(const Eye *e, const float lo[3], const float hi[3]) {
    for (int i = 0; i < e->planes; i++) { const float *p = e->plane[i]; if (p[0] * (p[0] > 0 ? hi[0] : lo[0]) + p[1] * (p[1] > 0 ? hi[1] : lo[1]) + p[2] * (p[2] > 0 ? hi[2] : lo[2]) + p[3] < 0) return 0; }
    return 1;
}

void scene_see(const State *s, const Mesh *m, const Eye *e, uint32_t *list, uint32_t first, Scene *out) {
    static uint16_t seen[NPATCH * NPATCH + 1]; static uint8_t level[MAX_INST]; // scratch, only valid inside this call
    uint32_t nseen = 0, at = first, count[MODELS][MLOD], start[MODELS][MLOD]; memset(count, 0, sizeof count); out->ndraw = 0;
    uint8_t lod[NPATCH * NPATCH]; const float R = PATCH * CELL;
    for (int b = 0; b < NPATCH; b++) for (int a = 0; a < NPATCH; a++) {
        int q = b * NPATCH + a; float lo[3] = {a * R - WORLD / 2 - 5, s->low[b][a], b * R - WORLD / 2 - 5}, hi[3] = {lo[0] + R + 10, s->high[b][a], lo[2] + R + 10}; lod[q] = 255;
        if (!visible(e, lo, hi)) continue;
        seen[nseen++] = (uint16_t)q; if (s->peak[b][a] < -.3f) continue; // under water: the sea hides it
        float dx = fmaxf(fmaxf(lo[0] - e->eye[0], e->eye[0] - hi[0]), 0), dy = fmaxf(fmaxf(lo[1] - e->eye[1], e->eye[1] - hi[1]), 0), dz = fmaxf(fmaxf(lo[2] - e->eye[2], e->eye[2] - hi[2]), 0), d = sqrtf(dx * dx + dy * dy + dz * dz);
        int l = 0; if (e->shadow) l = e->shadow == 2 ? 1 : 0; else while (l + 1 < NLOD && s->err[b][a][l + 1] * 1500 * e->zoom < 1.1f * d) l++;
        lod[q] = s->opened[b][a] ? NLOD : (uint8_t)l;
    }
    for (int l = 0; l <= NLOD; l++) { Span *o = l < NLOD ? &out->patch[l] : &out->dug; o->first = at; for (uint32_t i = 0; i < nseen; i++) if (lod[seen[i]] == l) list[at++] = seen[i]; o->count = at - o->first; }
    // Copies: pick a level of detail for each, then list them grouped by model and level.
    seen[nseen++] = NPATCH * NPATCH; const uint32_t more[2][2] = {{BUILT_0, BUILT_0 + s->nbuilt}, {m->mover_0, m->mover_0 + (e->shadow ? 0 : m->movers)}}; // what you built, and what moves: it casts no shadow, because one picture of the shadows is kept for a long time
    const float z2 = 1 / (e->zoom * e->zoom); float half[2]; const int plan = !e->shadow && live_plan(s, half); const float *at_ = s->ui.ghost, turn_c = plan ? cosf(at_[2]) : 1, turn_s = plan ? sinf(at_[2]) : 0;
    for (uint32_t i = 0; i < nseen + 2; i++) for (uint32_t n = i < nseen ? s->cell[seen[i]] : more[i - nseen][0], to = i < nseen ? s->cell[seen[i] + 1] : more[i - nseen][1]; n < to; n++) {
        const Inst *k = &s->inst[n]; const Model *o = &m->model[s->what[n]]; int l = 0;
        if (e->folded && k->b >> 31) { level[n] = MLOD; continue; }
        if (e->clear > 0 && is_plant(s->what[n])) { float dx = k->p[0] - e->eye[0], dz = k->p[2] - e->eye[2], r = e->clear + o->r; if (dx * dx + dz * dz < r * r && e->eye[1] < k->p[1] + o->top * k->h + 3) { level[n] = MLOD; continue; } } // no leaves in your face when looking from above
        if (plan && is_plant(s->what[n])) { const float dx = k->p[0] - at_[0], dz = k->p[2] - at_[1]; if (fabsf(dx * turn_c + dz * turn_s) < half[0] + 2.5f && fabsf(dz * turn_c - dx * turn_s) < half[1] + 2.5f) { level[n] = MLOD; continue; } } // they will be gone when it is built
        if (e->shadow == 2) { l = o->cast; while (l && !o->lod[l].count) l--; } else { float dx = k->p[0] - e->eye[0], dy = k->p[1] - e->eye[1], dz = k->p[2] - e->eye[2], d = (dx * dx + dy * dy + dz * dz) * z2; if (e->shadow) d *= 1.5f; while (l < MLOD && d > o->far[l] * o->far[l]) l++; if (e->shadow && l < o->cast - 2) l = o->cast - 2; }
        if (l < MLOD && (!o->lod[l].count || (e->shadow && o->far[0] > 1e8f))) l = MLOD; // clouds and far islands cast no shadow
        level[n] = (uint8_t)l; if (l < MLOD) count[s->what[n]][l]++;
    }
    for (uint32_t q = 0; q < m->nmodel; q++) for (uint32_t l = 0; l < MLOD; l++) { start[q][l] = at; if (count[q][l]) out->draw[out->ndraw++] = (Draw){q, l, at, count[q][l]}; at += count[q][l]; }
    for (uint32_t i = 0; i < nseen + 2; i++) for (uint32_t n = i < nseen ? s->cell[seen[i]] : more[i - nseen][0], to = i < nseen ? s->cell[seen[i] + 1] : more[i - nseen][1]; n < to; n++) if (level[n] < MLOD) list[start[s->what[n]][level[n]]++] = n;
    out->used = at - first;
}

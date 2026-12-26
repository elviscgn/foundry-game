// ---- roads you draw yourself. Part of lay.c ----
void lay_gate(const Works *w, float back, float *x, float *z) { local(w->turn, w->x, w->z, 0, YARD_Z + back, x, z); }
int lay_grab(const State *s, float x, float z, float *px, float *pz, int *who) { // what a road that starts or ends here holds on to: a gate, another road, the port, or nothing
    const Play *p = &s->world.play; float best = 17; *who = -1; *px = x; *pz = z;
    for (int k = 0; k < WORKS; k++) { const Works *w = &p->works[k]; if (!w->on || w->size == SCHOOL) continue; const Lot l = works_lot(w); float gx, gz; lay_gate(w, 0, &gx, &gz); const float d = off_lot(&l, x, z) < 1 ? 0 : hyp(gx - x, gz - z); if (d < best) best = d, *who = k, *px = gx, *pz = gz; }
    if (*who >= 0) return END_GATE; const Near n = near_road(s, x, z, 7); if (n.way >= 0) { *px = n.x; *pz = n.z; return END_ROAD; }
    if (quay_out(s, x, z) < 4) { float hx, hz; quay_at(s, -8.1f, 53, &hx, &hz); const Near q = near_road(s, hx, hz, 9); *px = q.way >= 0 ? q.x : hx; *pz = q.way >= 0 ? q.z : hz; return END_PORT; } return END_OPEN;
}
float lay_long(const Road *r) { float m = 0; for (int i = 1; i < r->n; i++) m += hyp(r->x[i] - r->x[i - 1], r->z[i] - r->z[i - 1]); return m; }
int lay_tail(const Play *p, int n) { // the older roads grew click by click: the piece that goes on where this one ends, -1: none
    const Road *a = &p->road[n]; if (a->works < WORKS && a->n) for (int i = 0; i < (int)p->nroad; i++) { const Road *b = &p->road[i]; if (i != n && b->n && b->works == a->works && !(b->joined & ROAD_DRAWN) && hyp(b->x[0] - a->x[a->n - 1], b->z[0] - a->z[a->n - 1]) < 1) return i; } return -1;
}
int lay_which(const State *s, float x, float z) { // which of the roads you built lies here, -1: none
    const Play *p = &s->world.play; int at = -1; float best = HW + 2.5f, t; for (uint32_t i = 0; i < p->nroad; i++) for (int e = 0; e + 1 < p->road[i].n; e++) { const float d = to_piece(p->road[i].x, p->road[i].z, e, x, z, &t); if (d < best) best = d, at = (int)i; } return at;
}
static int buildable(const State *s, const Road *out, const uint8_t ends[2], const int who[2], int track, uint8_t bad[ROADP]) { // can a road or track lie here? If not, bad says where
    const Play *p = &s->world.play; const float *x = out->x, *z = out->z; const int c = out->n; int why = 0;
    const Rail *line = &s->world.trade.rail; const Lot rail = rail_lot(line); static uint8_t sure[ROADP]; for (int i = 0; i < c; i++) { int no = fabsf(x[i]) > WORLD / 2 - 40 || fabsf(z[i]) > WORLD / 2 - 40 ? SITE_FAR : high(s, x[i], z[i]) < .7f ? SITE_WET : quay_out(s, x[i], z[i]) < 0 && -((x[i] - s->town.port.x) * s->town.port.ox + (z[i] - s->town.port.z) * s->town.port.oz) < s->town.port.deep - 18 ? /* the back of the yard is for trucks, the quay is not */ SITE_TAKEN : 0; if (no != SITE_FAR && near_road(s, x[i], z[i], 0).way >= 0) no = 0; /* there is a road already: nothing can be in its way */ const int over = near_road(s, x[i], z[i], 0).way >= 0, by0 = ends[0] == END_GATE && i < 4, by1 = ends[1] == END_GATE && i > c - 5;
        for (int k = 0; !no && !over && k < WORKS; k++) if (p->works[k].on && !(by0 && k == who[0]) && !(by1 && k == who[1])) { const Lot l = works_lot(&p->works[k]); if (off_lot(&l, x[i], z[i]) < HW) no = SITE_TAKEN; }
        if (!no && !over && !by0 && !by1 && off_built(s, x[i], z[i]) < HW) no = SITE_TAKEN; if (!no && !track && line->on && off_lot(&rail, x[i], z[i]) < HW) no = SITE_TAKEN;
        for (int k = 0; !no && !over && !by0 && !by1 && k < s->nblocks; k++) if (within(&s->blocks[k], x[i], z[i], HW + .4f)) no = SITE_TAKEN; sure[i] = (uint8_t)no; if (no && !why) why = no; }
    for (int i = 0; i < c; i++) { bad[i] = 0; for (int q = i - 1; q <= i + 1; q++) if (q >= 0 && q < c && sure[q]) bad[i] = sure[q]; } return why;
}
static int trace_hand(const State *s, const Road *hand, Road *out, float *metres, uint8_t bad[ROADP], uint8_t ends[2], int track) { // the road along the line your hand drew. No detours: where it can't be built, bad says why
    static float px[ROADP + 8], pz[ROADP + 8]; const Play *p = &s->world.play; const int n = hand->n; float at[2][2]; int who[2]; memset(out, 0, sizeof *out); memset(bad, 0, ROADP); out->works = WORKS; *metres = 0; ends[0] = ends[1] = END_OPEN; if (n < 2 || n > ROADP) return SITE_ROAD;
    for (int e = 0; e < 2; e++) ends[e] = (uint8_t)(track ? track_grab : lay_grab)(s, hand->x[e ? n - 1 : 0], hand->z[e ? n - 1 : 0], &at[e][0], &at[e][1], &who[e]);
    if (ends[1] == END_GATE && ends[0] == END_GATE && who[0] == who[1]) return SITE_ROAD; const int turn = ends[1] == END_GATE && ends[0] != END_GATE; // a road begins at a gate, if there is one
    if (turn) { const uint8_t k = ends[0]; ends[0] = ends[1]; ends[1] = k; const int w = who[0]; who[0] = who[1]; who[1] = w; for (int i = 0; i < 2; i++) { const float q = at[0][i]; at[0][i] = at[1][i]; at[1][i] = q; } }
    if (track) {
        out->works = ends[0] == END_GATE ? who[0] : ends[0] == END_PORT ? QUAY_END : FREE_END;
        out->joined = ends[1] == END_GATE ? who[1] : ends[1] == END_PORT ? QUAY_END : FREE_END;
    }
    #define HAND(i) (turn ? n - 1 - (i) : (i))
    int a = 0, b = n - 1; for (int e = 0; e < 2; e++) { const Lot l = ends[e] == END_GATE ? works_lot(&p->works[who[e]]) : (Lot){0}; const float keep = ends[e] == END_GATE ? 15 : ends[e] ? 6 : 1; while (a <= b) { const int i = HAND(e ? b : a); if (hyp(hand->x[i] - at[e][0], hand->z[i] - at[e][1]) >= keep && (ends[e] != END_GATE || off_lot(&l, hand->x[i], hand->z[i]) > HW + 2) && (ends[e] != END_PORT || quay_out(s, hand->x[i], hand->z[i]) > HW + 3)) break; if (e) b--; else a++; } }
    int m = 0; px[m] = at[0][0]; pz[m++] = at[0][1]; if (ends[0] == END_GATE) lay_gate(&p->works[who[0]], 9, &px[m], &pz[m]), m++, out->works = (uint8_t)who[0];
    for (int i = a; i <= b && m < ROADP + 5; i++) px[m] = hand->x[HAND(i)], pz[m++] = hand->z[HAND(i)]; if (ends[1] == END_GATE) lay_gate(&p->works[who[1]], 9, &px[m], &pz[m]), m++; px[m] = at[1][0]; pz[m++] = at[1][1];
    if (track) { // round curves, as wide as there is room for
        static const float WIDE[4] = {34, 24, 16, 10}; static Road one, kept; static uint8_t no[ROADP]; int first = -1, tried = 0;
        for (int q = 0; q < 4; q++) {
            float dir[2][2] = {{0}}, ox[2] = {px[0], px[m - 1]}, oz[2] = {pz[0], pz[m - 1]};
            for (int e = 0; e < 2; e++) { const int end = e ? m - 1 : 0; if (ends[e] == END_GATE) { const Works *w = &p->works[who[e]]; float gx, gz; lay_gate(w, 10, &gx, &gz); const float l = hyp(gx - ox[e], gz - oz[e]) + .001f; dir[e][0] = (gx - ox[e]) / l; dir[e][1] = (gz - oz[e]) / l; }
                else if (ends[e] == END_ROAD) { int i = end; float l = 0; while (l < 26 && (e ? i > 0 : i < m - 1)) { const int k = e ? i - 1 : i + 1; l += hyp(px[k] - px[i], pz[k] - pz[i]); i = k; } peel(s, -1, &px[end], &pz[end], px[i], pz[i], WIDE[q], dir[e]); } }
            one = *out; const int fits = curve(px, pz, m, dir, WIDE[q], &one); px[0] = ox[0]; pz[0] = oz[0]; px[m - 1] = ox[1]; pz[m - 1] = oz[1]; if (!fits) continue;
            const int why = buildable(s, &one, ends, who, 1, no); if (!tried++ || !why) first = why, kept = one, memcpy(bad, no, ROADP); if (!why) break;
        }
        if (first == 0) { *out = kept; *metres = lay_long(out); return *metres < 10 ? SITE_ROAD : SITE_OK; } memset(bad, 0, ROADP);
    }
    float *x = out->x, *z = out->z, left = 0; int c = 0, far = 0; x[c] = px[0]; z[c++] = pz[0]; // even steps, then the shake of the hand goes out of it
    for (int i = 0; i + 1 < m && !far; i++) { const float dx = px[i + 1] - px[i], dz = pz[i + 1] - pz[i], l = hyp(dx, dz); if (l < .01f) continue; float d = 4 - left; for (; d <= l; d += 4) { if (c >= ROADP - 1) { far = 1; break; } x[c] = px[i] + dx * d / l; z[c++] = pz[i] + dz * d / l; } left = l - (d - 4); }
    if (!far && (left > 1.5f || c < 2)) x[c] = px[m - 1], z[c++] = pz[m - 1]; const int h0 = ends[0] == END_GATE ? 3 : 1, h1 = ends[1] == END_GATE ? 3 : 1;
    for (int q = 0; q < 14; q++) { float ox = x[0], oz = z[0]; for (int i = 1; i < c - 1; i++) { const float tx = x[i], tz = z[i]; if (i >= h0 && i < c - h1) { x[i] = .4f * tx + .3f * (ox + x[i + 1]); z[i] = .4f * tz + .3f * (oz + z[i + 1]); } ox = tx; oz = tz; } }
    out->n = (uint16_t)c; if (!track) out->joined = ROAD_JOINED | ROAD_DRAWN; *metres = lay_long(out); int why = far ? SITE_FAR : *metres < 10 ? SITE_ROAD : SITE_OK;
    const int no = buildable(s, out, ends, who, track, bad); if (!why) why = no;
    if (!track && ends[1] == END_OPEN) for (int i = 4; i < c - 2; i++) if (near_road(s, x[i], z[i], 0).way >= 0) ends[1] = END_OVER; // it crosses one on its way
    return why;
    #undef HAND
}
int lay_draw(const State *s, const Road *hand, Road *out, float *metres, uint8_t bad[ROADP], uint8_t ends[2]) {
    return trace_hand(s, hand, out, metres, bad, ends, 0);
}
int track_draw(const State *s, const Road *hand, Road *out, float *metres, uint8_t *bad, uint8_t *ends) {
    return trace_hand(s, hand, out, metres, bad, ends, 1);
}
static void junctions(State *s, int me) { // a road you drew may cross others on its way: trucks can turn there
    Town *t = &s->town; const Way *a = &t->way[me]; for (int k = 0; k < t->nway; k++) { const Way *b = &t->way[k]; if (k == me || b->n < 2) continue; float best = 1e9f; int at = -1;
        for (int i = 0; i <= a->n; i++) { float d = 1e9f, f; if (i < a->n) for (int e = 0; e + 1 < b->n; e++) if (!b->air[e] && fabsf(b->x[e] - a->x[i]) < 40 && fabsf(b->z[e] - a->z[i]) < 40) d = fminf(d, to_piece(b->x, b->z, e, a->x[i], a->z[i], &f)); if (d < 4) { if (d < best) best = d, at = i; continue; } // past the nearest spot of this meeting
            if (at >= 0) { int near = 0; for (int c = 0; c < t->ncross; c++) near |= hyp(t->cross[c].x - a->x[at], t->cross[c].z - a->z[at]) < 3; if (!near && t->ncross < 96) t->cross[t->ncross++] = (Cross){a->x[at], a->z[at], 5.6f}; } best = 1e9f; at = -1; } }
}

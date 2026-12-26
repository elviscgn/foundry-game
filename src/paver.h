// ---- drawing a road by hand, and the card of one you clicked. Part of desk.c ----
static void sending(Pen *p) { // the line you drew goes to the world, four points at a time. What has arrived there says what comes next
    Ui *u = p->u; const Play *c = &p->s->world.play; if (!u->sending) return; const Railway *net = &p->s->world.railway;
    if (++u->stuck > 600 || (u->rail_send ? net->revision >= u->sending || net->count >= SECTIONS : c->nroad >= u->sending || c->nroad >= ROADS)) { u->sending = u->stuck = 0; u->hand.n = u->way.n = 0; if (u->plan == PLAN_ROAD && (u->works >= WORKS || !c->works[u->works].linked)) u->works = (uint32_t)loose(c); return; } // linked just now: the tool closes by itself
    const Road *r = u->rail_send ? &net->hand : &c->road[c->nroad], *h = &u->hand; int at = r->n; if (at >= h->n || at % 4) at = 0; for (int i = 0; i < at; i++) if (r->x[i] != h->x[i] || r->z[i] != h->z[i]) at = 0;
    Order o = {.what = u->rail_send ? DO_TRACK : DO_DRAW}; float *q[4] = {&o.x, &o.z, &o.u, &o.v}; const int n = h->n - at < 4 ? h->n - at : 4; for (int i = 0; i < n; i++) *q[i] = (float)((uint32_t)(h->x[at + i] + 2048) << 12 | (uint32_t)(h->z[at + i] + 2048)); o.who = (uint32_t)at | (uint32_t)n << 16 | (at + n == h->n ? 1u << 31 : 0); if (!p->d->order.what) p->d->order = o;
}
static void spot(Road *h, float x, float z) { x = clampf(roundf(x), -2040, 2040); z = clampf(roundf(z), -2040, 2040); if (h->n < ROADP / 2 && (!h->n || h->x[h->n - 1] != x || h->z[h->n - 1] != z)) h->x[h->n] = x, h->z[h->n++] = z; } // whole metres: that is how it travels
static void drawing(Pen *p, int ok, const float hit[3], float y) { // press, drag the road where you want it, let go. It goes exactly there
    static const char *const WHY[] = {"", "Water in the way", "Too steep here", "Something is in the way", "Drag it further", "Draw a shorter section"}, *const TO[] = {"meets no road yet", "joins the road", "reaches the port", "reaches the gate", "crosses a road"};
    const State *s = p->s; const Play *c = &s->world.play; Ui *u = p->u; const Face *f = p->f; const float k = p->k; char m[32], t[128];
    const int track = u->plan == PLAN_RAIL;
    const Railway *net = &s->world.railway;
    if (track) u->works = WORKS;
    if (u->works < WORKS && c->works[u->works].linked) { u->tool = TOOL_NONE; u->plan = PLAN_NONE; u->drew = 0; return; } // the trucks can go: watch them
    if (!track && u->works >= WORKS) u->works = (uint32_t)loose(c); p->d->hot |= HOT_PAINT; Road *h = &u->hand; const char *what = track ? "Drag track between gates, tracks and the port · Click a section to remove" : "Press at a gate or a road, and drag"; const int who = (int)u->works;
    const int there = u->works < WORKS && !u->drew && !u->sending && link(p, who);
    if (there) { const double cost = (double)u->way_long * COST_ROAD; const int64_t had = c->cash; snprintf(t, sizeof t, "Draw it for me · %s", dollars(m, cost)); const float w = wide(p, F_BIG, 16, t) + 36 * k, x = f->w / 2 - w / 2; const int plain = p->plain; p->plain = 0; const int deep = p->deep; p->deep = 0; if (over(p, x, y - 108 * k, x + w, y - 70 * k)) ok = 0; if (button(p, W_ROAD, x, y - 108 * k, x + w, y - 70 * k, cost > had ? B_OFF : B_QUIET, 16, t)) { p->d->order = to_port(s, who); p->deep = deep; p->plain = plain; return; } p->deep = deep; p->plain = plain; }
    if (u->works < WORKS) { snprintf(t, sizeof t, "Press at the %s’s gate and drag to the port", KIND[c->works[who].size].low); what = t; }
    if (u->sending) { asks(p, y, "Building it"); return; }
    if (track && u->remove_track) { // drag, or click something else, and the question goes away
        const float mid = f->w/2;
        const int deep = p->deep; p->deep = 0; const int on = over(p,mid-190*k,y-82*k,mid+190*k,y+20*k); p->deep = deep;
        if (ok && !on && (f->held || (f->click && track_which(s,hit[0],hit[2])+1 != (int)u->remove_track))) u->remove_track = 0;
    }
    if (track && u->remove_track) {
        const uint32_t j = u->remove_track-1;
        if (j < net->count + !!s->world.trade.rail.on) {
            const int64_t refund = j < net->count ? net->paid[j] : (int64_t)(s->track.len*COST_TRACK);
            snprintf(t,sizeof t,"Remove track · get %s",dollars(m,(double)refund));
            const float mid = f->w/2; const int deep = p->deep; p->deep = 0; // they lie on the card: they have to hear the mouse
            if (button(p,W_PANEL+2,mid-190*k,y-82*k,mid+70*k,y-38*k,B_GO,16,t)) {
                order(p,DO_UNTRACK,j,0,0,0,0);
                u->remove_track = 0;
            }
            if (button(p,W_PANEL+3,mid+80*k,y-82*k,mid+190*k,y-38*k,B_QUIET,16,"Keep")) u->remove_track = 0;
            p->deep = deep;
            asks(p,y,"Removing this section can interrupt deliveries");
            return;
        }
        u->remove_track = 0;
    }
    if (!track && (c->nroad >= ROADS || s->town.nway >= WAYS)) { asks(p, y, "That was the last road. Remove one first"); return; }
    float x, z; int which; const int under = ok ? (track ? track_which : lay_which)(s, hit[0], hit[2]) : -1;
    if (f->click) { u->drew = 0; if (under >= 0) { if (track) { u->remove_track = (uint32_t)under + 1; u->way.n = 0; return; } u->look = (uint32_t)desk_road_look(under); u->tool = TOOL_NONE; u->plan = PLAN_NONE; return; } }
    if (track && net->count >= SECTIONS) { asks(p,y,"Click a section to remove it before drawing more"); return; }
    if (!u->drew && u->works < WORKS) { lay_gate(&c->works[who], 0, &x, &z); p->d->mark[0] = x; p->d->mark[1] = z; p->d->mark[2] = 12; p->d->mark[3] = 1; } // the ring waits at the gate
    if (!u->drew) { if (ok) { const int end = (track ? track_grab : lay_grab)(s, hit[0], hit[2], &x, &z, &which); if (end || u->works >= WORKS) p->d->mark[0] = x, p->d->mark[1] = z, p->d->mark[2] = end ? 7 : 3, p->d->mark[3] = 1; // the ring jumps to what the road would hold on to
            if (f->held) { h->n = 0; spot(h, hit[0], hit[2]); u->drew = 1; u->rest = 0; u->way.n = 0; u->sought[0] = 1e9f; } else if (under >= 0) tip(p, "Drag to go on from here, or click to remove"); else if (end == END_GATE) tip(p, "Start here"); else if (track && end == END_PORT) tip(p,"Port"); }
        if (u->rest > 0) { u->rest -= f->dt; if (u->stuck < 6) what = WHY[u->stuck]; else what = "Not enough money for this section"; } asks(p, y, what); return; }
    if (ok && (f->held || f->drop)) { for (int i = 0; i + 3 < h->n; i++) if (hyp(h->x[i] - hit[0], h->z[i] - hit[2]) < 7) { h->n = (uint16_t)(i + 1); break; } // back along the line takes it away again
        const float lx = h->x[h->n - 1], lz = h->z[h->n - 1], l = hyp(hit[0] - lx, hit[2] - lz); const int n = (int)(l / 8); for (int i = 1; i <= n; i++) spot(h, lx + (hit[0] - lx) * 8 * (float)i / l, lz + (hit[2] - lz) * 8 * (float)i / l);
        if (hyp(hit[0] - u->sought[0], hit[2] - u->sought[1]) > .7f || f->drop) { u->sought[0] = hit[0]; u->sought[1] = hit[2]; static Road all; all = *h; spot(&all, hit[0], hit[2]); u->way_why = (track ? track_draw : lay_draw)(s, &all, &u->way, &u->way_long, u->bad, u->ends); if (f->drop) *h = all; } }
    const double cost = (double)u->way_long * (track ? COST_TRACK : COST_ROAD); const int poor = cost > (double)c->cash, end = u->ends[1];
    if (ok && u->way.n > 1) { if (u->way_why) tip(p, WHY[u->way_why]); else { char far[64]; snprintf(far, sizeof far, "%.0f m · %s · %s", u->way_long, dollars(m, cost), poor ? "too much" : track && end == END_OPEN ? "open end" : track && end == END_ROAD ? "joins track" : TO[end]); tip(p, far); } }
    if (f->drop || !f->held) u->link = 0; // the way there has to be looked up again
    if (f->drop) { u->drew = 0; if (u->way_why || poor || !ok) u->way.n = 0; if (u->way_why || poor) u->rest = 3, u->stuck = u->way_why ? (uint32_t)u->way_why : 6; if (ok && u->way.n > 1 && !u->way_why && !poor) u->rail_send = track, u->sending = track ? net->revision + 1 : c->nroad + 1, u->stuck = 0; else if (poor && !u->way_why) order(p, DO_SHORT, (uint32_t)(int64_t)cost, 0, 0, 0, 0), u->way.n = 0; }
    else if (!f->held) u->drew = 0, u->way.n = 0;
    asks(p, y, u->way_why && u->way.n > 1 ? "Red can’t be built. Go around it, or back up" : "Let go to build it. Go back to undo");
}
static int roadside(Pen *p) { // the road you clicked: how long it is, and how to get rid of it
    Ui *u = p->u; const State *s = p->s; const Play *c = &s->world.play; const int n = (int)u->look - desk_road_look(0); if (n < 0) return 0; if (n >= (int)c->nroad || u->tool != TOOL_NONE) { u->look = 0; return 1; }
    const Road *r = &c->road[n]; const float k = p->k, was = p->a, x = p->f->w - 334 * k, far0 = lay_long(r); float far = far0; for (int e = n, i = 0; i < 8 && (e = lay_tail(c, e)) >= 0; i++) far += lay_long(&c->road[e]); float y = 130 * k; char a[32], m[96]; p->a *= ease(&u->warm[W_PANEL], 1, 10, p->f->dt); const int at = card(p, x - 20 * k, 92 * k, p->f->w - 20 * k, 300 * k, 18); say(p, F_BIG, 24, x, y, LEFT, TEXT, 1, "Road");
    { const float cx = p->f->w - 46 * k, cy = y - 9 * k; const int in = over(p, cx - 22 * k, cy - 22 * k, cx + 22 * k, cy + 22 * k); disc(p, cx, cy, (15 + warm(p, W_PANEL + 1, in)) * k, 0, INSET, 1); icon(p, I_CLOSE, cx, cy, 13, TEXT, 1, 1); if ((in && p->f->click) || p->f->key == KEY_ESC) { u->look = 0; p->a = was; return 1; } }
    int zone = 0; for (int i = 0; i < ZONES; i++) zone |= c->zone[i].on && c->zone[i].road == n; y += 24 * k; say(p, F_TEXT, 15, x, y, LEFT, FAINT, 1, zone ? "%.0f metres. Your industrial zone stands on it" : "%.0f metres. You get back all it cost", (double)far);
    y += 46 * k; if (!zone) { snprintf(m, sizeof m, "Remove it · get %s", dollars(a, (double)(int64_t)(far * COST_ROAD))); if (button(p, W_PANEL + 2, x, y - 24 * k, x + 294 * k, y + 20 * k, B_GO, 18, m)) { order(p, DO_UNROAD, (uint32_t)n, 0, 0, 0, 0); u->look = 0; u->link = 0; } }
    y += 52 * k; if (button(p, W_PANEL + 3, x, y - 24 * k, x + 294 * k, y + 20 * k, B_QUIET, 18, "Draw a road")) { u->look = 0; desk_plan(p, PLAN_ROAD); }
    card_to(p, at, y + 38 * k); p->a = was; return 1;
}

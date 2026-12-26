// Part of lay.c. Keep track routing separate from the roads the trucks use.
static int nearest_section(const State *s, float x, float z, float *px, float *pz, float best) {
    const Railway *net = &s->world.railway;
    int found = -1;
    for (int j = 0; j < (int)net->count + !!s->world.trade.rail.on; j++) {
        const Road *r = &net->line[j];
        const int old = j == (int)net->count;
        const float *X = old ? s->track.x : r->x, *Z = old ? s->track.z : r->z;
        const int n = old ? s->track.n : r->n;
        for (int i = 1; i < n; i++) {
            float f;
            const float d = to_piece(X,Z,i-1,x,z,&f);
            if (d >= best) continue;
            best = d; found = j;
            *px = mixf(X[i-1],X[i],f); *pz = mixf(Z[i-1],Z[i],f);
        }
    }
    return found;
}
int track_which(const State *s, float x, float z) {
    float a,b;
    return nearest_section(s,x,z,&a,&b,5);
}
int track_grab(const State *s, float x, float z, float *px, float *pz, int *who) {
    *who = -1; *px = x; *pz = z;
    float best = 17;
    for (int k = 0; k < WORKS; k++) {
        const Works *w = &s->world.play.works[k];
        if (!w->on || on_foot(w->size)) continue;
        float a,b; lay_gate(w,0,&a,&b);
        const Lot lot = works_lot(w);
        const float d = off_lot(&lot,x,z) <= 0 ? 0 : hyp(a-x,b-z);
        if (d < best) best = d, *who = k, *px = a, *pz = b;
    }
    if (*who >= 0) return END_GATE;
    if (nearest_section(s,x,z,px,pz,8) >= 0) return END_ROAD;
    quay_at(s, 34, s->town.port.deep-6, px,pz);
    if (quay_out(s,x,z) < 4 || hyp(*px-x,*pz-z) < 14) return END_PORT;
    *px = x; *pz = z;
    return END_OPEN;
}

// The ground under track you drew, like under a road: smooth, bare, and no steeper than a train can climb.
#define RAIL_CLEAR 5.6f // from the side of the bed to the nearest trunk, and more for a big tree
void lay_bed(State *s, int j) {
    const Road *r = &s->world.railway.line[j];
    static Way a; memset(&a,0,sizeof a);
    uint8_t pin[WAYP] = {0};
    a.hw = 1.9f; a.n = r->n < WAYP ? r->n : WAYP;
    if (a.n < 2) return;
    for (int i = 0; i < a.n; i++) {
        a.x[i] = r->x[i]; a.z[i] = r->z[i]; a.y[i] = fmaxf(high(s,a.x[i],a.z[i]),1.5f);
        if (quay_out(s,a.x[i],a.z[i]) < 1) { a.y[i] = s->town.port.y; pin[i] = 2; continue; }
        const Near q = near_road(s,a.x[i],a.z[i],1);
        if (q.way >= 0) a.y[i] = q.y, pin[i] = 1;
    }
    for (int e = 0; e < 2; e++) {
        const int k = e ? r->joined : r->works, i = e ? a.n-1 : 0;
        if (k < WORKS && s->world.play.works[k].on) a.y[i] = s->world.play.works[k].y, pin[i] = 2;
        else if (k == FREE_END) pin[i] = 2; // it goes on from other track, as high as that lies
    }
    for (int q = 0; q < 3; q++) {
        #define CLIMB(i,j) do { const float most = .1f*hyp(a.x[i]-a.x[j],a.z[i]-a.z[j]); a.y[i] = clampf(a.y[i],a.y[j]-most,a.y[j]+most); } while (0)
        for (int i = 1; i < a.n; i++) if (pin[i] != 2) CLIMB(i,i-1);
        for (int i = a.n-2; i >= 0; i--) if (pin[i] != 2) CLIMB(i,i+1);
        #undef CLIMB
    }
    level(s,&a,pin,60,1);
    // A train is tall: no crown may hang over the rails, not only no trunk stand on them.
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for (int i = 0; i < a.n; i++) x0 = fminf(x0,a.x[i]), x1 = fmaxf(x1,a.x[i]), z0 = fminf(z0,a.z[i]), z1 = fmaxf(z1,a.z[i]);
    clear_plants(s,x0-14,z0-14,x1+14,z1+14,off_road,&a,RAIL_CLEAR);
}

// Convert the original port line and its sidings only when the player edits it.
// Older saves keep their original train and station until then.
void track_import(State *s) {
    Rail *r = &s->world.trade.rail;
    Railway *net = &s->world.railway;
    const Track *t = &s->track;
    if (!r->on || net->count || t->n < 2) return;
    Road *main = &net->line[net->count++];
    *main = (Road){.works = QUAY_END, .joined = FREE_END};
    const int step = (t->n + ROADP - 2)/(ROADP-1);
    for (int j = 0; j < t->n-1; j += step)
        main->x[main->n] = t->x[j], main->z[main->n++] = t->z[j];
    main->x[main->n] = t->x[t->n-1]; main->z[main->n++] = t->z[t->n-1];
    net->paid[0] = (int64_t)(lay_long(main)*COST_TRACK);
    for (int k = 0; k < WORKS; k++) {
        const Works *w = &s->world.play.works[k];
        if (!w->on || on_foot(w->size) || (!s->world.trade.rail_link[k] &&
            (!w->linked || hyp(w->x-r->x,w->z-r->z) >= RAIL_NEAR))) continue;
        const int i = s->world.trade.rail_link[k] ? s->world.trade.rail_link[k]-1 : t->n-1;
        if (i >= t->n) continue;
        Road *b = &net->line[net->count++];
        *b = t->branch[k];
        b->works = FREE_END; b->joined = k;
        if (!b->n) {
            float x,z; lay_gate(w,0,&x,&z);
            const int n = (int)fminf(ROADP-1, 1+hyp(x-t->x[i],z-t->z[i])/4);
            for (int j = 0; j < n; j++) {
                b->x[j] = mixf(t->x[i],x,(float)j/n);
                b->z[j] = mixf(t->z[i],z,(float)j/n);
            }
            b->n = n;
        }
        if (b->n == ROADP) b->n--;
        lay_gate(w,0,&b->x[b->n],&b->z[b->n]); b->n++;
        net->train[k].returning = r->cans[k] > 0;
        net->train[k].at = r->at;
    }
    memset(s->world.trade.rail_link,0,sizeof s->world.trade.rail_link);
    r->on = 0; r->rise = 0; r->speed = 0; s->track.n = 0;
}

// Multi-source Dijkstra from quay ends. Samples are at most four metres apart.
// A spatial grid finds the adjacent samples at branch points and crossings.
void track_routes(State *s) {
    Railway *net = &s->world.railway;
    RailMap *map = &s->rails;
    enum { WIDTH = 1024, HEAP = NODES*8 };
    static int head[WIDTH*WIDTH], next[NODES];
    static Step heap[HEAP];
    int n = 0;
    map->trains = 0;
    for (int k = 0; k < WORKS; k++) map->gate[k] = -1;
    if (!net->count) return;
    memset(head, -1, sizeof head);
    for (int j = 0; j < (int)net->count; j++) {
        const Road *r = &net->line[j];
        int crossing = 0;
        for (int i = 0; i < r->n; i++) {
            const int a = j*ROADP+i;
            const float x = map->x[a] = r->x[i], z = map->z[a] = r->z[i];
            const int cell = ((int)(x+2048)/4) + WIDTH*((int)(z+2048)/4);
            next[a] = head[cell]; head[cell] = a;
            const int road = near_road(s,x,z,0).way >= 0;
            map->crossing[a] = road && !crossing; crossing = road;
            map->twin[a] = 0; map->prev[a] = -1; map->dist[a] = 1e9f;
            if ((!i && r->works == QUAY_END) || (i == r->n-1 && r->joined == QUAY_END)) {
                map->dist[a] = 0; push(heap,&n,(Step){0,a});
            }
        }
    }
    while (n) {
        const Step item = pop(heap,&n);
        const int a = item.at;
        if (item.f > map->dist[a]) continue;
        const int cx = (int)(map->x[a]+2048)/4, cz = (int)(map->z[a]+2048)/4;
        for (int z = cz-2; z <= cz+2; z++) for (int x = cx-2; x <= cx+2; x++) {
            if (x < 0 || z < 0 || x >= WIDTH || z >= WIDTH) continue;
            for (int b = head[z*WIDTH+x]; b >= 0; b = next[b]) {
                const float d = hyp(map->x[b]-map->x[a],map->z[b]-map->z[a]);
                if (a/ROADP == b/ROADP ? abs(a-b) != 1 : d > 3.2f) continue;
                const float cost = item.f + d;
                if (cost >= map->dist[b] || n >= HEAP) continue;
                map->dist[b] = cost; map->prev[b] = a;
                push(heap,&n,(Step){cost,b});
            }
        }
    }
    for (int j = 0; j < (int)net->count; j++) {
        const Road *r = &net->line[j];
        for (int end = 0; end <= 1; end++) {
            const int k = end ? r->joined : r->works, a = j*ROADP+(end ? r->n-1 : 0);
            if (k >= WORKS || map->dist[a] >= 1e9f) continue;
            if (map->gate[k] < 0 || map->dist[a] < map->dist[map->gate[k]]) map->gate[k] = a;
        }
    }
    for (int k = 0; k < WORKS; k++) if (map->gate[k] >= 0) {
        map->trains++;
        s->world.play.works[k].linked = 1;
    }
    // Where two ways are the same track, or come so near that trains could touch.
    static int way[WORKS][NODES/4]; int many[WORKS] = {0};
    for (int k = 0; k < WORKS; k++) if (map->gate[k] >= 0)
        for (int a = map->gate[k]; a >= 0 && many[k] < NODES/4; a = map->prev[a]) way[k][many[k]++] = a;
    for (int k = 0; k < WORKS; k++) {
        float most = -1; map->two[k] = -1; map->fade[k] = 30;
        for (int j = 0; j < WORKS; j++) {
            map->share[k][j] = map->both[k][j] = -1; map->side[k][j] = 0;
            if (j == k || !many[j]) continue;
            for (int i = 0; i < many[k] && map->share[k][j] < 0; i++) for (int q = 0; q < many[j]; q++) {
                const int a = way[k][i], b = way[j][q];
                const float dx = map->x[a]-map->x[b], dz = map->z[a]-map->z[b];
                if (dx*dx+dz*dz < 7.5f*7.5f) { map->share[k][j] = map->dist[a]; break; }
            }
            most = fmaxf(most,map->share[k][j]);
            for (int i = 1; i <= many[k] && i <= many[j] && way[k][many[k]-i] == way[j][many[j]-i]; i++) map->both[k][j] = map->dist[way[k][many[k]-i]];
            map->two[k] = fmaxf(map->two[k],map->both[k][j]);
            if (map->both[k][j] >= 0) { // which of the two goes to the right, a bit past the join
                float x,z,x1,z1,x2,z2; const float d = map->both[k][j];
                rail_spot(s,k,d+16,&x,&z); rail_spot(s,j,d+16,&x2,&z2); rail_spot(s,j,fmaxf(d-8,0),&x1,&z1);
                map->side[k][j] = (x2-x1)*(z-z1)-(z2-z1)*(x-x1) > 0 ? 1 : -1;
            }
        }
        if (!many[k]) continue;
        // At the factory it stands clear of the shared track, if need be with its engine inside the factory.
        map->fade[k] = clampf(map->dist[map->gate[k]]-TRAIN_LONG-6-most,6,30);
        map->run[k] = fmaxf(fmaxf(map->dist[map->gate[k]]-TRAIN_LONG-3,8),most > 0 ? most+fmaxf(map->fade[k],TRAIN_APART)+2 : 8);
        for (int i = 0; i < many[k]; i++) if (map->two[k] > 0 && map->dist[way[k][i]] <= map->two[k]+map->fade[k]) map->twin[way[k][i]] = 1;
        net->train[k].at = fminf(net->train[k].at,map->run[k]);
    }
    rail_cuts(s); rail_apart(s);
}

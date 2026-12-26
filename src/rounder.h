// Part of lay.c. Track from before the round curves gets them too, once, when an older game is opened.
static int hangs(const Railway *net, int j, float x, float z, int *who) { // the end of section j that lies here, by its own end: 0 or 1. -1: none
    for (int q = 0; q < (int)net->count; q++) if (q != j) for (int e = 0; e < 2; e++) { const Road *r = &net->line[q]; const int i = e ? r->n-1 : 0; if ((e ? r->joined : r->works) == FREE_END && hyp(r->x[i]-x,r->z[i]-z) < 3.2f) { *who = q; return e; } }
    return -1;
}
static void inward(const Road *r, int e, float *ax, float *az) { // which way a section goes from its end
    const int i = e ? r->n-1 : 0, k = e ? (r->n > 7 ? r->n-7 : 0) : (r->n > 7 ? 6 : r->n-1); const float l = hyp(r->x[k]-r->x[i],r->z[k]-r->z[i])+.001f; *ax = (r->x[k]-r->x[i])/l; *az = (r->z[k]-r->z[i])/l;
}
static void round_track(State *s) {
    static Railway was; static Road one; static uint8_t bad[ROADP]; Railway *net = &s->world.railway; const Play *p = &s->world.play; int reach[WORKS];
    if (!net->count || s->world.earth.rounded) return; s->world.earth.rounded = 1; was = *net; track_routes(s); for (int k = 0; k < WORKS; k++) reach[k] = s->rails.gate[k] >= 0;
    static const float WIDE[4] = {34, 24, 16, 10}; static float dirs[SECTIONS][2][2]; memset(dirs,0,sizeof dirs);
    for (int j = 0; j < (int)net->count; j++) for (int e = 0; e < 2; e++) { // two open ends that meet go on into each other
        const Road *r = &net->line[j]; int q; const int i = e ? r->n-1 : 0; if ((e ? r->joined : r->works) != FREE_END) continue; const int o = hangs(net,j,r->x[i],r->z[i],&q); if (o < 0) continue;
        float ax,az,bx,bz; inward(r,e,&ax,&az); inward(&net->line[q],o,&bx,&bz); const float x = ax-bx, z = az-bz, l = hyp(x,z); if (l > .5f) dirs[j][e][0] = x/l, dirs[j][e][1] = z/l;
    }
    for (int j = 0; j < (int)net->count; j++) {
        const Road old = net->line[j]; uint8_t ends[2]; int who[2];
        for (int e = 0; e < 2; e++) { const int k = e ? old.joined : old.works; ends[e] = k < WORKS ? END_GATE : k == QUAY_END ? END_PORT : END_ROAD; who[e] = k < WORKS ? k : -1; }
        for (int q = 0; q < 12; q++) { // if it can't be like that: without the switch, and then without the straight bit at the gate
            const float wide = WIDE[q%4]; float dir[2][2]; memcpy(dir,dirs[j],sizeof dir); static float px[ROADP], pz[ROADP]; const int n = old.n; memcpy(px,old.x,sizeof px); memcpy(pz,old.z,sizeof pz);
            for (int e = 0; e < 2; e++) { const int i = e ? n-1 : 0;
                if (ends[e] == END_GATE) { const Works *w = &p->works[who[e]]; float gx,gz; if (!w->on) continue; lay_gate(w,10,&gx,&gz); const float l = hyp(gx-px[i],gz-pz[i])+.001f; dir[e][0] = (gx-px[i])/l; dir[e][1] = (gz-pz[i])/l; }
                else if (ends[e] == END_ROAD && hyp(dir[e][0],dir[e][1]) < .5f) { const int k = e ? (n > 7 ? n-7 : 0) : (n > 7 ? 6 : n-1); peel(s,j,&px[i],&pz[i],px[k],pz[k],wide,dir[e]); } }
            for (int e = 0; e < 2; e++) if ((q >= 4 && ends[e] == END_ROAD) || q >= 8) dir[e][0] = dir[e][1] = 0;
            one = old; if (!curve(px,pz,n,dir,wide,&one) || buildable(s,&one,ends,who,1,bad)) continue;
            net->line[j] = one; // what hangs on it comes along
            for (int k = 0; k < (int)net->count; k++) if (k != j) for (int e = 0; e < 2; e++) { Road *r = &net->line[k]; if ((e ? r->joined : r->works) != FREE_END) continue; const int i = e ? r->n-1 : 0; float t, near = 1e9f, x = 0, z = 0;
                for (int a = 0; a+1 < old.n; a++) near = fminf(near,to_piece(old.x,old.z,a,r->x[i],r->z[i],&t)); if (near > 3.2f) continue; near = 1e9f;
                for (int a = 0; a+1 < one.n; a++) { const float d = to_piece(one.x,one.z,a,r->x[i],r->z[i],&t); if (d < near) near = d, x = mixf(one.x[a],one.x[a+1],t), z = mixf(one.z[a],one.z[a+1],t); }
                if (near > 1) { const float mx = x-r->x[i], mz = z-r->z[i]; for (int a = 0; a < 10 && a < r->n-1; a++) { const int c = e ? r->n-1-a : a; const float f = 1-(float)a/10, g = f*f*(3-2*f); r->x[c] += mx*g; r->z[c] += mz*g; } } }
            break;
        }
    }
    track_routes(s); int lost = 0; for (int k = 0; k < WORKS; k++) lost |= reach[k] && s->rails.gate[k] < 0; if (lost) { memcpy(net->line,was.line,sizeof net->line); track_routes(s); }
}

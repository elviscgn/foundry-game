// Part of lay.c. Track in wide, round curves: along the line you drew, but the way rails are really laid.
#define KNOT 10.f // metres between the points that shape a curve
enum { KNOTS = ROADP*4/10+4 };
static float line_long(const float *x, const float *z, int n) { float l = 0; for (int i = 1; i < n; i++) l += hyp(x[i]-x[i-1],z[i]-z[i-1]); return l; }
static void even(const float *x, const float *z, int n, float *X, float *Z, int m) { // the same line in m points, all as far apart
    const float step = line_long(x,z,n)/(float)(m-1); float gone = 0; int i = 1;
    for (int k = 0; k < m; k++) {
        const float at = step*(float)k; float l = hyp(x[i]-x[i-1],z[i]-z[i-1]);
        while (i < n-1 && gone+l < at) gone += l, i++, l = hyp(x[i]-x[i-1],z[i]-z[i-1]);
        const float f = l > .001f ? clampf((at-gone)/l,0,1) : 0;
        X[k] = mixf(x[i-1],x[i],f); Z[k] = mixf(z[i-1],z[i],f);
    }
    X[m-1] = x[n-1]; Z[m-1] = z[n-1];
}
// The rough line px, pz in curves no tighter than radius, where there is room for it. dir: which way
// the line leaves its first and its last point, looking inwards. 0,0: any way. 0: it is too long
static int curve(const float *px, const float *pz, int n, const float dir[2][2], float radius, Road *out) {
    static float bx[KNOTS+2], bz[KNOTS+2], sx[KNOTS*8], sz[KNOTS*8]; float *x = bx+1, *z = bz+1;
    const float len = line_long(px,pz,n); int k = (int)roundf(len/KNOT)+1; if (k < 5) k = 5; if (k > KNOTS) return 0;
    even(px,pz,n,x,z,k); const float h = len/(float)(k-1), most = h*h/(2*radius);
    int lo = 1, hi = k-2; // the points that may move
    if (hyp(dir[0][0],dir[0][1]) > .5f) x[1] = x[0]+dir[0][0]*h, z[1] = z[0]+dir[0][1]*h, lo = 2;
    if (hyp(dir[1][0],dir[1][1]) > .5f) x[k-2] = x[k-1]+dir[1][0]*h, z[k-2] = z[k-1]+dir[1][1]*h, hi = k-3;
    for (int q = 0; q < 4; q++) { float ox = x[lo-1], oz = z[lo-1]; for (int i = lo; i <= hi; i++) { const float tx = x[i], tz = z[i]; x[i] = .5f*tx+.25f*(ox+x[i+1]); z[i] = .5f*tz+.25f*(oz+z[i+1]); ox = tx; oz = tz; } } // the shake of the hand
    for (int q = 0; q < 400; q++) { // where it bends too much, the bend is shared with its neighbours
        float worst = 0;
        for (int e = 1; e < k-1; e++) {
            const int i = q&1 ? k-1-e : e; const float dx = x[i]-.5f*(x[i-1]+x[i+1]), dz = z[i]-.5f*(z[i-1]+z[i+1]), d = hyp(dx,dz);
            if (d <= most) continue; worst = fmaxf(worst,d-most);
            const float a = i-1 >= lo && i-1 <= hi, b = i >= lo && i <= hi, c = i+1 >= lo && i+1 <= hi, w = b+.25f*(a+c); if (w <= 0) continue;
            const float f = (d-most)/d/w; x[i] -= b*f*dx; z[i] -= b*f*dz; x[i-1] += .5f*a*f*dx; z[i-1] += .5f*a*f*dz; x[i+1] += .5f*c*f*dx; z[i+1] += .5f*c*f*dz;
        }
        if (worst < .05f) break;
    }
    x[-1] = 2*x[0]-x[1]; z[-1] = 2*z[0]-z[1]; x[k] = 2*x[k-1]-x[k-2]; z[k] = 2*z[k-1]-z[k-2]; int m = 0;
    for (int i = 0; i+1 < k; i++) for (int e = 0; e < 8; e++) {
        const float t = (float)e/8, u = 1-t, a = u*u*u/6, b = (3*t*t*t-6*t*t+4)/6, c = (-3*t*t*t+3*t*t+3*t+1)/6, d = t*t*t/6;
        sx[m] = a*x[i-1]+b*x[i]+c*x[i+1]+d*x[i+2]; sz[m++] = a*z[i-1]+b*z[i]+c*z[i+1]+d*z[i+2];
    }
    sx[m] = x[k-1]; sz[m++] = z[k-1]; const int c = (int)roundf(line_long(sx,sz,m)/4)+1; if (c > ROADP) return 0;
    out->n = (uint16_t)(c < 2 ? 2 : c); even(sx,sz,m,out->x,out->z,out->n); return 1;
}
// New track leaves other track like a switch does: along it first, then away from it. x, z: where they meet, and it may
// slide back a little to make room for the curve. tx, tz: where the new track wants to go. No room to slide past an open end
static void peel(const State *s, int skip, float *x, float *z, float tx, float tz, float radius, float dir[2]) {
    const Railway *net = &s->world.railway; int j = -1, at = 0; float best = 3.2f, f = 0; dir[0] = dir[1] = 0;
    for (int q = 0; q < (int)net->count; q++) if (q != skip) for (int i = 0; i+1 < net->line[q].n; i++) { float t; const float d = to_piece(net->line[q].x,net->line[q].z,i,*x,*z,&t); if (d < best) best = d, j = q, at = i, f = t; }
    if (j < 0) return; const Road *r = &net->line[j]; const float wx = tx-*x, wz = tz-*z, wl = hyp(wx,wz)+.001f;
    const int first = hyp(r->x[0]-*x,r->z[0]-*z) < 3.2f, last = !first && hyp(r->x[r->n-1]-*x,r->z[r->n-1]-*z) < 3.2f;
    float ax = r->x[at+1]-r->x[at], az = r->z[at+1]-r->z[at]; const float l = hyp(ax,az)+.001f; ax /= l; az /= l; int way = 1;
    if (first || last) { if (last) way = -1; if (way > 0) ax = -ax, az = -az; dir[0] = ax; dir[1] = az; return; } // it goes on where the other one stops
    const float a = s->rails.dist[j*ROADP+at], b = s->rails.dist[j*ROADP+at+1]; const float along = (ax*wx+az*wz)/wl;
    way = a < 1e8f && b < 1e8f && a != b ? (b > a ? 1 : -1) : along < 0 ? -1 : 1; // trains come from the port
    if (along*(float)way < -.4f) way = -way; ax *= (float)way; az *= (float)way; dir[0] = ax; dir[1] = az;
    const float turn = acosf(clampf(along*(float)way,-1,1)); float back = fminf(radius*tanf(turn/2),radius*1.2f);
    float X = *x, Z = *z; int i = at; float left = way > 0 ? f : 1-f; // back along the other track
    for (;;) { const float seg = hyp(r->x[i+1]-r->x[i],r->z[i+1]-r->z[i]), have = seg*left; const float u = way > 0 ? left : 1-left; if (have >= back) { const float g = u-(float)way*back/fmaxf(seg,.01f); X = mixf(r->x[i],r->x[i+1],g); Z = mixf(r->z[i],r->z[i+1],g); break; }
        back -= have; X = r->x[way > 0 ? i : i+1]; Z = r->z[way > 0 ? i : i+1]; i -= way; if (i < 0 || i+1 >= r->n) { i += way; break; } left = 1; }
    *x = X; *z = Z; const float sl = hyp(r->x[i+1]-r->x[i],r->z[i+1]-r->z[i])+.001f; dir[0] = (float)way*(r->x[i+1]-r->x[i])/sl; dir[1] = (float)way*(r->z[i+1]-r->z[i])/sl;
}

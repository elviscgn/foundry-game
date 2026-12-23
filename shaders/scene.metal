// shared.h is pasted in front of this file when it is compiled.
#include <metal_stdlib>
using namespace metal;

struct Vtx { packed_float3 p; packed_char4 n; packed_uchar4 c; };
struct Inst { packed_float3 p; float h, c, s; uint a, b; };
struct Frame {
    float4x4 vp, shadow[2], inv; // shadow: 0 near, 1 the whole world
    float4 eye, sun, fog;        // eye.w time; fog: x shadow softness, y eye height above the ground, z 1 when on foot, w density
    float4x4 hand;               // pickaxe to world
    float4 pal[PALETTE];
};
struct V { float4 pos [[position]]; float3 w; half3 n, col; half ao, sway; ushort mat [[flat]]; };

constant float3 SUN = float3(1.0, 0.915, 0.775) * 1.34;
constant float3 SKY_L = float3(0.42, 0.60, 0.92) * 0.60, BOUNCE = float3(0.66, 0.50, 0.36) * 0.30;

static float3 lin(float3 c) { return c * c * (c * 0.305306011 + 0.682171111) + c * 0.012522878; }
static float3 hex(uint c) { return lin(float3(c >> 16 & 255, c >> 8 & 255, c & 255) / 255); }
static float2 uv_of(float2 p) { return ((p + WORLD / 2) / CELL + 0.5) / GRID; }
constexpr sampler smp(coord::normalized, filter::linear, mip_filter::linear, address::clamp_to_edge, max_anisotropy(4));
constexpr sampler rep(coord::normalized, filter::linear, mip_filter::linear, address::repeat, max_anisotropy(4));
constexpr sampler flat_smp(coord::normalized, filter::linear, address::clamp_to_edge);
constexpr sampler cmp(coord::normalized, filter::linear, address::clamp_to_edge, compare_func::less_equal);

static float3 sky(float3 d, constant Frame &f) {
    float h = saturate(d.y), s = saturate(dot(d, f.sun.xyz));
    float3 c = mix(f.pal[P_HORIZON].rgb, f.pal[P_ZENITH].rgb, 1 - exp(-h * 3.6));
    return c + float3(1.0, 0.86, 0.62) * (pow(s, 10.0) * 0.08 + pow(s, 90.0) * 0.22 + smoothstep(0.9988, 0.9993, s) * 7.0);
}
// Keeps colours pure: only rolls off what would clip, plus a little extra saturation.
static float3 tone(float3 c) {
    c = max(mix(float3(dot(c, float3(0.2126, 0.7152, 0.0722))), c, 1.10), 0);
    return select(c, 0.76 + 0.24 * (1 - exp(-(c - 0.76) / 0.24)), c > 0.76);
}
static float3 haze(float3 c, float3 w, constant Frame &f, float k) {
    float3 d = w - f.eye.xyz; float l = length(d); d /= max(l, 1e-3);
    float3 air = f.pal[P_HORIZON].rgb * 0.96 + float3(1.0, 0.8, 0.5) * 0.10 * pow(saturate(dot(d, f.sun.xyz)), 6.0);
    return mix(c, air, 1 - exp(-max(l - 60, 0.0) * f.fog.w * k));
}
static float lit(float3 w, float3 n, constant Frame &f, depth2d<float> near, depth2d<float> far) {
    float slope = 1 - saturate(dot(n, f.sun.xyz));
    float3 q = (f.shadow[0] * float4(w + n * (0.03 + 0.10 * slope) * f.fog.x, 1)).xyz;
    float a = 1, b = 1, t = smoothstep(0.86, 0.97, max(abs(q.x), abs(q.y)));
    if (t < 1) {
        float2 uv = q.xy * float2(0.5, -0.5) + 0.5; float px = 1.0 / near.get_width(); a = 0;
        for (int i = 0; i < 4; i++) a += near.sample_compare(cmp, uv + (float2(i & 1, i >> 1) - 0.5) * 1.5 * px, q.z - 0.0004);
        a *= 0.25;
    }
    if (t > 0) {
        q = (f.shadow[1] * float4(w + n * (0.25 + 0.7 * slope), 1)).xyz;
        if (max(abs(q.x), abs(q.y)) < 1) { float2 uv = q.xy * float2(0.5, -0.5) + 0.5; float px = 1.0 / far.get_width(); b = 0;
            for (int i = 0; i < 4; i++) b += far.sample_compare(cmp, uv + (float2(i & 1, i >> 1) - 0.5) * 1.6 * px, q.z - 0.0005) * 0.25; }
    }
    return mix(a, b, t);
}
static float drift(float2 p, constant Frame &f, texture2d<float> noise) { // shade of passing clouds
    float v = noise.sample(rep, p / 2600 + f.eye.w * float2(0.0011, 0.0006), level(0)).r; return 1 - 0.34 * smoothstep(0.56, 0.70, v);
}
static float3 ambient(float3 n) { return mix(BOUNCE, SKY_L, n.y * 0.5 + 0.5); }

// ---- copies of models ----
static float3 sway(float3 p, float s, float t) {
    float g = sin(t * 1.2 + p.x * 0.05 + p.z * 0.04) + 0.45 * sin(t * 2.7 + p.x * 0.31 + p.z * 0.23);
    return p + float3(0.17, -0.03, 0.10) * g * s;
}
static float3 place(const device Inst &k, float3 p) { return float3(k.p) + float3(p.x * k.c - p.z * k.s, p.y * k.h, p.x * k.s + p.z * k.c); }
vertex V scene_v(uint id [[vertex_id]], uint n [[instance_id]], const device Vtx *v [[buffer(0)]], constant Frame &f [[buffer(1)]], const device uint *list [[buffer(3)]], const device Inst *inst [[buffer(5)]]) {
    Vtx i = v[id]; const device Inst &k = inst[list[n]]; ushort m = ushort(i.n.w); V o; float3 q = float3(i.p), c = float3(uchar3(i.c[0], i.c[1], i.c[2])) / 255, N = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2]))) / 127;
    float3 w = place(k, q); N = normalize(float3(N.x * k.c - N.z * k.s, N.y, N.x * k.s + N.z * k.c)); o.ao = half(mix(0.62, 1.0, saturate(q.y * k.h / 2.2))); o.sway = 0;
    if (m == MAT_LEAF || m == MAT_CROWN) { float a = float(i.c[3]) / 255; w = sway(w, a, f.eye.w); float3 b = c * 255 / 128; o.col = half3(hex(k.a) * b * b); o.ao = 1; o.sway = half(a); }
    else if (m == MAT_PAINT || m == MAT_TRIM || m == MAT_ROCK) { float3 b = c * 255 / 128; o.col = half3(hex(m == MAT_TRIM ? k.b : k.a) * b * b); }
    else if (m == MAT_FAR) { o.col = half3(mix(hex(k.a) * 1.3, hex(k.b) * 0.75 + hex(k.a) * 0.3, c.r * 0.7)); o.ao = 1; }
    else o.col = half3(lin(c));
    if (m == MAT_HAND) { w = (f.hand * float4(q, 1)).xyz; N = (f.hand * float4(N, 0)).xyz; o.ao = 1; }
    o.w = w; o.n = half3(N); o.mat = m; o.pos = f.vp * float4(w, 1);
    if (m == MAT_HAND) { o.pos.z = o.pos.z * 0.05 + 0.95 * o.pos.w; o.w = f.eye.xyz; } // always in front of walls
    return o;
}
fragment float4 scene_f(V i [[stage_in]], bool front [[front_facing]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> noise [[texture(5)]], texture2d<float> detail [[texture(6)]]) {
    float3 n = normalize(float3(i.n)), c = float3(i.col); float d = dot(n, f.sun.xyz);
    if (i.mat == MAT_CLOUD) { // no shadows: they are kilometres away
        float l = saturate(d * 0.42 + 0.40) * 0.62 + 0.38 * saturate(c.r * 2.2); c = mix(float3(0.42, 0.58, 0.86), float3(0.98, 0.96, 0.94), smoothstep(0.12, 0.78, l)); return float4(tone(haze(c, i.w, f, 0.16)), 1);
    }
    if (i.mat == MAT_FAR) return float4(tone(haze(c * (SUN * saturate(d) + ambient(n)), i.w, f, 0.90)), 1);
    float s = d > -0.25 ? lit(i.w, n, f, near, far) * drift(i.w.xz, f, noise) : 0;
    float3 e = normalize(f.eye.xyz - i.w);
    if (i.mat == MAT_CROWN) { // a crown seen from further away: clumps of leaves with dark gaps between them
        float3 an = abs(n); float2 q = an.y > max(an.x, an.z) ? i.w.xz : an.x > an.z ? i.w.zy : i.w.xy; float a = detail.sample(rep, q / 13.5).r, b = noise.sample(rep, q / 23).b;
        c *= (0.36 + 0.98 * a) * (0.78 + 0.44 * b); d += (a - 0.6) * 0.5;
    }
    if (i.mat == MAT_LEAF || i.mat == MAT_CROWN) { // light wraps around leaves and glows through them
        float l = saturate(d * 0.72 + 0.28), through = pow(saturate(dot(-e, f.sun.xyz)), 3.0) * 0.5 + 0.10;
        c *= SUN * s * (l + through * float3(1.05, 1.1, 0.4)) + ambient(n) * 1.30;
        return float4(tone(haze(c, i.w, f, 1)), 1);
    }
    if (i.mat == MAT_ROCK) { float3 an = abs(n); float2 q = an.y > max(an.x, an.z) ? i.w.xz : an.x > an.z ? i.w.zy : i.w.xy; c *= 0.86 + 0.30 * detail.sample(rep, q / 9).g; }
    float3 r = c * (SUN * saturate(d) * s + ambient(n) * float(i.ao));
    if (i.mat == MAT_GLASS) { float fr = 0.12 + 0.75 * pow(1 - saturate(dot(e, n)), 4.0); float3 b = reflect(-e, n); b.y = abs(b.y); r = mix(r, sky(b, f) * 0.85, fr); r += SUN * s * pow(saturate(dot(b, f.sun.xyz)), 120.0) * 1.4; }
    if (i.mat == MAT_GLOW) r = c * 1.5;
    return float4(tone(haze(r, i.w, f, 1)), 1);
}

// ---- the land, coloured per pixel so no edge has to follow a triangle ----
struct L { float4 pos [[position]]; float3 w; float3 n; half ore [[flat]], deep; };
static float height(const device float *h, int2 c) { c = clamp(c, 0, GRID - 1); return h[c.y * GRID + c.x]; }
static float3 land_point(uint id, uint q, const device float *h) {
    int2 c = int2(q % NPATCH, q / NPATCH) * PATCH + int2(id & 63, id >> 6 & 63); return float3(c.x * CELL - WORLD / 2, height(h, c) - (id & SKIRT ? 3.0 : 0.0), c.y * CELL - WORLD / 2);
}
constant int2 CORNER[2][6] = {{{0, 0}, {0, 1}, {1, 0}, {1, 0}, {0, 1}, {1, 1}}, {{0, 0}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {1, 1}}};
static float3 cell_point(uint id, uint q, const device float *h, const device uchar *hole) { // one by one, leaving out what was dug
    uint k = id / 6; int2 c = int2(q % NPATCH, q / NPATCH) * PATCH + int2(k % PATCH, k / PATCH); if (!hole[c.y * GRID + c.x]) c += CORNER[(c.x + c.y) & 1][id % 6];
    return float3(c.x * CELL - WORLD / 2, height(h, c), c.y * CELL - WORLD / 2);
}
static L land_out(float3 w, constant Frame &f) { L o; o.w = w; o.pos = f.vp * float4(w, 1); o.n = 0; o.ore = 0; o.deep = 0; return o; }
vertex L land_v(uint id [[vertex_id]], uint n [[instance_id]], constant Frame &f [[buffer(1)]], const device uint *list [[buffer(3)]], const device float *h [[buffer(4)]]) { return land_out(land_point(id, list[n], h), f); }
vertex L cells_v(uint id [[vertex_id]], uint n [[instance_id]], constant Frame &f [[buffer(1)]], const device uint *list [[buffer(3)]], const device float *h [[buffer(4)]], const device uchar *hole [[buffer(6)]]) { return land_out(cell_point(id, list[n], h, hole), f); }
vertex L dug_v(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant Frame &f [[buffer(1)]]) {
    Vtx i = v[id]; L o = land_out(float3(i.p), f); o.n = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2]))) / 127; o.ore = half(i.c[0]); o.deep = half(i.c[1]) / 255; return o;
}
static float over(float x, float edge, float soft) { return smoothstep(edge - soft, edge + soft, x); }

fragment float4 land_f(L i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> land [[texture(2)]], texture2d<float> soil [[texture(3)]], texture2d<float> noise [[texture(5)]], texture2d<float> detail [[texture(6)]]) {
    float2 p = i.w.xz, uv = uv_of(p); float y = i.w.y; float4 a = land.sample(smp, uv), b = soil.sample(smp, uv);
    float3 sn; sn.xz = (a.xy * 255 - 127.5) / 127; sn.y = sqrt(max(1 - dot(sn.xz, sn.xz), 0.0)); float3 fn = normalize(cross(dfdx(i.w), dfdy(i.w))); if (dot(fn, sn) < 0) fn = -fn;
    float dug = smoothstep(0.10, 0.30, float(i.deep)), deep = saturate((float(i.deep) - 0.353) / 0.647); if (dot(i.n, i.n) > 0.1) sn = normalize(i.n);
    float4 big = noise.sample(rep, p / 310) - 0.5, mid = noise.sample(rep, float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) / 73) - 0.5, small = noise.sample(rep, p / 17) - 0.5;
    constant float4 *C = f.pal;
    // Ground: grass that dries out in patches, forest floor, bare earth, sand.
    float dry = saturate(b.z + 0.55 * mid.g + 0.35 * big.g), wild = a.w;
    float3 g = mix(C[P_LUSH].rgb, C[P_DRY].rgb, smoothstep(0.35, 0.80, dry)); g *= 1 + 0.42 * small.b + 0.30 * mid.b; g = mix(g, C[P_FLOOR].rgb * (1 + 0.5 * small.g), over(wild + 0.35 * mid.r + 0.2 * small.g, 0.42, 0.16) * 0.92);
    float bare = over(b.y + 0.55 * mid.g + 0.30 * small.g, 0.52, 0.09) * (1 - 0.6 * wild); float3 e = C[P_SOIL].rgb * (1 + 0.45 * small.g + 0.3 * mid.b); g = mix(g, e, bare);
    // Rock: flat layers across the face, patches of stone inside them, and every facet its own shade.
    float yy = y + 3.0 * big.r + 1.2 * mid.r, turn = smoothstep(0.35, 0.65, abs(sn.x) / (abs(sn.x) + abs(sn.z) + 1e-4)); float stone = mix(detail.sample(rep, float2(p.x / 34, yy / 26)).g, detail.sample(rep, float2(p.y / 34, yy / 26)).g, turn) - 0.5;
    float layer = noise.sample(rep, float2(yy / 130, 0.37), level(1.5)).r - 0.5, thin = noise.sample(rep, float2(yy / 90, 0.71), level(1)).g - 0.5, facet = fract(sin(dot(floor(fn * 6 + 0.5), float3(12.9898, 78.233, 37.719))) * 43758.5453);
    float3 k = mix(C[P_ROCK2].rgb, C[P_ROCK1].rgb, smoothstep(-0.30, 0.05, layer + 0.35 * stone + 0.5 * mid.b)); k = mix(k, C[P_ROCK3].rgb, smoothstep(0.02, 0.30, thin + 0.30 * stone + 0.35 * mid.r)); k = mix(k, C[P_BAND].rgb, 0.45 * smoothstep(0.17, 0.20, thin + 0.05 * small.r));
    k *= (0.88 + 0.24 * facet) * (1 + 0.16 * stone);
    float rock = over(1 - sn.y + 0.16 * mid.b + 0.10 * small.b, 0.235, 0.035); rock = max(rock, dug);
    float sand = over(b.x + 0.5 * mid.g * (1 - b.x) + 0.12 * small.g, 0.5, 0.10) * (1 - dug); float3 sa = C[P_SAND].rgb * (1 + 0.16 * small.b + 0.12 * mid.g); sa = mix(sa, C[P_WET].rgb, 1 - smoothstep(0.18, 0.55, y + 0.5 * small.g));
    float3 c = mix(g, k, rock); c = mix(c, sa, sand * (1 - rock)); float snow = over(y + 26 * mid.r + 10 * small.g - 62 * max(1 - sn.y - 0.20, 0.0), C[P_TOP].w, 3.0) * (1 - dug); c = mix(c, C[P_TOP].rgb, snow);
    float3 n = normalize(mix(sn, fn, rock * 0.80 * (1 - snow))); n = normalize(n + float3(small.r, 0, small.b) * 0.14 * (1 - rock));
    if (dug > 0) { // what the pickaxe uncovered
        if (i.ore < 0.5h) c = mix(c, e, dug);
        if (i.ore > 1.5h) { const uint O[3] = {0x8b9bb0, 0x2fb595, 0x23262e}; float3 q = i.w * 0.29; float v = noise.sample(rep, q.xy + q.z * 0.71).g + noise.sample(rep, q.zy * 1.1 + q.x * 0.63).g - 1; c = mix(c * (i.ore > 3.5h ? 0.45 : 0.80), hex(O[clamp(int(i.ore) - 2, 0, 2)]), over(v, i.ore > 3.5h ? -0.08 : 0.02, 0.02)); }
    }
    float d = dot(n, f.sun.xyz), s = d > 0 ? lit(i.w, fn, f, near, far) * drift(p, f, noise) : 0; float open = a.z * a.z * mix(1.0, 0.62, wild * (1 - rock));
    float3 amb = ambient(n) * mix(0.50, 1.12, open) * mix(1.0, 0.16, saturate(dug * 0.35 + deep * 1.3)); float3 to = f.eye.xyz - i.w; float r2 = dot(to, to); // your lamp, only underground
    amb += float3(1.0, 0.74, 0.46) * dug * (0.25 + deep) * (0.35 + 0.65 * saturate(dot(n, to / sqrt(r2 + 0.01)))) * 0.85 / (1.6 + r2 * 0.05);
    return float4(tone(haze(c * (SUN * saturate(d) * s * mix(0.80, 1.0, open) + amb), i.w, f, 1)), 1);
}

// ---- grass: made here, only around the camera ----
struct G { float4 pos [[position]]; float3 w; half3 col; half up; };
static float h1(uint2 p, uint s) { uint h = p.x * 0x9e3779b1u ^ p.y * 0x85ebca77u ^ s * 0xc2b2ae3du; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return float(h >> 8) * 0x1p-24; }
#define TUFT_GAP 0.82
vertex G grass_v(uint id [[vertex_id]], uint n [[instance_id]], constant Frame &f [[buffer(1)]], const device float *h [[buffer(4)]], const device uchar *hole [[buffer(6)]], texture2d<float> land [[texture(2)]], texture2d<float> soil [[texture(3)]], texture2d<float> noise [[texture(5)]]) {
    G o; o.pos = 0; o.w = 0; o.col = 0; o.up = 0; int2 g = int2(n % TUFTS, n / TUFTS) - TUFTS / 2 + int2(floor(f.eye.xz / TUFT_GAP)); uint2 u = uint2(g + 100000); float2 p = (float2(g) + 0.1 + 0.8 * float2(h1(u, 1), h1(u, 2))) * TUFT_GAP;
    int2 c = int2((p + WORLD / 2) / CELL); if (any(c < 0) || any(c >= GRID - 1) || hole[c.y * GRID + c.x]) return o;
    float2 t = uv_of(p); float4 a = land.sample(smp, t, level(0)), b = soil.sample(smp, t, level(0)), v = noise.sample(rep, p / 73, level(0)) - 0.5; float away = distance(p, f.eye.xz), fit = 1 - smoothstep(TUFTS * TUFT_GAP * 0.30, TUFTS * TUFT_GAP * 0.48, away);
    float2 sl = (a.xy * 255 - 127.5) / 127; float room = saturate(1.6 - 3.2 * b.x) * saturate(1.5 - 1.6 * b.y) * smoothstep(0.30, 0.60, b.w) * (1 - smoothstep(0.30, 0.45, length(sl))) * (0.45 + 0.9 * saturate(v.g + 0.45)); if (h1(u, 3) > room * 1.15 || fit <= 0) return o;
    int2 q = int2(floor((p + WORLD / 2) / CELL)); float2 r = fract((p + WORLD / 2) / CELL); float y00 = height(h, q), y10 = height(h, q + int2(1, 0)), y01 = height(h, q + int2(0, 1)), y11 = height(h, q + 1), y = mix(mix(y00, y10, r.x), mix(y01, y11, r.x), r.y); if (y < 0.5) return o;
    uint blade = id / 9, k = id % 9; const uchar R[9] = {0, 1, 2, 2, 1, 3, 2, 3, 4}; uint z = R[k]; float turn = (float(blade) + h1(u, 4 + blade)) * 1.2566, tall = (0.34 + 0.42 * h1(u, 11 + blade)) * (0.75 + 0.9 * saturate(v.r + 0.5)) * fit, lean = 0.30 + 0.35 * h1(u, 17 + blade), up = z < 2 ? 0 : z < 4 ? 0.55 : 1, wide = (z == 4 ? 0 : z < 2 ? 0.035 : 0.045) * (z & 1 ? 1 : -1);
    float2 out = float2(cos(turn), sin(turn)); float wind = (sin(f.eye.w * 1.9 + p.x * 0.35 + p.y * 0.2) * 0.10 + 0.05 * sin(f.eye.w * 4.1 + p.x)) * up * up; float2 xz = p + out * (0.05 + lean * tall * up * up) + float2(-out.y, out.x) * wide * 1.6 + wind * float2(0.8, 0.5) * tall;
    o.w = float3(xz.x, y - 0.03 + tall * up * (1 - 0.22 * lean * up), xz.y); o.pos = f.vp * float4(o.w, 1); float dry = smoothstep(0.35, 0.80, saturate(b.z + 0.55 * v.g)); o.col = half3(mix(f.pal[P_LUSH].rgb * float3(0.95, 1.12, 0.8), f.pal[P_DRY].rgb, dry) * (0.50 + 0.85 * up) * (0.85 + 0.3 * h1(u, 23 + blade))); o.up = half(up); return o;
}
fragment float4 grass_f(G i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> noise [[texture(5)]]) {
    float s = lit(i.w, float3(0, 1, 0), f, near, far) * drift(i.w.xz, f, noise); return float4(tone(haze(float3(i.col) * (SUN * 0.72 * s + SKY_L * 0.9), i.w, f, 1)), 1);
}

// ---- the sea ----
struct W { float4 pos [[position]]; float3 w; };
vertex W water_v(uint id [[vertex_id]], constant Frame &f [[buffer(1)]]) { W o; o.w = float3((id & 1 ? 1 : -1) * 40000.0, 0, (id & 2 ? 1 : -1) * 40000.0); o.pos = f.vp * float4(o.w, 1); return o; }
fragment float4 water_f(W i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> ht [[texture(4)]], texture2d<float> noise [[texture(5)]]) {
    float t = f.eye.w; float2 p = i.w.xz; float3 e = f.eye.xyz - i.w; float l = length(e); e /= l; float depth = -ht.sample(flat_smp, uv_of(p)).r;
    float4 a = noise.sample(rep, p / 61 + t * float2(0.013, 0.007)), b = noise.sample(rep, float2(p.y, -p.x) / 23 + t * float2(-0.021, 0.016)), c4 = noise.sample(rep, p / 540 + t * 0.002);
    float2 g = (a.rg - 0.5) * 0.30 + (b.gb - 0.5) * 0.26; g /= 1 + l * 0.0035; float3 n = normalize(float3(g.x, 1, g.y));
    float dd = depth + (a.g - 0.5) * 0.5 * saturate(depth); float3 c = mix(f.pal[P_SHALLOW].rgb, f.pal[P_MID].rgb, smoothstep(0.1, 3.4, dd)); c = mix(c, f.pal[P_DEEP].rgb, smoothstep(3.2, 15.0, dd)); c = mix(c, f.pal[P_SAND].rgb * float3(0.80, 0.98, 0.86), 0.55 * smoothstep(0.9, 0.0, dd)); c *= 0.92 + 0.22 * c4.r;
    float w1 = noise.sample(rep, p / 31 + (a.rg - 0.5) * 0.16 + t * 0.006).a, w2 = noise.sample(rep, float2(p.y, p.x) / 22 + (b.gb - 0.5) * 0.14 - t * 0.008).a; c += c * 0.42 * (1 - smoothstep(0.0, 0.42, min(w1, w2 + 0.12))) * smoothstep(5.0, 0.6, dd) * saturate(1.1 - l / 520); // light dancing on the sand
    float s = lit(i.w, float3(0, 1, 0), f, near, far) * mix(drift(p, f, noise), 0.93, saturate(l / 1500)); c *= SUN * 0.60 * s + SKY_L * 0.66;
    float3 r = reflect(-e, n); r.y = abs(r.y); float fr = 0.02 + 0.98 * pow(1 - saturate(dot(e, n)), 5.0); c = mix(c, min(sky(r, f), 1.4), fr * 0.60);
    float3 half_ = normalize(e + f.sun.xyz); float2 gs = (a.rb - 0.5) * 0.9 + (b.br - 0.5) * 0.9; c += SUN * s * pow(saturate(dot(normalize(float3(gs.x, 2.2, gs.y)), half_)), 420.0) * 2.2; // glitter
    float wave = sin(t * 0.55 + (p.x + p.y) * 0.045 + 5 * (a.r - 0.5)) * 0.5 + 0.5, lap = 0.10 + 0.24 * wave, broken = b.g * 0.7 + a.b * 0.5;
    float foam = smoothstep(lap + 0.12, lap - 0.05, depth) + 0.40 * smoothstep(0.13, 0.02, abs(depth - lap - 0.34 - 0.25 * wave)) * smoothstep(0.50, 0.72, broken) * saturate(1.2 - l / 900); c = mix(c, float3(0.94, 0.98, 0.97) * (0.45 + 0.70 * s), saturate(foam) * 0.90);
    return float4(tone(haze(c, i.w, f, 0.55)), 1);
}

struct S { float4 pos [[position]]; float2 ndc; };
static S whole_screen(uint id) { S o; o.ndc = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1); o.pos = float4(o.ndc, 0, 1); return o; }
vertex S sky_v(uint id [[vertex_id]]) { return whole_screen(id); }
fragment float4 sky_f(S i [[stage_in]], constant Frame &f [[buffer(1)]]) { float4 w = f.inv * float4(i.ndc, 1, 1); return float4(tone(sky(normalize(w.xyz / w.w - f.eye.xyz), f)), 1); }

// ---- shadows ----
vertex float4 scene_s(uint id [[vertex_id]], uint n [[instance_id]], const device Vtx *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]], const device uint *list [[buffer(3)]], const device Inst *inst [[buffer(5)]]) { return m * float4(place(inst[list[n]], float3(v[id].p)), 1); }
vertex float4 land_s(uint id [[vertex_id]], uint n [[instance_id]], constant float4x4 &m [[buffer(1)]], const device uint *list [[buffer(3)]], const device float *h [[buffer(4)]]) { return m * float4(land_point(id, list[n], h), 1); }
vertex float4 cells_s(uint id [[vertex_id]], uint n [[instance_id]], constant float4x4 &m [[buffer(1)]], const device uint *list [[buffer(3)]], const device float *h [[buffer(4)]], const device uchar *hole [[buffer(6)]]) { return m * float4(cell_point(id, list[n], h, hole), 1); }
vertex float4 dug_s(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]]) { return m * float4(float3(v[id].p), 1); }

// ---- last step: up to the screen's own resolution ----
vertex S post_v(uint id [[vertex_id]]) { return whole_screen(id); }
fragment float4 post_f(S i [[stage_in]], texture2d<float> pic [[texture(0)]]) {
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5, px = 1 / float2(pic.get_width(), pic.get_height()); float3 c = pic.sample(flat_smp, uv).rgb;
    float3 n = pic.sample(flat_smp, uv + float2(0, -px.y)).rgb, s = pic.sample(flat_smp, uv + float2(0, px.y)).rgb, w = pic.sample(flat_smp, uv + float2(-px.x, 0)).rgb, e = pic.sample(flat_smp, uv + float2(px.x, 0)).rgb;
    float3 lo = min(c, min(min(n, s), min(w, e))), hi = max(c, max(max(n, s), max(w, e))); c = clamp(c + (c - (n + s + w + e) * 0.25) * 0.45, lo, hi); // sharpen, without halos
    return float4(c, 1);
}

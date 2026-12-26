// shared.h is pasted in front of this file when it is compiled.
#include <metal_stdlib>
using namespace metal;

struct Vtx { packed_float3 p; packed_char4 n; packed_uchar4 c; };
struct Inst { packed_float3 p; float h, c, s; uint a, b; };
struct Frame {
    float4x4 vp, shadow[2], inv; // shadow: 0 near, 1 the whole world
    float4 eye, sun, fog;        // eye.w time; fog: x shadow softness, y eye height above the ground, z 1 when on foot, w density
    float4 scan, mark;           // scan: where a survey began, how far it has spread, how strong. mark: a ring on the ground, its middle, radius and strength
    float4 war[3];               // who holds the land: the beach and the way out to sea, then the front line, the edge of the area, its side and how strong, then the port, 1 while some of it is theirs, and how much the ends of the line curve back. It is war_front in war.c
    float4x4 hand;               // pickaxe to world
    float4 pal[PALETTE];
};
struct V { float4 pos [[position]]; float3 w; float2 uv; half3 n, col; half ao, sway; ushort mat [[flat]], style [[flat]], seed [[flat]]; };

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
    float3 c = mix(f.pal[P_HORIZON].rgb, f.pal[P_ZENITH].rgb, 1 - exp(-h * 12));
    return c + float3(1.0, 0.86, 0.62) * (pow(s, 10.0) * 0.08 + pow(s, 90.0) * 0.22 + smoothstep(0.9988, 0.9993, s) * 7.0);
}
// Keeps colours pure: only rolls off what would clip, plus a little extra saturation.
static float3 tone(float3 c) {
    c = max(mix(float3(dot(c, float3(0.2126, 0.7152, 0.0722))), c, 1.10), 0);
    return select(c, 0.76 + 0.24 * (1 - exp(-(c - 0.76) / 0.24)), c > 0.76);
}
// A survey turns the world into a chart, starting where you were and spreading out.
constant bool CHART [[function_constant(0)]]; // every program exists twice, so that this costs nothing while there is no survey and no ring on the ground
constant float3 INK = float3(0.0075, 0.0260, 0.0600);
static float charted(float2 p, constant Frame &f) { return !CHART || f.scan.w <= 0 ? 0 : f.scan.w * max(smoothstep(0.0, 20 + 0.05 * f.scan.z, f.scan.z - distance(p, f.scan.xy)), smoothstep(1800.0, 3600.0, f.scan.z)); } // in the end out to the horizon
static float3 blueprint(float3 c, float2 p, constant Frame &f) { // what things are drawn like on it
    if (!CHART || f.scan.w <= 0) return c;
    return mix(c, INK * 1.5 + float3(0.20, 0.44, 0.62) * dot(c, float3(0.30, 0.55, 0.15)), charted(p, f));
}
static float every(float x, float step, float thick) { // a line at every step, this many pixels thick, gone where they would run together
    float q = x / step, w = fwidth(q); return saturate(thick * 0.5 + 0.5 - abs(fract(q + 0.5) - 0.5) / max(w, 1e-6)) * (1 - smoothstep(0.18, 0.40, w)) * smoothstep(2e-6, 2e-5, w); // flat ground is not a line
}
static float3 held(float3 c, float3 w, constant Frame &f) { if (!CHART || f.war[1].w <= 0) return c; // only the land and what grows on it, so that buildings, ships and soldiers stand out; the war map: your land green, theirs red, a white line where the armies meet
    if (w.y < 0.10) return c;
    float2 A = float2(f.sun.w, f.fog.y), O = f.war[0].zw, p = w.xz; float land = smoothstep(0.10, 0.45, w.y), l = dot(c, float3(0.30, 0.55, 0.15)), px = 0.0022 * distance(w, f.eye.xyz) + 0.05;
    float area = f.war[1].z * (dot(p - f.war[2].xy, A) - f.war[1].y), side = max(abs(dot(p - f.war[0].xy, float2(O.y, -O.x))) - 100, 0.0), depth = dot(p - f.war[0].xy, O) - f.war[1].x - side * side * f.war[2].w; // over zero: their side
    float u = dot(p, A), jag = 9 * (abs(fract(u / 37) - 0.5) * 4 - 1) + 5 * (abs(fract(u / 13.7 + 0.3) - 0.5) * 4 - 1); depth += jag; area += jag; // a front is never a straight line
    float stage = f.war[2].z, line = stage < 0.5 ? 1e6 : min(depth, area), theirs = smoothstep(-px, px, line) * step(0.5, stage);
    float3 q = mix(float3(0.040, 0.400, 0.110), float3(0.640, 0.060, 0.030), theirs) * (0.45 + 2.6 * l); q *= 1 + 0.22 * theirs * (smoothstep(0.42, 0.5, abs(fract((p.x + p.y) / 16) - 0.5) * 2 * 0.5) * 2 - 1);
    c = mix(c, q, 0.74 * land * f.war[1].w); c = mix(c, float3(1.0), land * f.war[1].w * (1 - smoothstep(px, px * 2, abs(line)))); return mix(c, float3(1.0), 0.5 * land * f.war[1].w * (1 - smoothstep(px * 0.5, px, abs(area))));
}
static float3 haze(float3 c, float3 w, constant Frame &f, float k) {
    float3 d = w - f.eye.xyz; float l = length(d); d /= max(l, 1e-3);
    float3 air = f.pal[P_HORIZON].rgb * 0.96 + float3(1.0, 0.8, 0.5) * 0.10 * pow(saturate(dot(d, f.sun.xyz)), 6.0);
    if (CHART && f.scan.w > 0) { float gone = f.scan.z - distance(w.xz, f.scan.xy); air = mix(air, INK * 1.3, charted(w.xz, f)); if (gone > 0) c += float3(0.22, 0.75, 0.95) * f.scan.w * exp(-gone / (4 + 0.05 * f.scan.z)) * smoothstep(2600.0, 700.0, f.scan.z); }
    c = mix(c, air, 1 - exp(-max(l - 60, 0.0) * f.fog.w * k));
    if (CHART && f.mark.w > 0) { float r = distance(w.xz, f.mark.xy), t = 0.0024 * l + 0.03; c = mix(c, float3(1), f.mark.w * max(0.95 * (1 - smoothstep(t * 0.5, t, abs(r - f.mark.z))), 0.14 * (1 - smoothstep(f.mark.z - t, f.mark.z, r)))); }
    return c;
}
static float lit(float3 w, float3 n, constant Frame &f, depth2d<float> near, depth2d<float> far) {
    float slope = 1 - saturate(dot(n, f.sun.xyz));
    float3 q = (f.shadow[0] * float4(w + n * (0.035 + 0.17 * slope) * f.fog.x, 1)).xyz;
    float a = 1, b = 1, t = smoothstep(0.86, 0.97, max(abs(q.x), abs(q.y)));
    if (t < 1) {
        // Nine smooth samples that together cover five by five dots, weighted like a tent (Castano, The Witness).
        float size = near.get_width(); float2 uv = (q.xy * float2(0.5, -0.5) + 0.5) * size; float3 to = w - f.eye.xyz; a = 0;
        if (dot(to, to) > 6400) { for (int i = 0; i < 4; i++) a += near.sample_compare(cmp, (uv + (float2(i & 1, i >> 1) - 0.5) * 1.5) / size, q.z - 0.0004) * 0.25; } // far off, four are enough
        else { float2 base = floor(uv + 0.5), s = uv + 0.5 - base; base = (base - 0.5) / size;
        float3 wx = float3(4 - 3 * s.x, 7, 1 + 3 * s.x), wy = float3(4 - 3 * s.y, 7, 1 + 3 * s.y), ox = float3((3 - 2 * s.x) / wx.x - 2, (3 + s.x) / 7, s.x / wx.z + 2) / size, oy = float3((3 - 2 * s.y) / wy.x - 2, (3 + s.y) / 7, s.y / wy.z + 2) / size;
        for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) a += wx[i] * wy[j] * near.sample_compare(cmp, base + float2(ox[i], oy[j]), q.z - 0.0005);
        a /= 144; }
    }
    if (t > 0) {
        q = (f.shadow[1] * float4(w + n * (0.25 + 0.7 * slope), 1)).xyz;
        if (max(abs(q.x), abs(q.y)) < 1) { float2 uv = q.xy * float2(0.5, -0.5) + 0.5; float px = 1.0 / far.get_width(); b = 0;
            for (int i = 0; i < 4; i++) b += far.sample_compare(cmp, uv + (float2(i & 1, i >> 1) - 0.5) * 1.6 * px, q.z - 0.0005) * 0.25; }
    }
    return mix(a, b, t);
}
static float h1(uint2 p, uint s) { uint h = p.x * 0x9e3779b1u ^ p.y * 0x85ebca77u ^ s * 0xc2b2ae3du; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return float(h >> 8) * 0x1p-24; }
static float drift(float2 p, constant Frame &f, texture2d<float> noise) { // shade of passing clouds
    float v = noise.sample(rep, p / 2600 + f.eye.w * float2(0.0011, 0.0006), level(0)).r; return 1 - 0.34 * smoothstep(0.56, 0.70, v);
}
static float3 ambient(float3 n, constant Frame &f) { return mix(BOUNCE, SKY_L, n.y * 0.5 + 0.5) * (1 + 0.45 * f.fog.z); } // on foot your eyes get used to the shade

// ---- copies of models ----
static float3 sway(float3 p, float s, float t) {
    float g = sin(t * 1.2 + p.x * 0.05 + p.z * 0.04) + 0.45 * sin(t * 2.7 + p.x * 0.31 + p.z * 0.23);
    return p + float3(0.17, -0.03, 0.10) * g * s;
}
static float3 place(const device Inst &k, float3 p) { // rails bend and climb, and so do the cars on them: bit 30 of b, then 12 bits for each
    if (k.b >> 30 == 1) { p.z += (float(k.b >> 12 & 4095) - 2048) / 16384 * p.x * p.x / 2; float3 q = float3(k.p) + float3(p.x * k.c - p.z * k.s, p.y * k.h, p.x * k.s + p.z * k.c); q.y += (float(k.b & 4095) - 2048) / 4096 * p.x * length(float2(k.c, k.s)); return q; }
    return float3(k.p) + float3(p.x * k.c - p.z * k.s, p.y * k.h, p.x * k.s + p.z * k.c); }
vertex V scene_v(uint id [[vertex_id]], uint n [[instance_id]], const device Vtx *v [[buffer(0)]], constant Frame &f [[buffer(1)]], const device uint *list [[buffer(3)]], const device Inst *inst [[buffer(5)]]) {
    Vtx i = v[id]; const device Inst &k = inst[list[n]]; ushort m = ushort(i.n.w); V o; o.uv = 0; o.style = 0; o.seed = 0; float3 q = float3(i.p), c = float3(uchar3(i.c[0], i.c[1], i.c[2])) / 255, N = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2]))) / 127;
    if (CHART && k.b >> 31) q *= 1 - charted(float2(k.p[0], k.p[2]), f); // plants fold away so you can see the ground
    float3 w = place(k, q); N = normalize(float3(N.x * k.c - N.z * k.s, N.y, N.x * k.s + N.z * k.c)); o.ao = half(mix(0.62, 1.0, saturate(q.y * k.h / 2.2))); o.sway = 0;
    if (m == MAT_LEAF || m == MAT_CROWN) { float a = float(i.c[3]) / 255; w = sway(w, a, f.eye.w); float3 b = c * 255 / 128; o.col = half3(hex(k.a) * b * b); o.ao = 1; o.sway = half(a); }
    else if (m == MAT_PAINT || m == MAT_TRIM || m == MAT_ROCK) { float3 b = c * 255 / 128; o.col = half3(hex(m == MAT_TRIM ? k.b : k.a) * b * b); }
    else if (m == MAT_WALL) { float b = c.r * 255 / 128; o.style = ushort(i.c[3]); o.col = half3(hex(i.c[3] & W_B ? k.b : k.a) * b * b); o.uv = float2(i.c[1], i.c[2]) / 16; uint st = i.c[3] & 127; o.seed = st >= W_BOX ? ushort((k.a & 0xfff) * 16 + i.c[0]) : ushort(list[n]); }
    else if (m == MAT_ROOF) { float r = h1(uint2(list[n], 3), 11); o.col = half3(mix(lin(c), hex(k.b) * 0.92 + 0.03, r < 0.42 ? 0 : r < 0.70 ? 0.42 : 0.80)); }
    else if (m == MAT_FAR) { o.col = half3(mix(hex(k.a) * 1.3, hex(k.b) * 0.75 + hex(k.a) * 0.3, c.r * 0.7)); o.ao = 1; }
    else o.col = half3(lin(c));
    if (m == MAT_BARK) { o.style = ushort(i.c[3]); o.uv = float2(0, q.y * k.h); }
    uint moves = m == MAT_WALL || m == MAT_LEAF || m == MAT_CROWN || m == MAT_BARK ? 0 : i.c[3]; float t = f.eye.w;
    if (moves & X_FLOAT) { float a = k.p.x * 0.13 + k.p.z * 0.17, roll = 0.045 * sin(t * 1.05 + a), pitch = 0.030 * sin(t * 0.8 + a * 1.7); float2 fwd = float2(k.c, k.s); w += float3(-fwd.y, 0, fwd.x) * -roll * q.y + float3(fwd.x, 0, fwd.y) * pitch * q.y; w.y += 0.10 * sin(t * 0.9 + a) + roll * q.z - pitch * q.x; }
    if (moves & X_FLAG) { float a = q.x * 1.5 - t * 4.2; w += float3(-k.s, 0, k.c) * sin(a) * 0.09 * q.x; w.y -= 0.02 * q.x * q.x * (1 + 0.3 * sin(a * 0.5)); c *= 0.90 + 0.16 * cos(a); o.col = half3(lin(c)); }
    if (m == MAT_HAND) { w = (f.hand * float4(q, 1)).xyz; N = (f.hand * float4(N, 0)).xyz; o.ao = 1; }
    o.w = w; o.n = half3(N); o.mat = m; o.pos = f.vp * float4(w, 1);
    if (m == MAT_WIRE) { // k.a: how much higher the far end is, in centimetres above -327.68 m. k.b: 1, 2: the wires meet at the near, the far end. 4: power flows. From bit 8: how far along the line it starts, in decimetres
        const float L = length(float2(k.c, k.s)), up = float(k.a) * 0.01 - 327.68, x = i.p[0], at = x * L + float(k.b >> 8) * 0.1; const float3 side = float3(-k.s, 0, k.c) / max(L, 0.01) * q.z * (k.b & 1 ? x : 1) * (k.b & 2 ? 1 - x : 1);
        float4 P[3]; for (int e = 0; e < 3; e++) { const float t = x + (e - 1) * 0.02; P[e] = f.vp * float4(float3(k.p) + side + float3(t * k.c, t * up - 4 * t * (1 - t) * k.h, t * k.s), 1); }
        const float tall = length(float3(f.vp[0][1], f.vp[1][1], f.vp[2][1])), aspect = tall / length(float3(f.vp[0][0], f.vp[1][0], f.vp[2][0])), w1 = P[1].w; float2 d = (P[2].xy * P[0].w - P[0].xy * P[2].w) * float2(aspect, 1); d = normalize(d + 1e-6);
        const float spark = k.b & 4 ? pow(saturate(0.5 + 0.5 * cos((at - t * 14) * 0.11)), 30.0) : 0, wide = max(0.028 * tall / max(w1, 0.1), 0.0008 * (1 - smoothstep(900.0, 1500.0, w1))) * (1 + 1.3 * spark);
        o.pos = P[1]; o.pos.xy += float2(-d.y / aspect, d.x) * wide * w1 * float(char(i.n[2])) / 127; o.w = float3(k.p) + side + float3(x * k.c, x * up, x * k.s); o.n = half3(0, 1, 0); o.ao = 1; o.mat = MAT_SOLID; o.col = half3(mix(lin(c), float3(1.0, 0.86, 0.42) * 1.5, spark));
    }
    if (m == MAT_HAND) { o.pos.z = o.pos.z * 0.05 + 0.95 * o.pos.w; o.w = f.eye.xyz; } // always in front of walls
    return o;
}

// ---- walls: windows, planks and containers are drawn here, pixel by pixel ----
static float band(float x, float a, float b, float w) { // of a pattern that repeats every 1: how much of a pixel, w wide, lies between a and b
    float2 p = x + float2(0.5, -0.5) * w, i = floor(p); p = i * (b - a) + clamp(p - i - a, 0.0, b - a); return (p.x - p.y) / w;
}
constant uint BOXES[8] = {0xe0452e, 0x1b8f9c, 0xf0ae2c, 0x23508c, 0xe6e0d2, 0xe8702a, 0x4a8f56, 0x8f3b32};
struct Face { float3 c; float glass; }; // glass: how much of it mirrors the sky
constant uint PAINT[6] = {0x4f7a5c, 0x6b4a33, 0x3f7f86, 0x7d8f8a, 0x86563a, 0x51708c}, DOOR[4] = {0x6b4426, 0x4a6f63, 0x3d6f86, 0x7a3b26}; // shutters and shop doors
static Face face(float3 c, float2 q, float2 w, uint style, uint seed) {
    uint st = style & 127; float2 at = floor(q); uint2 cell = uint2(int2(at) + 64); float blur = saturate(max(w.x, w.y) * 2.2 - 0.2), r = h1(cell, seed), r2 = h1(cell, seed + 7u); Face o = {c, 0};
    const float3 white = float3(0.88, 0.85, 0.78), room = float3(0.030, 0.075, 0.095), cloth = float3(0.62, 0.55, 0.44);
    if (st >= W_WINDOW && st <= W_SHOP) {
        float4 b = st == W_WINDOW ? float4(0.24, 0.76, 0.25, 0.80) : st == W_WIDE ? float4(0.05, 0.95, 0.27, 0.80) : st == W_GLASS ? float4(0.02, 0.98, 0.03, 0.76) : float4(0.07, 0.93, 0.04, 0.70); float t = st == W_GLASS ? 0.018 : 0.040;
        float hole = band(q.x, b.x, b.y, w.x) * band(q.y, b.z, b.w, w.y), pane = band(q.x, b.x + t, b.y - t, w.x) * band(q.y, b.z + t, b.w - t, w.y), bars = st == W_WINDOW || st == W_SHOP ? band(q.x, 0.488, 0.512, w.x) : st == W_WIDE ? band(q.x, 0.34, 0.36, w.x) + band(q.x, 0.64, 0.66, w.x) : 0; pane *= 1 - bars;
        float3 in = mix(room, room * 2.2, saturate(q.y - at.y)); float cover = st == W_GLASS ? 0 : r < 0.30 ? band(q.y, b.w - t - (b.w - b.z) * (0.20 + 0.65 * r2), b.w - t, w.y) : r < 0.62 ? band(q.x, b.x + t, b.x + t + (b.y - b.x) * (0.12 + 0.16 * r2), w.x) + band(q.x, b.y - t - (b.y - b.x) * (0.12 + 0.16 * r2), b.y - t, w.x) : 0;
        in = mix(in, cloth * (0.7 + 0.5 * r2), mix(saturate(cover), 0.22, blur) * (st == W_SHOP ? 0.25 : 0.80)); if (st == W_SHOP) in = mix(in, float3(0.55, 0.30, 0.12) * (0.4 + 0.9 * r2), 0.45 * band(q.y, 0.06, 0.42, w.y)); // goods in the window
        in *= 1 - 0.55 * band(q.y, b.w - t - 0.075, b.w - t, w.y); // the wall above throws a shadow
        if (st == W_GLASS) { o.c = mix(c * 1.25, c * 0.42 * (0.85 + 0.3 * r), band(q.x, 0.02, 0.98, w.x) * band(q.y, 0.77, 0.99, w.y)); in = mix(in, c * 0.30, 0.55); }
        else { o.c = mix(c, c * 0.80, band(q.y, 0.985, 1.0, w.y) + band(q.y, 0, 0.015, w.y)); o.c = mix(o.c, white, saturate(hole + (st == W_SHOP ? 0 : band(q.x, b.x - 0.035, b.y + 0.035, w.x) * band(q.y, b.z - 0.05, b.z, w.y)))); o.c *= 1 - 0.30 * band(q.x, b.x, b.y, w.x) * band(q.y, b.z - 0.085, b.z - 0.05, w.y); }
        if (st == W_SHOP) { float sign = band(q.x, 0.07, 0.93, w.x) * band(q.y, 0.755, 0.93, w.y); uint k = uint(h1(uint2(cell.x, 1), seed) * 7.99); float word = band(q.x, 0.16, 0.18 + 0.60 * r2, w.x) * band(q.x * 11, 0.18, 0.82, w.x * 11) * band(q.y, 0.80, 0.885, w.y); o.c = mix(o.c, hex(BOXES[k]) * 0.95, sign); o.c = mix(o.c, k == 4 ? float3(0.05, 0.12, 0.16) : white, word); }
        o.c = mix(o.c, in, pane); o.glass = pane * (st == W_GLASS ? 1.0 : 0.62) * (0.75 + 0.5 * mix(r2, 0.5, blur)); return o;
    }
    if (st == W_SHUTTER) { // a tall window with louvred shutters: open, closed or missing, under a stone hood
        const float3 paint = hex(PAINT[uint(h1(uint2(5, 9), seed) * 5.99)]) * (0.82 + 0.3 * r2); const bool round = h1(uint2(3, 4), seed) < 0.45; const float2 p = q - at;
        const float top = round ? 0.74 + 0.085 * sqrt(max(0.0, 1 - (p.x - 0.5) * (p.x - 0.5) / 0.0324)) : 0.80, hole = band(q.x, 0.32, 0.68, w.x) * band(q.y, 0.16, top, w.y), rim = band(q.x, 0.28, 0.72, w.x) * band(q.y, 0.13, top + 0.035, w.y);
        const float slats = 1 - 0.34 * (1 - smoothstep(0.2, 0.6, w.y * 26)) * smoothstep(0.35, 0.65, abs(fract(q.y * 26) - 0.5) * 2) - 0.10 * smoothstep(0.2, 0.6, w.y * 26), split = 1 - 0.5 * band(q.x, 0.494, 0.506, w.x), rail = band(q.y, 0.455, 0.485, w.y); const float3 leaf = paint * mix(slats, 1.05, rail);
        o.c = mix(c, c * 0.62, 0.55 * band(q.x, 0.27, 0.75, w.x) * band(q.y, 0.085, 0.13, w.y)); o.c = mix(o.c, white * 0.94, rim);
        if (r < 0.34) o.c = mix(o.c, leaf * split, hole); // closed
        else if (r > 0.94) o.c = mix(o.c, c * 0.72, hole); // walled up long ago
        else { float3 in = mix(room * 0.7, cloth * (0.55 + 0.5 * r2), r2 < 0.35 ? 0.75 * band(q.x, 0.32, 0.41 + 0.2 * r2, w.x) : 0); const float bars = band(q.x, 0.494, 0.506, w.x) + band(q.y, 0.60, 0.612, w.y); in = mix(in, paint * 0.8, saturate(bars)); in *= 1 - 0.5 * band(q.y, top - 0.06, top, w.y); o.c = mix(o.c, in, hole); o.glass = 0.35 * hole * (1 - saturate(bars));
            const float side = band(q.x, 0.13, 0.305, w.x) + (r > 0.46 ? band(q.x, 0.695, 0.87, w.x) : 0); o.c = mix(o.c, o.c * 0.62, saturate(band(q.x, 0.15, 0.325, w.x) + band(q.x, 0.715, 0.89, w.x) * float(r > 0.46)) * band(q.y, 0.13, 0.72, w.y) * (1 - rim)); o.c = mix(o.c, leaf, saturate(side) * band(q.y, 0.16, 0.74, w.y)); }
        return o;
    }
    if (st == W_ARCH) { // the ground floor: arches with shops, doors or nothing behind them
        const float2 p = q - at; const float top = 0.52 + 0.27 * sqrt(max(0.0, 1 - (p.x - 0.5) * (p.x - 0.5) / 0.1156)), hole = band(q.x, 0.16, 0.84, w.x) * band(q.y, 0, top, w.y), rim = band(q.x, 0.10, 0.90, w.x) * band(q.y, 0, top + 0.055, w.y) * step(0.0, 0.17 - (p.x - 0.5) * (p.x - 0.5));
        if (r < 0.30) { const float hw = band(q.x, 0.36, 0.64, w.x) * band(q.y, 0.42, 0.74, w.y); o.c = mix(c, white * 0.9, band(q.x, 0.33, 0.67, w.x) * band(q.y, 0.39, 0.77, w.y)); o.c = mix(o.c, room * (1 + 3 * band(q.x * 9, 0, 0.25, w.x * 9)), hw); return o; } // a small barred window
        o.c = mix(c, c * 1.16, rim); float3 in; const float planks = 0.85 + 0.25 * mix(h1(uint2(uint(q.x * 12), 3), seed), 0.5, saturate(w.x * 12));
        if (r < 0.66) { in = hex(DOOR[uint(r2 * 3.99)]) * planks * (1 - 0.6 * band(q.x, 0.493, 0.507, w.x)) * (1 - 0.35 * band(q.y, 0.50, 0.53, w.y)); }
        else { in = room * 0.6 + float3(0.10, 0.055, 0.02) * saturate(1 - q.y * 1.2); const float2 s = q * float2(1, 7); const uint row = uint(int(floor(s.y)) + 64); const float n = 5 + 9 * h1(uint2(row, 1), seed + 3u), u = q.x * n; const uint g = uint(int(floor(u)) + 64); // three shelves: sacks, bolts of cloth, tins
            const float tall = 0.45 + 0.38 * h1(uint2(g, row), seed + 5u), near = 1 - saturate(max(w.x * n, w.y * 7) - 0.3); const float3 goods = mix(float3(0.34, 0.24, 0.13), hex(BOXES[uint(h1(uint2(g, row), seed + 3u) * 7.99)]), 0.42) * (0.34 + 0.25 * h1(uint2(row, g), seed)); const float shelf = band(q.x, 0.18, 0.82, w.x) * band(q.y, 0.0, 0.43, w.y);
            in = mix(in, goods, 0.9 * near * shelf * band(fract(u), 0.07, 0.93, w.x * n) * band(fract(s.y), 0.0, tall, w.y * 7)); in = mix(in, float3(0.22, 0.12, 0.06), shelf * band(fract(s.y), 0.88, 1.0, w.y * 7)); in *= 1 - 0.5 * band(q.y, top - 0.10, top, w.y); }
        o.c = mix(o.c, in, hole); return o;
    }
    if (st == W_THATCH) { o.c = mix(float3(0.42, 0.29, 0.13), float3(0.50, 0.39, 0.22), h1(uint2(7, 7), seed)); // palm leaves in shaggy layers, every straw its own length and shade
        const float n = 4.5, u = q.x * 34, thin = saturate(w.x * 34 - 0.3), a = mix(h1(uint2(uint(int(floor(u)) + 64), 3), seed), 0.5, thin), b = mix(h1(uint2(uint(int(floor(u * 0.31 + 0.4)) + 64), 5), seed), 0.5, saturate(w.x * 11 - 0.3)), y = q.y * n + 0.42 * (a - 0.5) + 0.35 * (b - 0.5), k = saturate(w.y * n * 1.3 - 0.2);
        const float one = mix(h1(uint2(uint(int(floor(u)) + 64), uint(int(floor(y)) + 64)), seed), 0.5, thin), round = mix(1.0, 0.72 + 0.36 * sin(3.1416 * fract(u)), 1 - thin); o.c *= (0.76 + 0.42 * one) * round * mix(0.52 + 0.56 * smoothstep(0.0, 0.42, fract(y)), 0.92, k) * 1.10; return o; }
    if (st == W_SHEET) { float k = 1 - smoothstep(0.12, 0.45, w.x * 7); o.c *= (1 + 0.17 * k * cos(q.x * 6.2832 * 7)) * (1 - 0.22 * band(q.x, 0, 0.012, w.x)) * (0.95 + 0.10 * mix(h1(uint2(cell.x, 3), seed), 0.5, blur)); }
    else if (st == W_PLANK) { float y = q.y * 7, k = saturate(w.y * 7 * 1.2 - 0.2); o.c *= (0.90 + 0.20 * mix(h1(uint2(cell.x, uint(int(floor(y)) + 64)), seed), 0.5, k)) * (1 - 0.45 * band(y, 0, 0.10, w.y * 7)); }
    else if (st == W_TILE) { float2 a = q * float2(7, 4), wa = w * float2(7, 4); a.x += 0.5 * (int(floor(a.y)) & 1); float k = saturate(max(wa.x, wa.y) * 1.2 - 0.2), arch = sin(3.1416 * fract(a.x)); o.c *= (0.86 + 0.28 * mix(h1(uint2(int2(floor(a)) + 64), seed), 0.5, k)) * mix(0.74 + 0.40 * arch, 0.99, k) * (1 - 0.42 * band(a.y, 0.84, 1.0, wa.y)); }
    else if (st == W_STRIPE) o.c = mix(white * 1.06, c, band(q.x, 0, 0.5, w.x));
    else if (st >= W_BOX) {
        uint lane = seed & 7, id = seed >> 3, row; float along, up; float wa, wu; int2 g = int2(at); bool side = st == W_BOX;
        if (side) { row = g.y; along = q.x; up = q.y; wa = w.x; wu = w.y; } else if (st == W_BOXTOP) { row = lane; lane = g.x; along = q.y; up = q.x; wa = w.y; wu = w.x; } else if (style & W_B) { row = g.y; lane = g.x; along = q.x; up = q.y; wa = w.x; wu = w.y; } else { row = g.x; lane = g.y; along = q.y; up = q.x; wa = w.y; wu = w.x; }
        uint k = uint(h1(uint2(lane, row), id) * 7.99); float3 col = mix(hex(BOXES[k]) * (0.85 + 0.25 * h1(uint2(lane, row), id + 5u)), float3(0.30, 0.17, 0.12), saturate(max(wa, wu) - 0.5));
        float n = side || st == W_BOXTOP ? 34 : 9, ribs = (1 - smoothstep(0.15, 0.5, wa * n)) * 0.13 * sign(cos(along * 6.2832 * n)); col *= 1 + ribs * band(up, 0.07, 0.93, wu) * band(along, side ? 0.015 : 0.06, side ? 0.985 : 0.94, wa);
        if (!side && st != W_BOXTOP) col *= 1 - 0.35 * (band(along, 0.48, 0.52, wa) + band(along, 0.26, 0.29, wa) + band(along, 0.71, 0.74, wa)); // doors at the end
        if (side && h1(uint2(lane, row), id + 9u) < 0.55) col = mix(col, k == 4 ? hex(0x1b596e) : white, 0.85 * band(along, 0.60, 0.90, wa) * band(up, 0.36, 0.66, wu) * band(along * 26, 0.2, 0.85, wa * 26)); // a name
        o.c = col * (1 - 0.6 * (1 - band(up, 0.02, 0.98, wu))) * (1 - 0.35 * (1 - band(along, side || st == W_BOXTOP ? 0.004 : 0.02, side || st == W_BOXTOP ? 0.996 : 0.98, wa)));
    }
    return o;
}
static float3 slabs(float2 p, float px, constant Frame &f, float mid, float small, float fine) { // the port's concrete, its seams in line with the quay
    float2 q = float2(p.x * f.sun.w + p.y * f.fog.y, p.y * f.sun.w - p.x * f.fog.y) / 5; float w = px / 5, seam = saturate(band(q.x, 0, 0.012, w) + band(q.y, 0, 0.012, w)), one = h1(uint2(int2(floor(q)) + 5000), 7) - 0.5;
    return float3(0.50, 0.46, 0.40) * (0.90 + 0.18 * small + 0.12 * fine + 0.12 * one - 0.22 * smoothstep(0.10, 0.24, mid)) * (1 - 0.35 * seam);
}
static float3 thing(float3 c, float3 w, constant Frame &f, float k) { return haze(blueprint(c, w.xz, f), w, f, k); } // anything that stands on the land
static float3 aged(float3 c, float2 p, float px, float bare, float up, uint seed, texture2d<float> noise) { // lime plaster over coral stone: stained by rain, damp at the foot, fallen off in places. bare 1: no plaster left
    const float row = floor(p.y / 0.42), shift = h1(uint2(uint(int(row) + 4096), 5), 3) * 0.9; float2 g = float2((p.x + shift) / (0.55 + 0.3 * h1(uint2(uint(int(row) + 4096), 6), 3)), p.y / 0.42); const float far = saturate(px * 3.2 - 0.25), r = h1(uint2(int2(floor(g)) + 4096), 9); const float2 e = abs(fract(g) - 0.5) * 2;
    const float joint = smoothstep(0.80, 0.97, max(e.x, e.y)) * (1 - far); const float3 stone = mix(c * 0.74, float3(0.36, 0.29, 0.20), 0.45) * (0.78 + 0.42 * mix(r, 0.5, far)) * (1 - 0.38 * joint);
    const float a = noise.sample(rep, p / 13 + seed * 0.37).g, b = noise.sample(rep, p / 8 + seed * 0.11).b, lost = a * 0.75 + b * 0.25 + 0.07 * smoothstep(0.35, 0.0, up), fallen = max(bare, smoothstep(0.665, 0.68, lost));
    c = mix(c * (1 - 0.10 * smoothstep(0.56, 0.66, lost)), stone, fallen);
    const float run = noise.sample(rep, float2(p.x / 9, p.y / 60) + seed * 0.23).b; c *= 1 - 0.13 * smoothstep(0.45, 0.80, run); // rain
    return mix(c, c * float3(0.60, 0.62, 0.52), 0.55 * smoothstep(0.30, 0.0, up + 0.25 * (b - 0.5)) * (1 - bare * 0.4));
}
fragment float4 scene_f(V i [[stage_in]], bool front [[front_facing]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> noise [[texture(5)]], texture2d<float> detail [[texture(6)]]) {
    float3 n = normalize(float3(i.n)), c = float3(i.col); float d = dot(n, f.sun.xyz); float2 wide = max(fwidth(i.uv), 1e-4);
    if (i.mat == MAT_CLOUD) { // no shadows: they are kilometres away
        float l = saturate(d * 0.42 + 0.40) * 0.62 + 0.38 * saturate(c.r * 2.2); c = mix(float3(0.42, 0.58, 0.86), float3(0.98, 0.96, 0.94), smoothstep(0.12, 0.78, l)); if (CHART) c *= 1 - 0.72 * charted(i.w.xz, f); return float4(tone(thing(c, i.w, f, 0.16)), 1);
    }
    if (i.mat == MAT_FAR) return float4(tone(thing(c * (SUN * saturate(d) + ambient(n, f)), i.w, f, 1.9)), 1);
    const bool behind = i.mat == MAT_CLOTH && d < 0; if (behind) { n = -n; d = -d; } // the sun shines through a sail
    float chart = charted(i.w.xz, f), s = d > -0.25 && chart < 0.998 ? lit(i.w, n, f, near, far) * drift(i.w.xz, f, noise) : 0; if (CHART) s = mix(s, 1.0, chart); // no shadows on a chart
    float3 e = normalize(f.eye.xyz - i.w);
    if (i.mat == MAT_CROWN) { // a crown seen from further away: clumps of leaves with dark gaps between them
        float3 an = abs(n); float2 q = an.y > max(an.x, an.z) ? i.w.xz : an.x > an.z ? i.w.zy : i.w.xy; float a = detail.sample(rep, q / 13.5).r, b = noise.sample(rep, q / 23).b;
        c *= (0.36 + 0.98 * a) * (0.78 + 0.44 * b); d += (a - 0.6) * 0.5;
    }
    if (i.mat == MAT_LEAF || i.mat == MAT_CROWN) { // light wraps around leaves and glows through them
        float l = saturate(d * 0.72 + 0.28), through = pow(saturate(dot(-e, f.sun.xyz)), 3.0) * 0.36 + 0.09;
        c *= SUN * s * (l + through * float3(0.98, 1.05, 0.45)) + ambient(n, f) * (1.40 + 0.75 * f.fog.z);
        return float4(tone(thing(held(c, i.w, f), i.w, f, 1)), 1);
    }
    if (i.mat == MAT_SLAB) { float2 p = i.w.xz; c = slabs(p, max(length(fwidth(p)) * 0.6, 1e-3), f, noise.sample(rep, float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) / 73).b - 0.5, noise.sample(rep, p / 17).b - 0.5, noise.sample(rep, p / 3.1).b - 0.5); }
    if (i.mat == MAT_ROCK) { float3 an = abs(n); float2 q = an.y > max(an.x, an.z) ? i.w.xz : an.x > an.z ? i.w.zy : i.w.xy; const float a = noise.sample(rep, q / 11).b, b = noise.sample(rep, q / 2.7).g, bed = noise.sample(rep, float2(q.x / 47, i.w.y / 2.6 + q.x * 0.03)).b, near_ = saturate(1.5 - length(fwidth(q)) * 9); c *= (0.84 + 0.32 * detail.sample(rep, q / 9).g) * mix(1.0, 0.72 + 0.56 * b, 0.4 + 0.6 * near_) * (0.80 + 0.40 * smoothstep(0.30, 0.70, bed)); d = saturate(d * (0.80 + 0.40 * b)); c = mix(c, c * float3(0.70, 0.80, 0.54), 0.6 * smoothstep(0.5, 0.9, n.y) * smoothstep(0.42, 0.66, a)); }
    if (i.mat == MAT_BARK) { // cracks that run up the trunk, or the rings old palm leaves left behind
        const float2 q = float2(abs(n.x) > abs(n.z) ? i.w.z : i.w.x, i.w.y); const float a = noise.sample(rep, float2(q.x / 2.3, q.y / 13)).b, b = noise.sample(rep, q / 5).g;
        if (i.style == 1) { const float y = i.uv.y * 6.5 + 0.7 * b, k = 1 - smoothstep(0.25, 0.7, fwidth(y)); c *= (0.78 + 0.40 * a) * mix(0.92, 0.62 + 0.46 * smoothstep(0.0, 0.30, fract(y)) , k); }
        else c *= (0.45 + 1.0 * smoothstep(0.25, 0.70, a)) * (0.80 + 0.40 * b);
    }
    if (behind) c *= float3(0.86, 0.79, 0.66);
    float glass = i.mat == MAT_GLASS ? 1 : 0;
    if (i.mat == MAT_WALL) {
        const uint st = i.style & 127; const float2 at = float2(i.w.x * n.z - i.w.z * n.x, i.w.y); if (st >= W_SHUTTER && st <= W_CORAL) c = aged(c, at, max(length(fwidth(i.w)) * 0.7, 1e-3), st == W_CORAL ? 1.0 : 0.0, i.uv.y, i.seed, noise);
        Face q = face(c, i.uv, wide, i.style, i.seed); c = q.c * (0.93 + 0.13 * noise.sample(rep, float2(i.w.x + i.w.z, i.w.y) / 19).g); glass = q.glass;
        if (st == W_SHEET || st == W_THATCH) { const float a = noise.sample(rep, i.w.xz / 23).g, b = noise.sample(rep, i.w.xz / 5.3).b; c = mix(c, st == W_SHEET ? float3(0.24, 0.085, 0.035) : c * 0.62, (st == W_SHEET ? 0.60 : 0.5) * smoothstep(0.54, 0.74, a * 0.55 + b * 0.45)); } // rust, and damp straw
    }
    float3 r = c * (SUN * saturate(d) * s + ambient(n, f) * float(i.ao));
    if (glass > 0) { float fr = (0.13 + 0.75 * pow(1 - saturate(dot(e, n)), 4.0)) * glass; float3 b = reflect(-e, n); float down = saturate(-b.y * 1.6); b.y = abs(b.y); r = mix(r, mix(sky(b, f) * 0.85, float3(0.10, 0.19, 0.20), down), fr); r += SUN * s * pow(saturate(dot(b, f.sun.xyz)), 120.0) * 1.4 * glass * (1 - down); }
    if (i.mat == MAT_GLOW) r = c * 1.5;
    if (i.mat == MAT_SLAB || i.mat == MAT_BARK || i.mat == MAT_ROCK) r = held(r, i.w, f); return float4(tone(thing(r, i.w, f, 1)), 1);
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
static float3 chart_land(float3 c, float3 w, float3 n, float4 ore, constant Frame &f) {
    float3 q = mix(float3(0.013, 0.062, 0.112), float3(0.075, 0.250, 0.370), saturate(w.y / 170)) * (0.50 + 0.80 * saturate(dot(n, f.sun.xyz))) + float3(0.030, 0.070, 0.095) * dot(c, float3(0.4, 0.5, 0.1));
    q = mix(q, float3(0.36, 0.72, 0.90), max(every(w.y, 10, 1.1) * 0.34, every(w.y, 50, 2.0) * 0.72)); q = mix(q, float3(0.62, 0.90, 1.0), 0.9 * (1 - smoothstep(0.0, 1.0, abs(w.y - 0.05) / max(fwidth(w.y) * 1.6, 0.02)))); // the coast
    const uint O[3] = ORE_LIGHT; float hatch = every(w.x + w.z, 7, 1.6);
    for (int i = 0; i < 3; i++) { float v = ore[i], aa = max(fwidth(v), 1e-4), in = smoothstep(0.5 - aa, 0.5 + aa, v); float3 o = hex(O[i]); q += o * 0.16 * smoothstep(0.30, 0.5, v) * (1 - in); q = mix(q, o * (0.34 + 0.55 * saturate((v - 0.5) * 3.2) + 0.22 * hatch), in * 0.90); q = mix(q, o * 1.25 + 0.10, 1 - smoothstep(1.0, 2.2, abs(v - 0.5) / aa)); }
    return q;
}
static float over(float x, float edge, float soft) { return smoothstep(edge - soft, edge + soft, x); }

static float3 meadow(float dry, float small, float mid, constant Frame &f) { return mix(f.pal[P_LUSH].rgb, f.pal[P_DRY].rgb, smoothstep(0.35, 0.80, dry)) * (1 + 0.42 * small + 0.30 * mid); }
static float3 flags(float2 p, float px, constant Frame &f, float mid, float small, float fine) { // the lanes of Stone Town: worn coral flagstones, sand in the joints and where stones are missing
    const float row = floor(p.y / 0.72), long_ = 0.75 + 0.7 * h1(uint2(uint(int(row) + 9000), 2), 5); const float2 q = float2(p.x / long_ + 3.7 * h1(uint2(uint(int(row) + 9000), 3), 5), p.y / 0.72), w = float2(px / long_, px / 0.72); const uint2 cell = uint2(int2(floor(q)) + 9000); const float r = h1(cell, 6), blur = saturate(max(w.x, w.y) * 1.6 - 0.25);
    const float seam = saturate(band(q.x, 0, 0.055 / long_, w.x) + band(q.y, 0, 0.075, w.y)), lost = smoothstep(0.13, 0.17, mid + 0.35 * small + 0.10 * (r - 0.5)); const float3 sand = f.pal[P_SOIL].rgb * 0.96 * (1 + 0.35 * small + 0.45 * fine), stone = mix(float3(0.50, 0.44, 0.35), float3(0.60, 0.53, 0.42), mix(r, 0.5, blur)) * (0.92 + 0.20 * small + 0.34 * fine);
    return mix(mix(stone, sand * 0.72, seam * 0.75), sand, lost);
}

fragment float4 land_f(L i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> land [[texture(2)]], texture2d<float> soil [[texture(3)]], texture2d<float> noise [[texture(5)]], texture2d<float> detail [[texture(6)]], texture2d<float> roads [[texture(7)]], texture2d<float> ore [[texture(8)]]) {
    float2 p = i.w.xz, uv = uv_of(p); float px = max(length(fwidth(p)) * 0.6, 1e-3); float y = i.w.y; float4 a = land.sample(smp, uv), b = soil.sample(smp, uv);
    float3 sn; sn.xz = (a.xy * 255 - 127.5) / 127; sn.y = sqrt(max(1 - dot(sn.xz, sn.xz), 0.0)); float3 fn = normalize(cross(dfdx(i.w), dfdy(i.w))); if (dot(fn, sn) < 0) fn = -fn;
    float dug = smoothstep(0.10, 0.30, float(i.deep)), deep = saturate((float(i.deep) - 0.353) / 0.647); if (dot(i.n, i.n) > 0.1) sn = normalize(i.n);
    float4 big = noise.sample(rep, p / 310) - 0.5, mid = noise.sample(rep, float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) / 73) - 0.5, small = noise.sample(rep, p / 17) - 0.5;
    constant float4 *C = f.pal;
    // Ground: grass that dries out in patches, forest floor, bare earth, sand.
    float dry = saturate(b.z + 0.55 * mid.g + 0.35 * big.g), wild = a.w;
    float3 g = meadow(dry, small.b, mid.b, f); const float close = 1 - smoothstep(0.012, 0.05, px); float fine = 0, grit = 0; if (px < 0.05) { fine = (noise.sample(rep, p / 3.1).b - 0.5) * close; grit = (noise.sample(rep, float2(p.y, p.x) / 1.13).g - 0.5) * close; g *= 1 + 0.55 * fine + 0.45 * grit; } g = mix(g, C[P_FLOOR].rgb * (1 + 0.5 * small.g), over(wild + 0.35 * mid.r + 0.2 * small.g, 0.42, 0.16) * 0.92);
    float bare = over(b.y + 0.55 * mid.g + 0.30 * small.g, 0.52, 0.09) * (1 - 0.6 * wild); float3 e = C[P_SOIL].rgb * (1 + 0.45 * small.g + 0.3 * mid.b + 0.5 * fine + 0.35 * grit); if (C[P_SOIL].w > 1.5 && b.y > 0.90) e = mix(e, flags(p, px, f, mid.g, small.g, fine), smoothstep(0.90, 0.97, b.y) * (1 - wild)); g = mix(g, e, bare);
    // Rock: flat layers across the face, patches of stone inside them, and every facet its own shade.
    float yy = y + 3.0 * big.r + 1.2 * mid.r, turn = smoothstep(0.35, 0.65, abs(sn.x) / (abs(sn.x) + abs(sn.z) + 1e-4)); float stone = mix(detail.sample(rep, float2(p.x / 34, yy / 26)).g, detail.sample(rep, float2(p.y / 34, yy / 26)).g, turn) - 0.5;
    float layer = noise.sample(rep, float2(yy / 130, 0.37), level(1.5)).r - 0.5, thin = noise.sample(rep, float2(yy / 90, 0.71), level(1)).g - 0.5, facet = fract(sin(dot(floor(fn * 6 + 0.5), float3(12.9898, 78.233, 37.719))) * 43758.5453);
    float3 k = mix(C[P_ROCK2].rgb, C[P_ROCK1].rgb, smoothstep(-0.30, 0.05, layer + 0.35 * stone + 0.5 * mid.b)); k = mix(k, C[P_ROCK3].rgb, smoothstep(0.02, 0.30, thin + 0.30 * stone + 0.35 * mid.r)); k = mix(k, C[P_BAND].rgb, 0.45 * smoothstep(0.17, 0.20, thin + 0.05 * small.r));
    k *= (0.88 + 0.24 * facet) * (1 + 0.16 * stone);
    float rock = over(1 - sn.y + 0.16 * mid.b + 0.10 * small.b, 0.235, 0.035); rock = max(max(rock, dug), over(1 - fn.y, 0.48, 0.08)); // a wall is stone, even one narrower than the map can see
    float sand = over(b.x + 0.5 * mid.g * (1 - b.x) + 0.12 * small.g, 0.5, 0.10) * (1 - dug); float3 sa = C[P_SAND].rgb * (1 + 0.16 * small.b + 0.12 * mid.g + 0.22 * fine + 0.20 * grit); sa = mix(sa, C[P_WET].rgb, 1 - smoothstep(0.18, 0.55, y + 0.5 * small.g));
    float3 c = mix(g, k, rock); c = mix(c, sa, sand * (1 - rock)); float snow = over(y + 26 * mid.r + 10 * small.g - 62 * max(1 - sn.y - 0.20, 0.0), C[P_TOP].w, 3.0) * (1 - dug); c = mix(c, C[P_TOP].rgb, snow);
    float3 n = normalize(mix(sn, fn, rock * 0.80 * (1 - snow))); n = normalize(n + float3(small.r, 0, small.b) * 0.14 * (1 - rock));
    if (dug > 0) { // what the pickaxe uncovered
        if (i.ore < 0.5h) c = mix(c, e, dug);
        if (i.ore > 1.5h) { const uint O[3] = {0x8b9bb0, 0x2fb595, 0x23262e}; float3 q = i.w * 0.29; float v = noise.sample(rep, q.xy + q.z * 0.71).g + noise.sample(rep, q.zy * 1.1 + q.x * 0.63).g - 1; c = mix(c * (i.ore > 3.5h ? 0.45 : 0.80), hex(O[clamp(int(i.ore) - 2, 0, 2)]), over(v, i.ore > 3.5h ? -0.08 : 0.02, 0.02)); }
    }
    float4 rd = roads.sample(smp, (p + WORLD / 2) / WORLD); float in = (rd.b * 255 - 127.5) / 127.4 * 8; // metres inside the paved edge
    if (in > -3.2 && dug < 1) {
        float off = (rd.r * 255 - 127.5) / 127.4 * 8, aa = max(px * 0.7, 0.03), street = smoothstep(1.35, 1.65, rd.a * 2), track = 1 - smoothstep(0.35, 0.65, rd.a * 2), yard = smoothstep(6.4, 7.2, abs(off)) * (1 - track), edge = mix(aa, 0.9, track); fine = noise.sample(rep, p / 3.1).b - 0.5;
        float3 tar = C[P_ROAD].rgb * (1 + 0.20 * mid.b + 0.16 * small.g + 0.25 * fine), dirt = mix(e, C[P_ROCK2].rgb, 0.35) * (1 + 0.3 * small.r + 0.35 * fine);
        tar = mix(tar, slabs(p, px, f, mid.b, small.b, fine), yard); tar = mix(tar, dirt, track);
        float worn = 0.80 + 0.5 * small.g, middle = saturate((0.085 - abs(off)) / px + 0.5) * min(1.0, 0.17 / px) * smoothstep(0.62, 0.70, rd.g), side = saturate((0.07 - abs(in - 0.38)) / px + 0.5) * min(1.0, 0.14 / px) * (1 - street) * (1 - yard); tar = mix(tar, float3(0.88, 0.86, 0.80), saturate(middle + side) * (1 - track) * worn);
        float on = smoothstep(-edge, edge, in + track * 1.4 * (mid.g + small.g)) * (1 - dug), walk = smoothstep(-2.4 - aa, -2.4 + aa, in) * street * (1 - dug); float2 tw = p / 1.2; float3 path = float3(0.60, 0.545, 0.46) * (0.94 + 0.16 * small.b) * (1 - 0.16 * saturate(band(tw.x, 0, 0.05, px / 1.2) + band(tw.y, 0, 0.05, px / 1.2)));
        path = mix(path, float3(0.70, 0.66, 0.58), saturate((0.13 - abs(in + 0.13)) / px + 0.5)); path *= 1 - 0.35 * smoothstep(-2.0, -2.5, in); tar *= 1 - 0.30 * street * smoothstep(0.35, 0.0, in);
        c = mix(c, path, walk); c = mix(c, tar, on); n = normalize(mix(n, sn, max(on, walk)));
    }
    float d = dot(n, f.sun.xyz), chart = charted(p, f), s = d > 0 && chart < 0.998 ? lit(i.w, fn, f, near, far) * drift(p, f, noise) : 0; float open = a.z * a.z * mix(1.0, 0.62, wild * (1 - rock));
    float3 amb = ambient(n, f) * mix(0.50, 1.12, open) * mix(1.0, 0.16, saturate(dug * 0.35 + deep * 1.3)); float3 to = f.eye.xyz - i.w; float r2 = dot(to, to); // your lamp, only underground
    amb += float3(1.0, 0.74, 0.46) * dug * (0.25 + deep) * (0.35 + 0.65 * saturate(dot(n, to / sqrt(r2 + 0.01)))) * 0.85 / (1.6 + r2 * 0.05);
    float3 r = c * (SUN * saturate(d) * s * mix(0.80, 1.0, open) + amb); if (CHART && f.scan.w > 0) r = mix(r, chart_land(c, i.w, sn, ore.sample(flat_smp, (p + WORLD / 2) / WORLD), f), chart);
    return float4(tone(haze(held(r, i.w, f), i.w, f, 1)), 1);
}

// ---- grass: made here, only around the camera ----
struct G { float4 pos [[position]]; float3 w; half3 col; half up; };
#define TUFT_GAP 0.50
vertex G grass_v(uint id [[vertex_id]], uint n [[instance_id]], constant Frame &f [[buffer(1)]], const device float *h [[buffer(4)]], const device uchar *hole [[buffer(6)]], texture2d<float> land [[texture(2)]], texture2d<float> soil [[texture(3)]], texture2d<float> noise [[texture(5)]]) {
    G o; o.pos = 0; o.w = 0; o.col = 0; o.up = 0; int2 g = int2(n % TUFTS, n / TUFTS) - TUFTS / 2 + int2(floor(f.eye.xz / TUFT_GAP)); uint2 u = uint2(g + 100000); float2 p = (float2(g) + 0.1 + 0.8 * float2(h1(u, 1), h1(u, 2))) * TUFT_GAP;
    int2 c = int2((p + WORLD / 2) / CELL); if (any(c < 0) || any(c >= GRID - 1) || hole[c.y * GRID + c.x]) return o;
    const float4 eye = f.vp * float4(p.x, height(h, c), p.y, 1); if (eye.w < -1 || abs(eye.x) > eye.w * 1.15 + 1.5) return o; // out of view
    float2 t = uv_of(p); float4 a = land.sample(smp, t, level(0)), b = soil.sample(smp, t, level(0)), v = noise.sample(rep, p / 73, level(0)) - 0.5; float away = distance(p, f.eye.xz), fit = 1 - smoothstep(TUFTS * TUFT_GAP * 0.30, TUFTS * TUFT_GAP * 0.48, away);
    float2 sl = (a.xy * 255 - 127.5) / 127; float room = saturate(1.6 - 3.2 * b.x) * saturate(1.5 - 1.6 * b.y) * smoothstep(0.30, 0.60, b.w) * (1 - smoothstep(0.30, 0.45, length(sl))) * (0.45 + 0.9 * saturate(v.g + 0.45)); if (h1(u, 3) > room * 1.15 || fit <= 0 || charted(p, f) > 0.4) return o;
    int2 q = int2(floor((p + WORLD / 2) / CELL)); float2 r = fract((p + WORLD / 2) / CELL); float y00 = height(h, q), y10 = height(h, q + int2(1, 0)), y01 = height(h, q + int2(0, 1)), y11 = height(h, q + 1), y = mix(mix(y00, y10, r.x), mix(y01, y11, r.x), r.y); if (y < 0.5 || y > f.pal[P_TOP].w - 12) return o;
    uint blade = id / 9, k = id % 9; const uchar R[9] = {0, 1, 2, 2, 1, 3, 2, 3, 4}; uint z = R[k]; float turn = (float(blade) + h1(u, 4 + blade)) * 1.2566, tall = (0.13 + 0.25 * h1(u, 11 + blade)) * (0.60 + 1.1 * saturate(v.r + 0.5)) * fit, lean = 0.35 + 0.75 * h1(u, 17 + blade), up = z < 2 ? 0 : z < 4 ? 0.55 : 1, wide = (z == 4 ? 0 : z < 2 ? 0.0085 : 0.0075) * (1 + 0.10 * away) * (z & 1 ? 1 : -1);
    float2 out = float2(cos(turn), sin(turn)); float wind = (sin(f.eye.w * 1.9 + p.x * 0.35 + p.y * 0.2) * 0.10 + 0.05 * sin(f.eye.w * 4.1 + p.x)) * up * up; float2 xz = p + out * (0.03 + 0.16 * h1(u, 29 + blade) + lean * tall * up * up) + float2(-out.y, out.x) * wide * 1.6 + wind * float2(0.8, 0.5) * tall;
    o.w = float3(xz.x, y - 0.03 + tall * up * (1 - 0.22 * lean * up), xz.y); o.pos = f.vp * float4(o.w, 1); const float4 big = noise.sample(rep, p / 310, level(0)) - 0.5, mid = noise.sample(rep, float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) / 73, level(0)) - 0.5, small = noise.sample(rep, p / 17, level(0)) - 0.5; // the same colour as the ground it grows from
    o.col = half3(mix(meadow(saturate(b.z + 0.55 * mid.g + 0.35 * big.g), small.b, mid.b, f), f.pal[P_FLOOR].rgb, 0.7 * smoothstep(0.3, 0.6, a.w)) * (0.72 + 0.62 * up) * (0.82 + 0.36 * h1(u, 23 + blade)) * float3(1.0, 1.0, 0.85)); o.up = half(up); return o;
}
fragment float4 grass_f(G i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]], texture2d<float> noise [[texture(5)]]) {
    float s = lit(i.w, float3(0, 1, 0), f, near, far) * drift(i.w.xz, f, noise); return float4(tone(thing(held(float3(i.col) * (SUN * saturate(f.sun.y) * s + ambient(float3(0, 1, 0), f)), i.w, f), i.w, f, 1)), 1);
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
    if (CHART && f.scan.w > 0) { float3 q = mix(INK * 1.1, float3(0.014, 0.085, 0.140), exp(-max(depth, 0.0) / 7)); q = mix(q, float3(0.22, 0.55, 0.72), max(every(depth + 1.4, 5, 1.0) * 0.30, every(depth + 1.4, 20, 1.4) * 0.40) * saturate(1.2 - depth / 60)); c = mix(c, q, charted(p, f)); }
    return float4(tone(haze(c, i.w, f, 0.55)), 1);
}

struct S { float4 pos [[position]]; float2 ndc; };
static S whole_screen(uint id) { S o; o.ndc = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1); o.pos = float4(o.ndc, 0, 1); return o; }
vertex S sky_v(uint id [[vertex_id]]) { return whole_screen(id); }
fragment float4 sky_f(S i [[stage_in]], constant Frame &f [[buffer(1)]]) {
    float4 w = f.inv * float4(i.ndc, 1, 1); float3 d = normalize(w.xyz / w.w - f.eye.xyz), c = sky(d, f); if (CHART) c = mix(c, INK * (1.3 - 0.9 * saturate(d.y * 2)), f.scan.w * smoothstep(300.0, 1800.0, f.scan.z)); return float4(tone(c), 1);
}

// ---- shadows ----
vertex float4 scene_s(uint id [[vertex_id]], uint n [[instance_id]], const device Vtx *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]], const device uint *list [[buffer(3)]], const device Inst *inst [[buffer(5)]]) { return m * float4(place(inst[list[n]], float3(v[id].p)), 1); }
vertex float4 land_s(uint id [[vertex_id]], uint n [[instance_id]], constant float4x4 &m [[buffer(1)]], const device uint *list [[buffer(3)]], const device float *h [[buffer(4)]]) { return m * float4(land_point(id, list[n], h), 1); }
vertex float4 cells_s(uint id [[vertex_id]], uint n [[instance_id]], constant float4x4 &m [[buffer(1)]], const device uint *list [[buffer(3)]], const device float *h [[buffer(4)]], const device uchar *hole [[buffer(6)]]) { return m * float4(cell_point(id, list[n], h, hole), 1); }
vertex float4 dug_s(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]]) { return m * float4(float3(v[id].p), 1); }

// ---- last step: up to the screen's own resolution ----
vertex S post_v(uint id [[vertex_id]]) { return whole_screen(id); }
static float3 sharp(float2 uv, texture2d<float> pic) {
    float2 px = 1 / float2(pic.get_width(), pic.get_height()); float3 c = pic.sample(flat_smp, uv).rgb;
    float3 n = pic.sample(flat_smp, uv + float2(0, -px.y)).rgb, s = pic.sample(flat_smp, uv + float2(0, px.y)).rgb, w = pic.sample(flat_smp, uv + float2(-px.x, 0)).rgb, e = pic.sample(flat_smp, uv + float2(px.x, 0)).rgb;
    float3 lo = min(c, min(min(n, s), min(w, e))), hi = max(c, max(max(n, s), max(w, e))); return clamp(c + (c - (n + s + w + e) * 0.25) * 0.45, lo, hi); // without halos
}
fragment float4 post_f(S i [[stage_in]], texture2d<float> pic [[texture(0)]]) { return float4(sharp(i.ndc * float2(0.5, -0.5) + 0.5, pic), 1); }
fragment float4 soft_f(S i [[stage_in]], texture2d<float> pic [[texture(0)]]) { // an eighth of the size: tells the menus how bright it is behind them
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5, px = 1 / float2(pic.get_width(), pic.get_height()); float3 c = 0; for (int k = 0; k < 16; k++) c += pic.sample(flat_smp, uv + (float2(k & 3, k >> 2) * 2 - 3) * px).rgb; return float4(c / 16, 1);
}

// ---- menus, drawn over the finished picture ----
struct Quad { float4 box, tex; uint col, kind; float p, q; };
struct U { float4 pos [[position]]; float2 at, uv; float2 half_ [[flat]]; float4 col [[flat]]; float p [[flat]], q [[flat]]; uint kind [[flat]]; float4 t [[flat]]; };
vertex U ui_v(uint id [[vertex_id]], uint n [[instance_id]], const device Quad *quad [[buffer(0)]], constant float4 &view [[buffer(1)]]) { // view: width and height in points, pixels in a point, 1 to leave out the letters
    const device Quad &k = quad[n]; float2 c = float2(id & 1, id >> 1), grow = k.kind == Q_ROUND ? 1 : k.kind == Q_LINE ? k.p + 1 : 0, p = mix(k.box.xy - grow, k.box.zw + grow, c); U o;
    o.pos = float4(p.x / view.x * 2 - 1, 1 - p.y / view.y * 2, 0, 1); o.half_ = (k.box.zw - k.box.xy) / 2; o.at = p - (k.box.xy + k.box.zw) / 2; o.t = k.tex; o.uv = k.kind >= Q_FLAG ? c : mix(k.tex.xy, k.tex.zw, c) / (k.kind <= Q_GLOW ? float2(LETW, LETH) : float2(1));
    o.col = float4(hex(k.col), float(k.col >> 24) / 255); o.p = k.p; o.q = k.q; o.kind = k.kind; return o;
}
static float star(float2 p, float r, float n, float in) { // below 0 inside: a star with n points, one of them straight up
    const float w = M_PI_F / n, a = abs(fract(atan2(p.x, -p.y) / (2 * w) + 0.5) - 0.5) * 2 * w; const float2 q = length(p) * float2(cos(a), sin(a)), A = float2(r, 0), B = r * in * float2(cos(w), sin(w)), e = normalize(B - A); return (q.x - A.x) * e.y - (q.y - A.y) * e.x;
}
static float3 cloth(float2 uv, float4 t, float3 A, float w) { // a flag, 3 wide and 2 high. w: one dot
    const float3 B = hex(uint(t.x)), C = hex(uint(t.y)), M = hex(uint(t.z)); const uint what = uint(t.w), k = what >> 3, m = what & 7; const float2 p = uv * float2(3, 2); float3 c = A; float2 at = float2(1.5, 1); float r = 0.42;
    #define ON(d) saturate(0.5 - (d) / w)
    if (k == 0) c = mix(mix(A, B, ON(2.0 / 3 - p.y)), C, ON(4.0 / 3 - p.y)), r = 0.26; else if (k == 1) c = mix(mix(A, B, ON(1 - p.x)), C, ON(2 - p.x)), r = 0.38;
    else if (k == 2) c = mix(A, B, ON(1 - p.y)); else if (k == 3) { const float d = min(abs(p.x - 1.1), abs(p.y - 1)); c = mix(mix(A, B, ON(d - 0.26)), C, ON(d - 0.13)); }
    else if (k == 4) c = mix(mix(A, B, ON(1 - p.y)), C, ON(p.x - 0.95)), at.x = 0.475, r = 0.30; else if (k == 5) { const float d = (p.x * 2 + p.y * 3 - 6) / 3.6; c = mix(mix(A, B, ON(-d)), C, ON(abs(d) - 0.24)), at = float2(0.62, 0.5), r = 0.3; }
    else if (k == 6) c = mix(mix(A, B, ON(1 - p.y)), C, ON((p.x + abs(p.y - 1) * 1.3 - 1.3) / 1.64)), at.x = 0.42, r = 0.27; else if (k == 7) c = mix(A, C, ON(0.76 - abs(p.y - 1))), r = 0.46;
    else if (k == 8) { c = mix(A, B, ON(abs(fract(p.y * 3.5 / 2) - 0.5) / 1.75 - 0.143)); c = mix(c, C, ON(max(p.x - 1.35, p.y - 1.143))), at = float2(0.675, 0.57), r = 0.36; }
    else { const float2 d = p - float2(1.5, 2); c = mix(A, B, ON((abs(fract(atan2(d.y, d.x) * 9 / M_PI_F / 2) - 0.5) - 0.25) * length(d) * 0.7)); c = mix(c, C, ON(length(d) - 0.55)); }
    const float2 d = p - at; float s = 1; if (m == 1) s = length(d) - r; else if (m == 2) s = star(d, r * 1.12, 5, 0.40); else if (m == 3) s = max(length(d) - r, r * 0.80 - length(d - float2(r * 0.36, 0))); else if (m == 4) s = abs(length(d) - r * 0.82) - r * 0.2; else if (m == 5) s = (abs(d.x) * 0.62 + abs(d.y) - r) / 1.18; else if (m == 6) s = star(d, r * 1.1, 12, 0.66); else if (m == 7) s = min(max(abs(d.x) - r * 0.3, abs(d.y) - r), max(abs(d.y) - r * 0.3, abs(d.x) - r));
    return m ? mix(c, M, ON(s)) : c;
    #undef ON
}
static float smooth_height(texture2d<float> t, float2 uv) { // bends between the dots instead of kinking (cubic B-spline, four samples)
    float2 s = uv * SKETCH - 0.5, f = fract(s); s -= f; float2 g = 1 - f, w0 = g * g * g / 6, w1 = 2.0 / 3 - f * f * (2 - f) / 2, w2 = 2.0 / 3 - g * g * (2 - g) / 2, w3 = f * f * f / 6, a = w0 + w1, b = w2 + w3, p = (s - 0.5 + w1 / a) / SKETCH, q = (s + 1.5 + w3 / b) / SKETCH;
    return a.y * (a.x * t.sample(flat_smp, p).r + b.x * t.sample(flat_smp, float2(q.x, p.y)).r) + b.y * (a.x * t.sample(flat_smp, float2(p.x, q.y)).r + b.x * t.sample(flat_smp, q).r);
}
fragment float4 ui_f(U i [[stage_in]], float4 under [[color(0)]], constant float4 &view [[buffer(1)]], texture2d<float> pic [[texture(0)]], texture2d<float> soft [[texture(1)]], texture2d<float> letters [[texture(2)]], texture2d<float> map [[texture(3)]], texture2d<float> fog [[texture(4)]], texture2d<float> mist [[texture(5)]], texture2d<float> minis [[texture(6)]]) {
    float a = i.col.a; float3 c = i.col.rgb;
    if (i.kind == Q_MINI) { const float4 m = minis.sample(flat_smp, i.uv) * a; return float4(under.rgb * (1 - m.a) + m.rgb, 1); }
    if (i.kind == Q_FLAG) { // it hangs from its left side, so that side is calm
        const float2 s = i.half_ * 2; const float far = i.uv.x, ph = far * 5.5 - i.q * 2.6, lift = sin(ph) * 0.045 * far; const float2 uv = float2(i.uv.x, (i.uv.y - 0.5 - lift) * 1.10 + 0.5), d = abs(uv - 0.5) * s - s / 2 + i.p;
        const float e = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - i.p; c = cloth(uv, i.t, c, 3 / (s.x * view.z)) * (1 + 0.20 * cos(ph) * (0.25 + 0.75 * far)); return float4(mix(under.rgb, c, a * saturate(0.5 - e * view.z)), 1); }
    if (i.kind == Q_STREAM) { // brighter where the next wave comes along
        const float2 s = i.half_ * 2, p = i.uv * s; const float u = i.uv.x, m = u * u * (3 - 2 * u), y = mix(i.t.x, i.t.y, m), h = mix(i.t.z, i.t.w, m), lean = 6 * u * (1 - u) * (i.t.y - i.t.x) / s.x, d = (p.y - y);
        const float wave = pow(0.5 + 0.5 * sin(p.x / 26 - i.p * 3.2), 3.0); c = c * (0.62 + 0.20 * smoothstep(h, -h, d)) + float3(0.30, 0.34, 0.38) * wave * 0.55 * saturate(1 - abs(d) / max(h, 0.5)); return float4(mix(under.rgb, c, a * saturate((h - abs(d)) / sqrt(1 + lean * lean) * view.z + 0.5) * saturate((i.q - u) * 12)), 1); }
    if (i.kind == Q_AREA) { const float hgt = i.half_.y * 2, y = i.uv.y * hgt, top = mix(i.t.x, i.t.y, i.uv.x); return float4(mix(under.rgb, c, a * saturate((y - top) * view.z + 0.5) * (0.10 + 0.90 * saturate((hgt - y) / max(i.p, 1.0)))), 1); }
    if (i.kind == Q_SOFT) { const float2 d = abs(i.at) - i.half_ + i.q + i.p; const float s = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - i.p, e = 1 - smoothstep(-i.q, i.q, s); a *= e * e; } // the shadow of a card
    else if (i.kind == Q_TEXT) a *= saturate((letters.sample(flat_smp, i.uv).r - 0.5) * 2 * LETTER_REACH * i.p * view.z + 0.5) * (1 - view.w);
    else if (i.kind == Q_GLOW) { // right around a letter nothing may be brighter than this. What is dark enough already stays as it is
        float e = smoothstep(0.0, 0.62, letters.sample(flat_smp, i.uv).r * 2), m = 1 - (1 - min(1.0, i.q / max(dot(under.rgb, float3(0.2126, 0.7152, 0.0722)), 1e-3))) * e * a; return float4(under.rgb * m + c * (1 - m), 1); }
    else if (i.kind == Q_DIM) { // white letters need dark ground: take away only the light that is too much
        float2 uv = i.pos.xy / (view.xy * view.z); float e = saturate(1 - length(max(abs(i.at) - i.half_ + i.p, 0.0)) / i.p); float3 mean = 0; float most = 0; const float3 Y = float3(0.2126, 0.7152, 0.0722);
        for (int k = 0; k < 9; k++) { float3 s = soft.sample(flat_smp, uv + (float2(k % 3, k / 3) - 1) * 8 / view.xy).rgb; mean += s / 9; most = max(most, dot(s, Y)); }
        float now = min(1.0, dot(under.rgb, Y) / max(dot(sharp(uv, pic), Y), 1e-3)); // how much is left of it after what was drawn before
        float m = 1 - (1 - min(1.0, i.q / max(mix(dot(mean, Y), most, 0.6) * now, 1e-3))) * e * e * (3 - 2 * e) * a; return float4(under.rgb * m + c * (1 - m), 1);
    }
    else if (i.kind == Q_ROUND) { float2 d = abs(i.at) - i.half_ + i.p; float s = (length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - i.p) * view.z; a *= i.q > 0 ? saturate(0.5 - max(s, -s - i.q * view.z)) : saturate(0.5 - s); }
    else if (i.kind == Q_LINE) { const float2 e = i.half_ * float2(1, i.q), d = i.at + e; a *= saturate(0.5 - (length(d - 2 * e * saturate(dot(d, e) / max(2 * dot(e, e), 1e-6))) - i.p) * view.z); }
    else if (i.kind == Q_SHADE) { float t = i.q > 0 ? saturate((0.5 + 0.5 * i.at.x / i.half_.x) * i.p) : saturate(0.5 - 0.5 * i.at.y / i.half_.y * i.p); return float4(under.rgb * mix(float3(1), c, a * t * t * (3 - 2 * t)), 1); } // like the sky higher up: deeper, not greyer
    else if (i.kind == Q_BLUR) { // the world out of focus, behind a page
        float2 n = float2(fog.get_width(), fog.get_height()), s0 = i.pos.xy / (view.xy * view.z) * n - 0.5, t = fract(s0), g = 1 - t, w0 = g * g * g / 6, w1 = 2.0 / 3 - t * t * (2 - t) / 2, w2 = 2.0 / 3 - g * g * (2 - g) / 2, w3 = t * t * t / 6, A = w0 + w1, B = w2 + w3, p = (floor(s0) - 0.5 + w1 / A) / n, q = (floor(s0) + 1.5 + w3 / B) / n;
        float3 s = A.y * (A.x * fog.sample(flat_smp, p).rgb + B.x * fog.sample(flat_smp, float2(q.x, p.y)).rgb) + B.y * (A.x * fog.sample(flat_smp, float2(p.x, q.y)).rgb + B.x * fog.sample(flat_smp, q).rgb); float l = dot(s, float3(0.30, 0.55, 0.15)); c = mix(c, float3(0.022, 0.110, 0.190), saturate(l * 1.2) * 0.26 * i.p) + s * (0.008 + 0.13 * i.q); // in blues, like the survey. q: how much of the world's own colour stays
    }
    else if (i.kind == Q_CLOUD) { // you fly through a bank of cloud
        const float2 uv = i.at / view.x; const float t = i.q, r = length(uv), k = 1 / (0.35 + 1.4 * fract(t)); float v = 0; for (int n = 0; n < 3; n++) { const float ph = fract(t * 0.55 + n / 3.0); v += (1 - abs(2 * ph - 1)) * mist.sample(rep, uv * (1.5 - 1.25 * ph) + n * 0.37).r * 0.72; } (void)r; (void)k;
        const float m = smoothstep(1.02 - 1.25 * i.p, 1.28 - 1.05 * i.p, v + 0.35 * i.p); c = mix(float3(0.74, 0.86, 0.97), float3(1), smoothstep(0.35, 0.75, v)); return float4(mix(under.rgb, c, saturate(max(m, i.p * i.p * i.p))), 1); }
    else { // a small map: land lifts out of the sea, line by line
        float h = smooth_height(map, i.uv), w = fwidth(h), far = min(min(i.uv.x, i.uv.y), min(1 - i.uv.x, 1 - i.uv.y)), up = i.p * 1.3, shown = smoothstep(0.0, 0.3, up - max(h, 0.0) / 260), land = saturate(h / max(w, 1e-4) + 0.5);
        float3 q = mix(under.rgb, mix(float3(0.020, 0.105, 0.180), float3(0.150, 0.420, 0.560), saturate(h / 150)), land * shown * 0.92);
        float line = h > 0.4 ? max(every(h, 12, 1.2) * 0.42, every(h, 60, 2.0) * 0.80) * smoothstep(3.0, 8.0, h) : max(every(-h, 5, 1.0) * 0.30, every(-h, 20, 1.2) * 0.34) * exp(h / 26) * smoothstep(0.0, 0.10, far);
        q = mix(q, float3(0.55, 0.88, 1.0), line * shown); q = mix(q, float3(1), saturate(1.8 - abs(h) / max(w, 1e-4)) * smoothstep(0.0, 0.25, up)); return float4(mix(under.rgb, q, a), 1);
    }
    return float4(mix(under.rgb, c, a), 1);
}

// ---- small pictures of models for the buttons, taken once ----
struct Mini { float4 right, up, deep; uint a, b, pad[2]; };
struct M { float4 pos [[position]]; float3 n; half3 c; float2 uv; ushort style [[flat]], mat [[flat]]; float high; };
vertex M mini_v(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant Mini &k [[buffer(1)]]) {
    const device Vtx &i = v[id]; const float4 p = float4(float3(i.p), 1); M o; o.pos = float4(dot(k.right, p), dot(k.up, p), dot(k.deep, p), 1); o.n = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2]))) / 127; const uint m = uint(i.n[3]); const float3 raw = float3(i.c[0], i.c[1], i.c[2]) / 255, b = raw * 255 / 128; float3 c;
    if (m == MAT_LEAF || m == MAT_CROWN || m == MAT_PAINT || m == MAT_ROCK || m == MAT_GLOW) c = hex(k.a) * b * b; else if (m == MAT_TRIM) c = hex(k.b) * b * b; else if (m == MAT_WALL) c = hex(i.c[3] & W_B ? k.b : k.a) * b.r * b.r; else if (m == MAT_ROOF) c = hex(k.b); else c = lin(raw);
    o.c = half3(c); o.uv = m == MAT_WALL ? float2(i.c[1], i.c[2]) / 16 : float2(0); o.style = ushort(i.c[3]); o.mat = ushort(m); o.high = i.p[1]; return o;
}
fragment float4 mini_f(M i [[stage_in]], constant Mini &k [[buffer(1)]]) {
    const float3 n = normalize(i.n), sun = normalize(k.right.xyz / length(k.right.xyz) * -0.35 + k.up.xyz / length(k.up.xyz) * 0.85 - k.deep.xyz / length(k.deep.xyz) * -0.55); float3 c = float3(i.c); const float2 w = max(fwidth(i.uv), 1e-4); if (i.mat == MAT_WALL) c = face(c, i.uv, w, i.style, 5).c;
    c *= SUN * 0.92 * saturate(dot(n, sun)) + mix(float3(0.30, 0.30, 0.33), float3(0.46, 0.55, 0.68), 0.5 + 0.5 * n.y) * mix(0.75, 1.0, saturate(i.high / 2)); return float4(tone(c), 1);
}

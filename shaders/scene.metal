#include <metal_stdlib>
using namespace metal;

struct Vtx { packed_float3 p; packed_char4 n; packed_uchar4 c; };
struct Frame {
    float4x4 vp, shadow[2], inv; // shadow: 0 near, 1 whole island
    float4 eye, sun, fog;        // eye.w time, sun.w land look 1-4, fog.x shadow softness, fog.w density
    float4x4 hand;               // pickaxe to world
};
struct V { float4 pos [[position]]; float3 w; float3 n; float3 col; float mat [[flat]]; float ore [[flat]]; };

constant float3 SUN = float3(1.0, 0.90, 0.74) * 1.16;
constant float3 AMB_UP = float3(0.44, 0.60, 0.88) * 0.52, AMB_DN = float3(0.62, 0.42, 0.32) * 0.34;

static float3 lin(float3 c) { return c * c * (c * 0.305306011 + 0.682171111) + c * 0.012522878; }
static float3 sway(float3 p, float s, float t) {
    float g = sin(t * 1.3 + p.x * 0.09 + p.z * 0.07) + 0.4 * sin(t * 3.1 + p.x * 0.7 + p.z * 0.5);
    return p + float3(0.22, -0.05, 0.13) * g * s;
}
static float3 sky(float3 d, float3 sun) {
    float h = saturate(d.y);
    float3 c = mix(float3(0.40, 0.70, 0.93), float3(0.025, 0.17, 0.62), pow(h, 0.50));
    float s = saturate(dot(d, sun));
    return c + float3(1.0, 0.85, 0.6) * (pow(s, 24.0) * 0.12 + smoothstep(0.9990, 0.9994, s) * 6.0);
}
// Keeps colours pure: only rolls off what would clip, plus a little extra saturation.
static float3 tone(float3 c) {
    c = max(mix(float3(dot(c, float3(0.2126, 0.7152, 0.0722))), c, 1.12), 0);
    return select(c, 0.8 + 0.2 * (1 - exp(-(c - 0.8) / 0.2)), c > 0.8);
}
static float3 haze(float3 c, float3 w, constant Frame &f, float k) {
    float3 d = w - f.eye.xyz; float l = length(d);
    return mix(c, float3(0.40, 0.69, 0.92), 1 - exp(-l * f.fog.w * k));
}

constexpr sampler cmp(coord::normalized, filter::linear, address::clamp_to_edge, compare_func::less_equal);
static float lit(float3 w, float3 n, constant Frame &f, depth2d<float> near, depth2d<float> far) {
    float slope = 1 - saturate(dot(n, f.sun.xyz));
    float3 q = (f.shadow[0] * float4(w + n * (0.03 + 0.10 * slope) * f.fog.x, 1)).xyz;
    float edge = max(abs(q.x), abs(q.y));
    float a = 1, b = 1, t = smoothstep(0.86, 0.97, edge);
    if (t < 1) {
        float2 uv = q.xy * float2(0.5, -0.5) + 0.5; float px = 1.0 / near.get_width(); a = 0;
        for (int i = 0; i < 4; i++) a += near.sample_compare(cmp, uv + (float2(i & 1, i >> 1) - 0.5) * 1.3 * px, q.z - 0.0004);
        a *= 0.25;
    }
    if (t > 0) {
        q = (f.shadow[1] * float4(w + n * (0.15 + 0.5 * slope), 1)).xyz;
        if (max(abs(q.x), abs(q.y)) < 1) { float2 uv = q.xy * float2(0.5, -0.5) + 0.5; float px = 1.0 / far.get_width(); b = 0;
            for (int i = 0; i < 4; i++) b += far.sample_compare(cmp, uv + (float2(i & 1, i >> 1) - 0.5) * 1.6 * px, q.z - 0.0006) * 0.25; }
    }
    return mix(a, b, t);
}

vertex V scene_v(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant Frame &f [[buffer(1)]]) {
    Vtx i = v[id]; float4 c = float4(uchar4(i.c)) / 255; float3 p = sway(float3(i.p), c.a, f.eye.w); V o;
    int m = i.n.w;
    if (m == 1) p.y -= smoothstep(50.0, 85.0, distance(p, f.eye.xyz)) * 0.75;
    if (m == 4) p = float3(i.p);
    if (m == 5) p = (f.hand * float4(float3(i.p), 1)).xyz;
    // grass sinks away, never pops
    o.w = p; o.pos = f.vp * float4(p, 1); o.n = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2]))) / 127; o.col = m == 4 ? c.rgb : lin(c.rgb); o.mat = m; o.ore = floor(c.a * 255 / 32 + 0.5);
    if (m == 5) { o.n = (f.hand * float4(o.n, 0)).xyz; o.pos.z = o.pos.z * 0.05 + 0.95 * o.pos.w; o.w = f.eye.xyz; } // always in front of walls
    return o;
}
// ---- the land, coloured per pixel so no edge has to follow a triangle ----
static float h2(int2 p) { uint h = uint(p.x) * 0x9e3779b1u ^ uint(p.y) * 0x85ebca77u; h ^= h >> 15; h *= 0xc2b2ae3du; h ^= h >> 13; return float(h >> 8) * 0x1p-24; }
static float vn(float2 p) { int2 i = int2(floor(p)); float2 u = fract(p); u = u * u * (3 - 2 * u); return mix(mix(h2(i), h2(i + int2(1, 0)), u.x), mix(h2(i + int2(0, 1)), h2(i + int2(1, 1)), u.x), u.y) * 2 - 1; }
static float over(float x, float edge, float soft) { float w = max(fwidth(x), 1e-5) * 0.7 + soft; return smoothstep(edge - w, edge + w, x); }
static float3 hex(uint c) { return lin(float3(c >> 16, c >> 8 & 255, c & 255) / 255); }

static float3 land(V i, constant Frame &f, depth2d<float> near, depth2d<float> far) {
    int look = int(f.sun.w); float3 sn = normalize(i.n), fn = normalize(cross(dfdx(i.w), dfdy(i.w)));
    if (dot(fn, sn) < 0) fn = -fn;
    float y = i.w.y, path = i.col.r * 8, soil = i.col.g; float2 p = i.w.xz;
    float a = vn(p * 0.55), b = vn(p * 0.09 + 7), soft = look == 3 ? 0.035 : 0;
    float rock = over(-sn.y + a * 0.035, -0.80, soft), bare = over(soil + a * 0.03, 0.5, soft * 0.8);
    float sand = 1 - over(y + a * 0.10 + b * 0.35, 1.75, soft * 3), track = (1 - over(path + a * 0.35, 2.0, soft * 5)) * over(y, 0.9, 0.1);
    float wet = 1 - over(y + a * 0.05, 0.22, 0.05 + soft);
    float dug = smoothstep(0.14, 0.20, i.col.b), deep = saturate((i.col.b - 0.353) / 0.647); rock = max(rock, dug); bare *= 1 - dug; sand *= 1 - dug; track *= 1 - dug; wet *= 1 - dug;
    float3 n = sn, cg, cr, cc, cs, ct; // grass, red soil, cliff, sand, track
    if (look == 1) { // calm: a few big flat colours, sharp edges only on cliffs
        cg = mix(hex(0x6fa53a), hex(0x86b544), over(b, 0.05, 0)); cr = hex(0xd9592f); cs = hex(0xf0d79c); ct = hex(0xcf8d58);
        cc = hex(0xcc4e2b); n = normalize(mix(sn, fn, rock));
    } else if (look == 2) { // canyon: layered stone, drier land
        cg = mix(hex(0x74963a), hex(0xa9a944), over(b + a * 0.12, 0.10, 0.02)); cr = hex(0xcb5a33); cs = hex(0xeed09a); ct = hex(0xc98552);
        float l = y * 0.30 + 0.55 * sin(y * 0.47) + vn(p * 0.035) * 1.1 + a * 0.08, k = floor(l), t = l - k; const uint C[5] = {0xb9492e, 0xcf6239, 0xc2532f, 0xe39a63, 0xa03d2a};
        int q = int(k) % 5; q += q < 0 ? 5 : 0; float w = max(fwidth(l), 1e-4); cc = mix(hex(C[q]), hex(C[(q + 1) % 5]), smoothstep(1 - min(w, 1.0), 1.0, t));
        cc = mix(cc, hex(0xc65a36), saturate(w * 1.5 - 0.5)); cc *= 1 - 0.22 * smoothstep(0.80, 0.98, t) * saturate(1 - w * 2); n = normalize(mix(sn, fn, rock * 0.85));
    } else if (look == 3) { // painted: soft light, brushed colour
        float br = vn(float2(p.x * 1.7 + p.y * 0.5, p.y * 0.35 - p.x * 0.1)); 
        cg = mix(hex(0x4f9a4a), hex(0xb5c64f), smoothstep(-0.7, 0.8, b + 0.22 * br)); cr = mix(hex(0xc9533a), hex(0xe98a55), 0.5 + 0.5 * br); cs = mix(hex(0xf3dcae), hex(0xe9c08a), 0.5 + 0.4 * b + 0.1 * br); ct = mix(hex(0xc98760), hex(0xdba271), 0.5 + 0.5 * br);
        float st = vn(float2((p.x + p.y) * 0.8, y * 0.10)) * 0.6 + vn(float2((p.x - p.y) * 0.35, y * 0.06 + 9)) * 0.6;
        cc = mix(hex(0x9c3f45), hex(0xee8a55), smoothstep(-0.8, 0.8, st + (y - 25) * 0.018));
    } else { // map: height bands with contour lines
        float l = y / 3.0, e = fwidth(l), k = floor(l + 0.5), t = saturate((k * 3 - 2) / 46);
        float3 low = hex(0x7fb069), mid = hex(0xe0b25c), top = hex(0xc4472b); cg = t < 0.35 ? mix(low, mid, t / 0.35) : mix(mid, top, (t - 0.35) / 0.65);
        cr = mix(cg, hex(0xd9623a), 0.6); cc = cg * 0.86; cs = hex(0xf6e3b4); ct = hex(0xf3ead2); n = normalize(mix(sn, fn, 0.0));
        float d = abs(fract(l) - 0.5), line = (1 - smoothstep(0.0, 1.6 * e + 0.004, d)) * saturate(1.2 - e * 2.5) * over(y, 2.2, 0.1); bool bold = (int(floor(l)) % 5) == 4;
        float3 ink = hex(0x5a2a22); cg = mix(cg, ink, line * (bold ? 0.85 : 0.40)); cr = mix(cr, ink, line * 0.4); cc = mix(cc, ink, line * (bold ? 0.85 : 0.40));
    }
    if (dug > 0) { // what the pickaxe uncovered
        n = normalize(mix(n, fn, dug * 0.6)); if (i.ore < 0.5) cc = mix(cc, cr * 0.92, dug);
        if (i.ore > 1.5) { const uint O[3] = {0x8b9bb0, 0x2fb595, 0x23262e}; float3 q = i.w * 4.6; float g = vn(q.xy + q.z * 0.71) + vn(q.zy * 1.1 + q.x * 0.63 + 5);
            cc = mix(cc * (i.ore > 3.5 ? 0.45 : 0.80), hex(O[clamp(int(i.ore) - 2, 0, 2)]), over(g, i.ore > 3.5 ? -0.25 : 0.05, 0)); }
    }
    float3 c = mix(cg, cr, bare); c = mix(c, cc, rock); c = mix(c, cs, sand); c = mix(c, ct, track * (1 - sand * 0.6)); c *= 1 - 0.28 * wet;
    c = mix(c, hex(0x3f8f8a), saturate((-1 - y) / 6) * (1 - dug));
    float d = dot(n, f.sun.xyz), s = d > 0 ? lit(i.w, look == 3 ? sn : fn, f, near, far) : 0;
    float l = saturate(d); if (look == 4) l = l > 0.62 ? 0.80 : l > 0.30 ? 0.52 : 0.18;
    float3 amb = mix(AMB_DN, AMB_UP, n.y * 0.5 + 0.5); if (look == 3) amb = amb * 1.15 + float3(0.05, 0.02, 0.07);
    amb *= mix(1.0, 0.16, saturate(dug * 0.35 + deep * 1.3)); // less sky the deeper you are
    float3 e = f.eye.xyz - i.w; float r2 = dot(e, e); // your lamp, only underground
    amb += float3(1.0, 0.74, 0.46) * dug * (0.25 + deep) * (0.35 + 0.65 * saturate(dot(n, e / sqrt(r2 + 0.01)))) * 0.85 / (1.6 + r2 * 0.05);
    return c * (SUN * l * s + amb);
}

fragment float4 scene_f(V i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]]) {
    if (i.mat > 3.5 && i.mat < 4.5) return float4(tone(haze(land(i, f, near, far), i.w, f, 1)), 1);
    float3 n = normalize(i.n), c;
    if (i.mat > 0.5 && i.mat < 1.5) { int k = int(f.sun.w); i.col *= k == 2 ? float3(1.15, 0.92, 0.9) : k == 4 ? float3(0.95, 1.05, 1.5) : float3(1); } // tufts match the land
    float d = dot(n, f.sun.xyz);
    if (i.mat > 1.5 && i.mat < 3.5) { // clouds and far scenery: no shadows
        bool cloud = i.mat < 2.5; float l = cloud ? saturate(d * 0.5 + 0.55) : saturate(d);
        c = i.col * (SUN * l * (cloud ? 0.72 : 0.9) + mix(AMB_DN, AMB_UP, n.y * 0.5 + 0.5) * (cloud ? 1.35 : 1.0));
        return float4(tone(haze(c, i.w, f, cloud ? 0.35 : 1.0)), 1);
    }
    float s = d > 0 ? lit(i.w, n, f, near, far) : 0;
    c = i.col * (SUN * saturate(d) * s + mix(AMB_DN, AMB_UP, n.y * 0.5 + 0.5));
    return float4(tone(haze(c, i.w, f, 1)), 1);
}

struct W { float4 pos [[position]]; float3 w; float d; };
vertex W water_v(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant Frame &f [[buffer(1)]]) {
    Vtx i = v[id]; W o; o.w = float3(i.p); o.pos = f.vp * float4(o.w, 1); o.d = float(i.c[0]) / 255; return o;
}
fragment float4 water_f(W i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]]) {
    float t = f.eye.w, depth = i.d * i.d * 15 - 1; float2 p = i.w.xz; float3 e = f.eye.xyz - i.w; float l = length(e); e /= l;
    float2 g = 0; // summed wave slopes
    g += float2(0.8, 0.6) * cos(dot(p, float2(0.8, 0.6)) * 0.55 + t * 1.1) * 0.050;
    g += float2(-0.5, 0.86) * cos(dot(p, float2(-0.5, 0.86)) * 1.10 + t * 1.6) * 0.045;
    g += float2(0.95, -0.3) * cos(dot(p, float2(0.95, -0.3)) * 2.30 + t * 2.3 + sin(p.y * 0.4)) * 0.040;
    g += float2(0.2, 0.98) * cos(dot(p, float2(0.2, 0.98)) * 4.1 - t * 3.0 + sin(p.x * 0.7)) * 0.030;
    float3 n = normalize(float3(-g.x, 1, -g.y) * float3(1 / (1 + l * 0.012), 1, 1 / (1 + l * 0.012)));
    float3 c = mix(float3(0.36, 0.80, 0.68), float3(0.015, 0.50, 0.55), smoothstep(-0.2, 2.2, depth));
    c = mix(c, float3(0.008, 0.17, 0.38), smoothstep(2.5, 13.0, depth));
    float s = lit(i.w, float3(0, 1, 0), f, near, far);
    c *= 0.42 + 0.62 * s;
    float3 r = reflect(-e, n); r.y = abs(r.y);
    float fr = 0.02 + 0.98 * pow(1 - saturate(dot(e, n)), 5.0);
    c = mix(c, min(sky(r, f.sun.xyz), 1.6), fr * 0.62);
    c += float3(1, 0.93, 0.8) * pow(saturate(dot(r, f.sun.xyz)), 260.0) * 3.0 * s;
    float wave = sin(p.x * 0.35 + sin(p.y * 0.21) * 2 + t * 0.7) * 0.5 + 0.5, lap = 0.10 + 0.28 * wave;
    float foam = smoothstep(lap, lap - 0.10, depth) + 0.55 * smoothstep(0.10, 0.0, abs(depth - lap - 0.42 - 0.2 * wave));
    c = mix(c, float3(0.95, 0.98, 0.96) * (0.45 + 0.75 * s), saturate(foam) * 0.85);
    return float4(tone(haze(c, i.w, f, 0.8)), 1);
}

struct S { float4 pos [[position]]; float2 ndc; };
vertex S sky_v(uint id [[vertex_id]]) { S o; o.ndc = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1); o.pos = float4(o.ndc, 0, 1); return o; }
fragment float4 sky_f(S i [[stage_in]], constant Frame &f [[buffer(1)]]) {
    float4 w = f.inv * float4(i.ndc, 1, 1); return float4(tone(sky(normalize(w.xyz / w.w - f.eye.xyz), f.sun.xyz)), 1);
}

vertex float4 shadow_v(uint id [[vertex_id]], const device Vtx *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]]) { return m * float4(float3(v[id].p), 1); }

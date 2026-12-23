#include <metal_stdlib>
using namespace metal;

struct Vtx { packed_float3 p; packed_char4 n; packed_uchar4 c; };
struct Frame {
    float4x4 vp, shadow[2], inv; // shadow: 0 near, 1 whole island
    float4 eye, sun, fog;        // eye.w time, fog.w density
};
struct V { float4 pos [[position]]; float3 w; float3 n; float3 col; float mat [[flat]]; };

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
    float3 q = (f.shadow[0] * float4(w + n * (0.03 + 0.10 * slope), 1)).xyz;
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
    if (m == 1) p.y -= smoothstep(50.0, 85.0, distance(p, f.eye.xyz)) * 0.75; // grass sinks away, never pops
    o.w = p; o.pos = f.vp * float4(p, 1); o.n = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2]))) / 127; o.col = lin(c.rgb); o.mat = m;
    return o;
}
fragment float4 scene_f(V i [[stage_in]], constant Frame &f [[buffer(1)]], depth2d<float> near [[texture(0)]], depth2d<float> far [[texture(1)]]) {
    float3 n = normalize(i.n), c;
    float d = dot(n, f.sun.xyz);
    if (i.mat > 1.5) { // clouds and far scenery: no shadows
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

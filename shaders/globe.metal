// The whole Earth: a ball that can unroll into a flat map, in four views. Comes after scene.metal.
struct GV { packed_short3 p; uchar high, kind; packed_uchar3 col; uchar green; packed_char3 n; uchar country, miter; packed_uchar3 spare; };
struct Look { float lift[64]; uint tint[64]; float look, was, wave, bend, hover, px, spare[2]; float4 at; }; // a new view spreads over the ball: it is there already within `wave` radians of `at`
struct B { float4 pos [[position]]; float3 w, n, d, u; half3 col, tint; float high, foot; half green; ushort kind [[flat]], line [[flat]], country [[flat]]; };

// ---- from the ball to the flat map ----
// bend 1: the ball. Towards 0 it opens up around the middle of the map, until it lies flat. The same as in globe.c.
struct Bent { float3 p, e, n, u; };
static float width_at(float lat, float b) { const float q = lat * lat * 0.4052847; return mix(0.90 * (1 - 0.10 * q - 0.42 * q * q), 1.0, b); }
static float3 turned(float3 q) { const float c = cos(MAP_LON), s = sin(MAP_LON); return float3(q.x * c + q.z * s, q.y, q.z * c - q.x * s); }
static Bent bent(float3 d, float b) {
    if (b >= 1) { Bent o; o.u = o.p = d; o.e = normalize(float3(d.z + 1e-6, 0, -d.x)); o.n = cross(d, o.e); return o; }
    const float3 q = float3(d.x * cos(MAP_LON) - d.z * sin(MAP_LON), d.y, d.z * cos(MAP_LON) + d.x * sin(MAP_LON)); const float lat = asin(clamp(q.y, -1.0, 1.0)), a = atan2(q.x, q.z) * b * width_at(lat, b), f = lat * b, sa = sin(a), ca = cos(a), sf = sin(f), cf = cos(f), ha = sin(a / 2), hf = sin(f / 2);
    Bent o; o.p = turned(float3(sa * cf / b, sf / b, 1 - (2 * ca * hf * hf + 2 * ha * ha) / b)); o.u = turned(float3(sa * cf, sf, ca * cf)); o.e = turned(float3(ca, 0, -sa)); o.n = turned(float3(-sa * sf, cf, -ca * sf)); return o;
}
static float3 carry(float3 v, float3 d, thread const Bent &o) { const float3 e = normalize(float3(d.z + 1e-6, 0, -d.x)), n = cross(d, e); return o.e * dot(v, e) + o.n * dot(v, n) + o.u * dot(v, d); }

static float3 ball_point(const device GV &q, constant Look &g, float3 eye, thread float3 &n, thread float3 &d, thread float3 &u) {
    d = normalize(float3(q.p)); const Bent o = bent(d, g.bend); u = o.u; const float3 in = float3(q.n) / 127, way = g.bend >= 1 ? in : carry(in, d, o); const float up = g.lift[q.country] + (g.hover == float(q.country) ? 0.006 : 0) + RELIEF * float(q.high); float3 p = o.p + u * (q.kind == G_FOOT ? -0.015 : up);
    n = q.kind == G_TOP ? way : q.kind == G_WALL || q.kind == G_FOOT ? -way : u;
    if (q.kind == G_IN) p += way * (float(q.miter) / 64) * min(g.px * distance(eye / GLOBE_R, p) * (q.green == G_PROVINCE ? 0.8 : q.green == G_BORDER ? 1.7 : 1.5), 0.0035);
    return p * GLOBE_R;
}
vertex B ball_v(uint id [[vertex_id]], const device GV *v [[buffer(0)]], constant Frame &f [[buffer(1)]], constant Look &g [[buffer(2)]]) {
    const device GV &q = v[id]; B o; float3 n, d, u; o.w = ball_point(q, g, f.eye.xyz, n, d, u); o.n = n; o.d = d; o.u = u; o.pos = f.vp * float4(o.w, 1); if (q.kind >= G_OUT) o.pos.z += 0.0006 * o.pos.z;
    o.col = half3(q.col) / 255; o.tint = half3(hex(g.tint[q.country])); o.high = float(q.high) * 0.04; o.foot = q.kind == G_FOOT; o.green = half(q.green) / 255; o.kind = q.kind; o.line = q.green; o.country = q.country; return o;
}
vertex float4 ball_s(uint id [[vertex_id]], const device GV *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]], constant Look &g [[buffer(2)]]) { float3 n, d, u; return m * float4(ball_point(v[id], g, float3(0), n, d, u), 1); }

// ---- light and colour ----
static float ball_lit(float3 w, float3 n, constant Frame &f, depth2d<float> near) { // soft shadows from the one map that follows the view
    const float3 q = (f.shadow[0] * float4(w + n * 0.10 * f.fog.x, 1)).xyz; const float t = smoothstep(0.80, 0.98, max(abs(q.x), abs(q.y))); if (t >= 1) return 1; const float2 uv = q.xy * float2(0.5, -0.5) + 0.5; const float px = 1.0 / near.get_width(); float a = 0;
    for (int i = 0; i < 9; i++) a += near.sample_compare(cmp, uv + (float2(i % 3, i / 3) - 1) * 1.4 * px, q.z - 0.0006) / 9; return mix(a, 1, t);
}
static int view_at(float3 d, constant Look &g, thread float &edge) { const float a = acos(clamp(dot(d, g.at.xyz), -1.0, 1.0)) - g.wave; edge = g.wave < 3.2 ? exp(-abs(a) * 55) : 0; return int(a < 0 || g.wave > 3.2 ? g.look : g.was); }
static float3 air_1(int look) { return look == VIEW_CHART ? float3(0.030, 0.110, 0.190) : look == VIEW_ORE ? float3(0.055, 0.120, 0.190) : float3(0.42, 0.74, 0.98); }
static float3 air_of(constant Look &g) { return mix(air_1(int(g.was)), air_1(int(g.look)), saturate(g.wave / 2.2)); }
static float3 sky_1(int look, float h) { return look == VIEW_CHART ? INK * (1.6 - 0.6 * h) : look == VIEW_ORE ? mix(float3(0.050, 0.120, 0.185), float3(0.010, 0.030, 0.060), smoothstep(-0.1, 1.0, h)) : mix(float3(0.40, 0.74, 0.96), float3(0.055, 0.30, 0.74), smoothstep(-0.1, 1.0, h)); }
static float grain(float3 d, float s, texture2d<float> noise) { const float3 a = abs(d); const float3 q = d * s; return (noise.sample(rep, q.yz).r * a.x + noise.sample(rep, q.xz + 0.3).r * a.y + noise.sample(rep, q.xy + 0.6).r * a.z) / (a.x + a.y + a.z); }
static float3 biome(float3 raw, float km, float lat, float g) { // the pale colours of the map say what grows: from sand to jungle, in the island's own colours. g: a little noise
    const float w = (raw.g - raw.r) * 255 + g * 9, cold = smoothstep(44.0, 60.0, lat + g * 7), b = (raw.b - raw.r) * 255;
    float3 c = mix(float3(0.640, 0.375, 0.150), float3(0.480, 0.350, 0.085), smoothstep(-10.0, 1.0, w)); c = mix(c, mix(float3(0.300, 0.350, 0.055), float3(0.260, 0.310, 0.110), cold), smoothstep(0.0, 8.0, w)); c = mix(c, mix(float3(0.075, 0.235, 0.030), float3(0.050, 0.170, 0.075), cold), smoothstep(8.0, 21.0, w)); c = mix(c, float3(0.018, 0.150, 0.042), smoothstep(20.0, 33.0, w) * (1 - 0.6 * cold));
    c = mix(c, float3(0.360, 0.255, 0.175), smoothstep(1.6, 3.6, km + g) * 0.8); const float ice = smoothstep(-24.0, -6.0, b + g * 8) * smoothstep(57.0, 68.0, lat + g * 6), top = smoothstep(4.6, 5.6, km + g * 1.8 + max(lat - 25, 0.0) * 0.055); return mix(c, float3(0.80, 0.87, 0.94), max(ice, top * 0.8)); }
fragment float4 ball_f(B i [[stage_in]], constant Frame &f [[buffer(1)]], constant Look &g [[buffer(2)]], depth2d<float> near [[texture(0)]], texture2d<float> noise [[texture(5)]]) {
    const float3 d = normalize(i.d), u = normalize(i.u), e = normalize(f.eye.xyz - i.w), n = normalize(i.n), tint = float3(i.tint) * (i.country == 0 ? float3(1.0, 0.42, 0.40) : float3(1)); float ring; const int look = view_at(d, g, ring); const float far = distance(f.eye.xyz, i.w) / GLOBE_R, gr = grain(d, 7, noise) - 0.5, fine = (grain(d, 41, noise) - 0.5) * smoothstep(1.4, 0.3, far); const bool home = i.country == 0, wall = i.kind == G_WALL || i.kind == G_FOOT; float3 c;
    const float3 land = home ? mix(float3(0.095, 0.270, 0.035), float3(0.250, 0.360, 0.060), saturate(0.5 + gr * 3)) : biome(float3(i.col), i.high, abs(asin(clamp(d.y, -1.0, 1.0))) * 57.29578, gr * 1.6 + fine);
    if (look == VIEW_EARTH) c = mix(land * (1 + 0.30 * gr + 0.45 * fine), tint * (0.8 + 0.4 * gr), home ? mix(0.10, 0.92, smoothstep(0.40, 1.1, far)) : 0.06);
    else if (look == VIEW_NATIONS) c = mix(tint * (1 + 0.16 * gr + 0.16 * fine), land, home ? 0 : 0.16) * (1 - 0.10 * smoothstep(1.0, 4.0, i.high));
    else if (look == VIEW_ORE) { const float l = dot(land, float3(0.35, 0.5, 0.15)); c = mix(float3(0.016, 0.036, 0.055), float3(0.060, 0.100, 0.132), saturate(l * 1.3)) * (1 + 0.3 * gr + 0.3 * fine); if (home) c = tint * 0.55; }
    else { c = float3(0.018, 0.085, 0.150) * (1 + 0.6 * saturate(i.high / 4)); c = mix(c, float3(0.20, 0.62, 0.80), every(i.high, 0.5, 1.0) * 0.55 * smoothstep(0.1, 0.4, i.high)); if (home) c = tint * 0.9; }
    if (wall) { c = look == VIEW_EARTH ? (home ? mix(tint * 0.45, tint * 0.95, 1 - i.foot) : mix(float3(0.250, 0.120, 0.060), float3(0.520, 0.290, 0.135), smoothstep(0.0, 0.9, 1 - i.foot))) : look == VIEW_NATIONS ? tint * 0.50 : look == VIEW_ORE ? float3(0.030, 0.060, 0.085) : float3(0.05, 0.24, 0.36); c *= 1 - 0.40 * i.foot; }
    const float3 raw = c; const float s = ball_lit(i.w, i.kind >= G_OUT ? u : n, f, near), sun = saturate(dot(n, f.sun.xyz)); const float3 amb = mix(float3(0.17, 0.20, 0.27), float3(0.34, 0.43, 0.58), 0.5 + 0.5 * dot(n, u));
    c = look == VIEW_CHART ? c * (0.75 + 0.5 * sun * s) : c * (SUN * 1.05 * sun * s + amb);
    if (i.kind >= G_OUT) { const float3 white = look == VIEW_CHART ? float3(0.30, 0.85, 1.0) : look == VIEW_ORE ? float3(0.40, 0.62, 0.74) : float3(1); c = i.line == G_PROVINCE ? mix(c, white, 0.30 * smoothstep(1.7, 0.8, far)) : i.line == G_BORDER ? mix(c, white * (0.72 + 0.28 * s), look == VIEW_ORE ? 0.55 : 0.92) : mix(c, look == VIEW_EARTH ? float3(0.96, 0.86, 0.66) : white, look == VIEW_ORE ? 0.65 : 0.85); }
    if (g.hover == float(i.country)) c = mix(c, raw * 1.5 + 0.05, 0.35);
    const float rim = pow(1 - saturate(dot(u, e)), 3.0) * smoothstep(0.0, 1.0, g.bend); c = mix(c, air_of(g), rim * 0.45); return float4(tone(c + ring * float3(0.5, 0.9, 1.0)), 1);
}

// ---- the sea, and the sky around it ----
struct Deep { float4 c [[color(0)]]; float z [[depth(any)]]; };
static float4 shore_at(float2 uv, texture2d<float> t) { constexpr sampler s(coord::normalized, filter::linear, s_address::repeat, t_address::clamp_to_edge); const float2 N = float2(t.get_width(), t.get_height()), q = uv * N - 0.5, a = fract(q), g = 1 - a, w0 = g * g * g / 6, w1 = 2.0 / 3 - a * a * (2 - a) / 2, w2 = 2.0 / 3 - g * g * (2 - g) / 2, w3 = a * a * a / 6, A = w0 + w1, B2 = w2 + w3, lo = (floor(q) - 0.5 + w1 / A) / N, hi = (floor(q) + 1.5 + w3 / B2) / N; // bends smoothly between the dots
    return A.y * (A.x * t.sample(s, lo, level(0)) + B2.x * t.sample(s, float2(hi.x, lo.y), level(0))) + B2.y * (A.x * t.sample(s, float2(lo.x, hi.y), level(0)) + B2.x * t.sample(s, hi, level(0))); }
fragment Deep deep_f(S i [[stage_in]], constant Frame &f [[buffer(1)]], constant Look &g [[buffer(2)]], depth2d<float> near [[texture(0)]], texture2d<float> shore [[texture(2)]], texture2d<float> noise [[texture(5)]]) { // one surface, exactly round however close you come
    const float4 to = f.inv * float4(i.ndc, 1, 1); const float3 eye = f.eye.xyz / GLOBE_R, d = normalize(to.xyz / to.w - f.eye.xyz), Z = turned(float3(0, 0, 1)), X = turned(float3(1, 0, 0)), q = eye - Z; const float b = g.bend, t = f.eye.w, h = i.ndc.y * 0.5 + 0.5; Deep o; o.z = 0;
    const float3 air = air_of(g); float3 back = mix(sky_1(int(g.was), h), sky_1(int(g.look), h), saturate(g.wave / 2.2)); const float along = dot(eye, d), gone = length(eye - d * along); const bool dark = int(g.look) >= VIEW_ORE;
    if (b > 0.6) back = mix(back, dark ? air * 1.5 : float3(0.62, 0.88, 1.0), (along < 0 ? exp(-max(gone - 1, 0.0) * 11) : 0) * 0.55 * smoothstep(0.6, 1.0, b));
    const float Bq = b * dot(q, d) + dot(d, Z), C = b * dot(q, q) + 2 * dot(q, Z), disc = Bq * Bq - b * C; float in = Bq < 0 ? saturate(disc / max(fwidth(disc), 1e-6) + 0.5) : 0; float3 c = back; // where the look meets the sheet
    const float far = C / (-Bq + sqrt(max(disc, 0.0))); const float3 p = eye + d * far, u = normalize(b * (p - Z) + Z); const float lat = asin(clamp(u.y, -1.0, 1.0)) / b, lon = atan2(dot(u, X), dot(u, Z)) / (b * width_at(lat, b)); float rimline = 0;
    if (b < 1) { const float free = smoothstep(0.75, 1.0, b), lo = mix(MAP_SOUTH, -1.5708, free), hi = mix(MAP_NORTH, 1.5708, free), m = min(min(lat - lo, hi - lat), 3.14159 - abs(lon)), w = max(fwidth(m), 1e-6); in *= m < -0.05 ? 0 : saturate(m / w + 0.5); rimline = saturate(2.5 - m / w) * (1 - free); }
    if (in > 0) { const float cl = cos(lat), L = lon + MAP_LON; const float3 k = float3(cl * sin(L), sin(lat), cl * cos(L)); float ring; const int look = view_at(k, g, ring); const float4 a = shore_at(float2(L / 6.2831853 + 0.5, lat / 3.14159265 + 0.5), shore); const float km = a.r * 1000, deep = a.g * 6;
        const float g1 = grain(k + t * 0.0006, 9, noise) - 0.5, g2 = grain(k.zxy - t * 0.0009, 26, noise) - 0.5; float3 s;
        if (look == VIEW_CHART) { s = float3(0.010, 0.045, 0.085); s = mix(s, float3(0.10, 0.36, 0.52), every(km + 24 * g1, 60, 1.0) * 0.55 * exp(-km / 260)); const float2 ll = float2(L, lat) * 57.29578; s = mix(s, float3(0.12, 0.34, 0.46), max(every(ll.y, 15, 1.0), abs(ll.y) < 76 ? every(ll.x, 15, 1.0) : 0.0) * 0.30); }
        else if (look == VIEW_ORE) { s = mix(float3(0.020, 0.085, 0.125), float3(0.006, 0.026, 0.050), smoothstep(0.0, 420.0, km + 60 * g1)) * (1 + 0.3 * g1); }
        else { s = mix(float3(0.060, 0.500, 0.500), float3(0.014, 0.225, 0.440), smoothstep(4.0, 135.0, km + 50 * g1)); s = mix(s, float3(0.006, 0.090, 0.290), smoothstep(1.5, 5.0, deep + g1) * smoothstep(120.0, 700.0, km)); s *= 1 + 0.22 * g1 + 0.20 * g2 * smoothstep(1.6, 0.4, far);
            const float lap = 14 + 7 * sin(t * 0.8 + 40 * g1); s = mix(s, float3(0.90, 0.98, 0.97), smoothstep(lap + 5, lap - 4, km + 8 * g2) * 0.70 * smoothstep(1.7, 0.6, far) + 0.20 * smoothstep(5.0, 1.5, abs(km - lap - 26 - 10 * g2)) * smoothstep(1.9, 0.8, far)); }
        const float sun = saturate(dot(u, f.sun.xyz)), lit_ = ball_lit(p * GLOBE_R, u, f, near); if (look != VIEW_CHART) { s *= SUN * 0.72 * sun * (0.45 + 0.55 * lit_) + float3(0.34, 0.44, 0.58); const float3 m = normalize(f.sun.xyz - d); s += (look == VIEW_ORE ? 0.10 : 0.30) * SUN * pow(saturate(dot(normalize(u + (g2 * 0.05 + g1 * 0.03)), m)), 220.0) * lit_; }
        const float rim = pow(1 - saturate(dot(u, -d)), 3.2) * smoothstep(0.0, 1.0, b); s = mix(s, air, rim * 0.80) + ring * float3(0.5, 0.9, 1.0); s = mix(s, float3(1), rimline * 0.8); c = mix(back, s, in); const float4 z = f.vp * float4(p * GLOBE_R, 1); o.z = in > 0.5 ? z.z / z.w : 0; }
    o.c = float4(tone(c), 1); return o;
}

// ---- the little models that stand on it ----
struct Toy { packed_float3 p; float size, tall, turn; uint a, b, country; };
static float3 toy_point(const device Vtx &i, const device Toy &k, constant Look &g, thread float3 &n, thread float3 &u, thread float3 &d) {
    const float3 at = float3(k.p); const float r = length(at); d = at / r; const Bent o = bent(d, g.bend); u = o.u; const float c = cos(k.turn), s = sin(k.turn); const float3 x = o.e * c + o.n * s, z = o.n * c - o.e * s, q = float3(i.p) * float3(1, k.tall, 1) * k.size, m = float3(char3(packed_char3(i.n[0], i.n[1], i.n[2])));
    n = normalize(x * m.x + u * m.y + z * m.z); const float lift = k.country < 64 ? g.lift[k.country] + (g.hover == float(k.country) ? 0.006 : 0) : 0; return (o.p + u * (r - 1 + lift + q.y) + x * q.x + z * q.z) * GLOBE_R;
}
struct T { float4 pos [[position]]; float3 w, n, u; half3 c; float soft, glow; };
vertex T toy_v(uint id [[vertex_id]], uint n [[instance_id]], const device Vtx *v [[buffer(0)]], constant Frame &f [[buffer(1)]], constant Look &g [[buffer(2)]], const device Toy *toy [[buffer(3)]]) {
    const device Vtx &i = v[id]; const device Toy &k = toy[n]; T o; float3 N, u, d; o.w = toy_point(i, k, g, N, u, d); o.n = N; o.u = u; o.pos = f.vp * float4(o.w, 1); const uint m = uint(i.n[3]); const float3 raw = float3(i.c[0], i.c[1], i.c[2]) / 255, b = raw * 255 / 128; float3 c;
    if (m == MAT_LEAF || m == MAT_CROWN || m == MAT_PAINT || m == MAT_ROCK) c = hex(k.a) * b * b; else if (m == MAT_GLOW) c = pow(hex(k.a), float3(1.7)) * b * b; else if (m == MAT_TRIM) c = hex(k.b) * b * b; else if (m == MAT_WALL) c = hex(i.c[3] & W_B ? k.b : k.a) * b.r * b.r; else if (m == MAT_ROOF) c = hex(k.b); else if (m == MAT_CLOUD) c = float3(1); else c = lin(raw);
    o.c = half3(m == MAT_CLOUD || m == MAT_GLOW ? c : c * mix(0.72, 1.08, saturate(i.p[1] * 0.16))); o.soft = m == MAT_CLOUD ? 1 : m == MAT_LEAF || m == MAT_CROWN ? 0.35 : 0; o.glow = m == MAT_GLOW; return o;
}
vertex float4 toy_s(uint id [[vertex_id]], uint n [[instance_id]], const device Vtx *v [[buffer(0)]], constant float4x4 &m [[buffer(1)]], constant Look &g [[buffer(2)]], const device Toy *toy [[buffer(3)]]) { float3 q, u, d; return m * float4(toy_point(v[id], toy[n], g, q, u, d), 1); }
fragment float4 toy_f(T i [[stage_in]], constant Frame &f [[buffer(1)]], constant Look &g [[buffer(2)]], depth2d<float> near [[texture(0)]]) {
    const float3 n = normalize(i.n), u = normalize(i.u), e = normalize(f.eye.xyz - i.w); const float sun = saturate((dot(n, f.sun.xyz) + i.soft * 0.6) / (1 + i.soft * 0.6)), s = ball_lit(i.w, n, f, near); float3 c = float3(i.c) * (SUN * 1.05 * sun * mix(s, 1, i.soft * 0.4) + mix(float3(0.20, 0.23, 0.30), float3(0.36, 0.45, 0.60), 0.5 + 0.5 * dot(n, u)) * (1 + i.soft * 0.35) + 0.55 * i.glow);
    if (i.glow > 0) c += pow(1 - saturate(dot(n, e)), 2.0) * float3(i.c) * 1.2; const float rim = pow(1 - saturate(dot(u, e)), 3.0) * smoothstep(0.0, 1.0, g.bend); return float4(tone(mix(c, air_of(g), rim * 0.45)), 1);
}

// Repeatable randomness: the same numbers in always give the same numbers out.
#pragma once
#include <math.h>
#include <stdint.h>

static inline float clampf(float x, float a, float b) { return fminf(fmaxf(x, a), b); }
static inline float hyp(float x, float y) { return sqrtf(x * x + y * y); } // hypotf also survives numbers near the limits, which costs a quarter of the time it takes to make a world
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline float ramp(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); } // 0 at a, 1 at b, eased
static inline float smin(float a, float b, float k) { float h = clampf(.5f + .5f * (b - a) / k, 0, 1); return mixf(b, a, h) - k * h * (1 - h); }
static inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }

static inline uint32_t hash2(int x, int z, uint32_t s) {
    uint32_t h = (uint32_t)x * 0x9e3779b1u ^ (uint32_t)z * 0x85ebca77u ^ s * 0xc2b2ae3du;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h;
}
static inline float rnd(int x, int z, uint32_t s) { return (hash2(x, z, s) >> 8) * 0x1p-24f; } // 0..1

static inline float noise(float x, float z, uint32_t s) { // smooth hills, about -1..1
    float fx = floorf(x), fz = floorf(z), u = x - fx, v = z - fz, c[4]; int i = (int)fx, j = (int)fz;
    for (int q = 0; q < 4; q++) {
        uint32_t h = hash2(i + (q & 1), j + (q >> 1), s);
        c[q] = (((int)(h & 0xffff) - 32768) * (u - (q & 1)) + ((int)(h >> 16) - 32768) * (v - (q >> 1))) * (1 / 21000.f);
    }
    u = u * u * u * (u * (u * 6 - 15) + 10); v = v * v * v * (v * (v * 6 - 15) + 10);
    return mixf(mixf(c[0], c[1], u), mixf(c[2], c[3], u), v);
}
static inline float fbm(float x, float z, uint32_t s, int octaves) {
    float a = .5f, t = 0;
    for (int o = 0; o < octaves; o++) { t += a * noise(x, z, s + (uint32_t)o); float q = 1.62f * x - 1.21f * z; z = 1.21f * x + 1.62f * z + 5.3f; x = q; a *= .5f; }
    return t;
}
static inline float ridges(float x, float z, uint32_t s, int octaves) { // 0..1, sharp crests
    float a = .5f, t = 0, w = 1;
    for (int o = 0; o < octaves; o++) { float n = 1 - fabsf(noise(x, z, s + (uint32_t)o)) * 1.25f; n = fmaxf(n, 0); n *= n * w; w = clampf(n * 1.8f, 0, 1); t += a * n; float q = 1.62f * x - 1.21f * z; z = 1.21f * x + 1.62f * z + 5.3f; x = q; a *= .5f; }
    return t;
}

// For building models: a little vector maths, and the builder that turns triangles into a model.
#pragma once
#include "game.h"
#include "noise.h"
typedef struct { float x, y, z; } V3;
static inline V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static inline V3 add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 mul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline V3 mad(V3 a, V3 b, float k) { return v3(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k); }
static inline V3 lerp(V3 a, V3 b, float t) { return mad(mul(a, 1 - t), b, t); }
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 norm(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-9f ? mul(a, 1 / l) : v3(0, 1, 0); }

// Triangles go in, shared corners are found, and out comes a model. Corners run anticlockwise seen from outside.
typedef struct { Mesh *m; Model *o; int lod; uint32_t v0; int full, extra; } B; // extra: goes into c[3] of the simple shapes
void pt(B *, V3 p, V3 n, uint32_t col, int mat, int extra);
void begin(B *, Mesh *, int id, float far0, float far1, float far2, float far3);
void level(B *);
void end(B *);
void fresh(B *); // corners added from now on are never shared with earlier ones
void built_build(Mesh *); // built.c

static inline void tri(B *b, V3 p, V3 q, V3 r, uint32_t col, int mat) { V3 n = norm(cross(sub(q, p), sub(r, p))); pt(b, p, n, col, mat, b->extra); pt(b, q, n, col, mat, b->extra); pt(b, r, n, col, mat, b->extra); }
static inline uint32_t gray(float v) { int k = (int)clampf(v * 128, 0, 255); return (uint32_t)(k << 16 | k << 8 | k); }
static inline uint32_t warm(float v, float w) { int r = (int)clampf(v * 128 * (1 + w), 0, 255), g = (int)clampf(v * 128, 0, 255), l = (int)clampf(v * 128 * (1 - w * 1.6f), 0, 255); return (uint32_t)(r << 16 | g << 8 | l); } // w above 0 is yellower
static inline float r1(uint32_t *s) { *s = *s * 1664525u + 1013904223u; uint32_t h = *s; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 13; return (h >> 8) * 0x1p-24f; }
static inline float rr(uint32_t *s, float a, float b) { return a + (b - a) * r1(s); }
static inline uint32_t dim(uint32_t c, float k) { uint32_t o = 0; for (int q = 0; q < 24; q += 8) o |= (uint32_t)clampf((float)(c >> q & 255) * k, 0, 255) << q; return o; }

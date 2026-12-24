// The loops that run over everything. The plain C ones are the truth; the others must match them exactly, and are only here because they were measured to be faster (make speed).
#include "sim.h"
#include <arm_neon.h>

// ---- plain C ----
#define ACC (FINE / 1200) // 3 metres a second, every second
static uint32_t move_c(uint16_t *along, const uint16_t *stop, const uint8_t *pace, uint32_t n, uint32_t *out) {
    uint32_t k = 0; for (uint32_t i = 0; i < n; i++) { along[i] = (uint16_t)(along[i] + pace[i]); if (along[i] >= stop[i]) out[k++] = i; }
    return k;
}
static void feel_c(uint8_t *food, uint8_t *mood, const uint8_t *paid, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) { food[i] = food[i] ? food[i] - 1 : 0; const uint32_t want = (food[i] >> 1) + paid[i] + 40u; mood[i] = (uint8_t)((mood[i] * 15u + want + 8) >> 4); }
}
static int32_t least(int32_t a, int32_t b) { return a < b ? a : b; }
static uint32_t drive_c(int32_t *pos, int32_t *speed, const int32_t *top, const int32_t *gap, const int32_t *end, uint32_t n, uint32_t *out) {
    uint32_t k = 0; for (uint32_t i = 0; i < n; i++) { const int32_t g = gap[i] > 0 ? gap[i] >> 5 : 0; speed[i] = least(least(speed[i] + ACC, top[i]), g); pos[i] += speed[i]; if (pos[i] >= end[i]) out[k++] = i; }
    return k;
}
static uint32_t sweep_c(uint16_t (*dist)[LANES], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    uint32_t moved = 0; for (uint32_t q = 0; q < nodes; q++) { const uint32_t n = order[q];
        for (uint32_t l = first[n]; l < first[n + 1]; l++) for (uint32_t k = 0; k < LANES; k++) { uint32_t d = (uint32_t)dist[to[l]][k] + cost[l]; if (d > FAR_OFF) d = FAR_OFF; if (d < dist[n][k]) dist[n][k] = (uint16_t)d, moved = 1; } }
    return moved;
}
static void pick_c(uint8_t *next, const uint16_t (*dist)[LANES], const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    for (uint32_t n = 0; n < nodes; n++, next += NODES) for (uint32_t k = 0; k < LANES; k++) { uint32_t best = FAR_OFF; next[k] = 255; for (uint32_t l = first[n]; l < first[n + 1]; l++) { const uint32_t d = (uint32_t)dist[to[l]][k] + cost[l]; if (d < best) best = d, next[k] = (uint8_t)(l - first[n]); } }
}
const Hot HOT_C = {"C", move_c, feel_c, drive_c, sweep_c, pick_c};

// ---- NEON: 8 to 64 of them at a time ----
static uint32_t move_n(uint16_t *along, const uint16_t *stop, const uint8_t *pace, uint32_t n, uint32_t *out) {
    static const uint8_t B[16] = {1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128}; const uint8x16_t bit = vld1q_u8(B); uint32_t k = 0;
    for (uint32_t i = 0; i < n; i += 64) { uint8x16_t m[4];
        for (uint32_t j = 0; j < 4; j++) { const uint32_t o = i + j * 16; const uint8x16_t p = vld1q_u8(pace + o); const uint16x8_t a = vaddw_u8(vld1q_u16(along + o), vget_low_u8(p)), b = vaddw_high_u8(vld1q_u16(along + o + 8), p); vst1q_u16(along + o, a); vst1q_u16(along + o + 8, b);
            m[j] = vandq_u8(vuzp1q_u8(vreinterpretq_u8_u16(vcgeq_u16(a, vld1q_u16(stop + o))), vreinterpretq_u8_u16(vcgeq_u16(b, vld1q_u16(stop + o + 8)))), bit); }
        const uint8x16_t q = vpaddq_u8(vpaddq_u8(m[0], m[1]), vpaddq_u8(m[2], m[3])); // one bit for each of the 64
        for (uint64_t w = vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(q, q)), 0); w; w &= w - 1) out[k++] = i + (uint32_t)__builtin_ctzll(w); }
    return k;
}
static void feel_n(uint8_t *food, uint8_t *mood, const uint8_t *paid, uint32_t n) {
    const uint8x16_t one = vdupq_n_u8(1), k15 = vdupq_n_u8(15); const uint16x8_t add = vdupq_n_u16(48);
    for (uint32_t i = 0; i < n; i += 16) { const uint8x16_t f = vqsubq_u8(vld1q_u8(food + i), one), h = vshrq_n_u8(f, 1), p = vld1q_u8(paid + i), m = vld1q_u8(mood + i); vst1q_u8(food + i, f);
        const uint16x8_t a = vmlal_u8(vaddq_u16(vaddl_u8(vget_low_u8(h), vget_low_u8(p)), add), vget_low_u8(m), vget_low_u8(k15)), b = vmlal_high_u8(vaddq_u16(vaddl_high_u8(h, p), add), m, k15); vst1q_u8(mood + i, vshrn_high_n_u16(vshrn_n_u16(a, 4), b, 4)); }
}
static uint32_t drive_n(int32_t *pos, int32_t *speed, const int32_t *top, const int32_t *gap, const int32_t *end, uint32_t n, uint32_t *out) {
    static const uint16_t B[8] = {1, 2, 4, 8, 16, 32, 64, 128}; const uint16x8_t bit = vld1q_u16(B); const int32x4_t acc = vdupq_n_s32(ACC), zero = vdupq_n_s32(0); uint32_t k = 0;
    for (uint32_t i = 0; i < n; i += 8) { uint32x4_t m[2];
        for (uint32_t j = 0; j < 2; j++) { const uint32_t o = i + j * 4; const int32x4_t v = vminq_s32(vminq_s32(vaddq_s32(vld1q_s32(speed + o), acc), vld1q_s32(top + o)), vshrq_n_s32(vmaxq_s32(vld1q_s32(gap + o), zero), 5)), p = vaddq_s32(vld1q_s32(pos + o), v); vst1q_s32(speed + o, v); vst1q_s32(pos + o, p); m[j] = vcgeq_s32(p, vld1q_s32(end + o)); }
        for (uint32_t w = vaddvq_u16(vandq_u16(vuzp1q_u16(vreinterpretq_u16_u32(m[0]), vreinterpretq_u16_u32(m[1])), bit)); w; w &= w - 1) out[k++] = i + (uint32_t)__builtin_ctz(w); }
    return k;
}
static uint32_t sweep_n(uint16_t (*dist)[LANES], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    uint16x8_t moved = vdupq_n_u16(0); for (uint32_t q = 0; q < nodes; q++) { const uint32_t n = order[q]; const uint16x8x4_t was = vld1q_u16_x4(dist[n]); uint16x8x4_t d = was;
        for (uint32_t l = first[n], e = first[n + 1]; l < e; l++) { const uint16x8_t c = vld1q_dup_u16(cost + l); const uint16x8x4_t o = vld1q_u16_x4(dist[to[l]]); for (int k = 0; k < 4; k++) d.val[k] = vminq_u16(d.val[k], vqaddq_u16(o.val[k], c)); }
        moved = vorrq_u16(moved, vorrq_u16(vorrq_u16(veorq_u16(d.val[0], was.val[0]), veorq_u16(d.val[1], was.val[1])), vorrq_u16(veorq_u16(d.val[2], was.val[2]), veorq_u16(d.val[3], was.val[3])))); vst1q_u16_x4(dist[n], d); }
    return vmaxvq_u16(moved) != 0;
}
static void pick_n(uint8_t *next, const uint16_t (*dist)[LANES], const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    for (uint32_t n = 0; n < nodes; n++, next += NODES) { uint16x8_t best[4]; uint8x16_t way[2] = {vdupq_n_u8(255), vdupq_n_u8(255)}; for (int k = 0; k < 4; k++) best[k] = vdupq_n_u16(FAR_OFF);
        for (uint32_t l = first[n], e = first[n + 1]; l < e; l++) { const uint16x8_t c = vld1q_dup_u16(cost + l); const uint16x8x4_t o = vld1q_u16_x4(dist[to[l]]); const uint8x16_t w = vdupq_n_u8((uint8_t)(l - first[n]));
            for (int k = 0; k < 2; k++) { const uint16x8_t a = vqaddq_u16(o.val[k * 2], c), b = vqaddq_u16(o.val[k * 2 + 1], c); way[k] = vbslq_u8(vuzp1q_u8(vreinterpretq_u8_u16(vcltq_u16(a, best[k * 2])), vreinterpretq_u8_u16(vcltq_u16(b, best[k * 2 + 1]))), w, way[k]); best[k * 2] = vminq_u16(best[k * 2], a); best[k * 2 + 1] = vminq_u16(best[k * 2 + 1], b); } }
        vst1q_u8(next, way[0]); vst1q_u8(next + 16, way[1]); }
}
const Hot HOT_NEON = {"NEON", move_n, feel_n, drive_n, sweep_n, pick_n};

// ---- handwritten assembly: fast.S ----
uint32_t move_asm(uint16_t *, const uint16_t *, const uint8_t *, uint32_t, uint32_t *);
uint32_t sweep_asm(uint16_t (*)[LANES], const uint16_t *, const uint16_t *, const uint16_t *, const uint16_t *, uint32_t);
const Hot HOT_ASM = {"asm", move_asm, feel_c, drive_n, sweep_asm, pick_n};
const Hot HOT_BEST = {"best", move_asm, feel_c, drive_n, sweep_asm, pick_n}; // the winner of each race in `make speed`

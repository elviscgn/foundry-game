// The loops that run over everything. The plain C ones are the truth; the others must match them exactly, and are only here because they were measured to be faster (make speed).
#include "sim.h"
#include <arm_neon.h>
#include <string.h>

// ---- plain C ----
#define ACC (FINE / 1200) // 3 metres a second, every second
_Static_assert(ACC == 54 && NODES == 1024 && LANES == 32, "fast.S has these numbers written in it");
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

// ---- C written for speed: the same ideas as below, in a shape the compiler can turn into NEON by itself ----
static uint32_t word(const uint16_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t plus(uint16_t a, uint16_t b) { const uint16_t c = (uint16_t)(a + b); return c < a ? FAR_OFF : c; }
static uint32_t move_t(uint16_t *restrict along, const uint16_t *restrict stop, const uint8_t *restrict pace, uint32_t n, uint32_t *restrict out) {
    uint32_t k = 0; for (uint32_t i = 0; i < n; i += 64, along += 64, stop += 64, pace += 64) { uint16_t any = 0;
        for (uint32_t j = 0; j < 64; j++) { const uint16_t a = (uint16_t)(along[j] + pace[j]); along[j] = a; any |= a >= stop[j] ? 0xffff : 0; }
        if (any) for (uint32_t j = 0; j < 64; j++) out[k] = i + j, k += along[j] >= stop[j]; }
    return k;
}
static void feel_t(uint8_t *restrict food, uint8_t *restrict mood, const uint8_t *restrict paid, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) { const uint8_t f = food[i] ? food[i] - 1 : 0, w = (uint8_t)((f >> 1) + paid[i] + 48), m = mood[i]; food[i] = f; mood[i] = (uint8_t)(m + ((int8_t)((w - m) >> 1) >> 3)); }
}
static uint32_t drive_t(int32_t *restrict pos, int32_t *restrict speed, const int32_t *restrict top, const int32_t *restrict gap, const int32_t *restrict end, uint32_t n, uint32_t *restrict out) {
    uint32_t k = 0; for (uint32_t i = 0; i < n; i += 16) { uint32_t m = 0;
        for (uint32_t j = 0; j < 16; j++) { int32_t v = least(speed[i + j] + ACC, top[i + j]); v = least(v, gap[i + j] >> 5); v = v > 0 ? v : 0; const int32_t p = pos[i + j] + v; speed[i + j] = v; pos[i + j] = p; m |= (uint32_t)(p >= end[i + j]) << j; }
        out[k] = i + (uint32_t)(m ? __builtin_ctz(m) : 0); k += m != 0; for (m &= m - 1; __builtin_expect(m != 0, 0); m &= m - 1) out[k++] = i + (uint32_t)__builtin_ctz(m); }
    return k;
}
static uint32_t sweep_t(uint16_t (*dist)[LANES], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    uint16_t moved[LANES] = {0}; for (uint32_t q = 0; q < nodes; q++) { const uint32_t n = order[q], f = first[n], e = first[n + 1], m = e - f; uint16_t d[LANES], was[LANES]; memcpy(d, dist[n], sizeof d); memcpy(was, d, sizeof was);
        if (m - 1 < 4) { const uint16_t c0 = cost[f], c1 = m > 1 ? cost[f + 1] : FAR_OFF, c2 = m > 2 ? cost[f + 2] : FAR_OFF, c3 = m > 3 ? cost[f + 3] : FAR_OFF; const uint16_t *restrict a0 = dist[to[f]], *restrict a1 = dist[to[f + 1]], *restrict a2 = dist[to[f + 2]], *restrict a3 = dist[to[f + 3]];
            for (uint32_t k = 0; k < LANES; k++) { uint16_t x = d[k], y = plus(a0[k], c0); x = y < x ? y : x; y = plus(a1[k], c1); x = y < x ? y : x; y = plus(a2[k], c2); x = y < x ? y : x; y = plus(a3[k], c3); d[k] = y < x ? y : x; } }
        else for (uint32_t l = f; l < e; l++) { const uint16_t c = cost[l]; const uint16_t *restrict a = dist[to[l]]; for (uint32_t k = 0; k < LANES; k++) { const uint16_t y = plus(a[k], c); d[k] = y < d[k] ? y : d[k]; } }
        for (uint32_t k = 0; k < LANES; k++) moved[k] |= was[k] ^ d[k]; memcpy(dist[n], d, sizeof d); }
    uint16_t any = 0; for (uint32_t k = 0; k < LANES; k++) any |= moved[k]; return any != 0;
}
static void pick_t(uint8_t *restrict next, const uint16_t (*restrict dist)[LANES], const uint16_t *restrict first, const uint16_t *restrict to, const uint16_t *restrict cost, uint32_t nodes) {
    for (uint32_t n = 0; n < nodes; n++, next += NODES) { const uint32_t f = first[n], e = first[n + 1]; const uint16_t *d = dist[n]; uint8_t way[LANES]; memset(way, (int)(e - f - 1), sizeof way); // it is the last road, unless an earlier one is as short
        for (uint32_t l = e > f ? e - 1 : f; l-- > f;) { const uint16_t c = cost[l], *a = dist[to[l]]; const uint8_t w = (uint8_t)(l - f); for (uint32_t k = 0; k < LANES; k++) way[k] = plus(a[k], c) == d[k] ? w : way[k]; }
        for (uint32_t k = 0; k < LANES; k++) next[k] = d[k] == FAR_OFF ? 255 : way[k]; }
}
const Hot HOT_TUNED = {"tuned C", move_t, feel_t, drive_t, sweep_t, pick_t};

// ---- NEON: 16 to 64 of them at a time ----
// Almost never has anybody of these 64 arrived, so first one quick question about all of them together.
static uint32_t move_n(uint16_t *along, const uint16_t *stop, const uint8_t *pace, uint32_t n, uint32_t *out) {
    static const uint8_t B[16] = {1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128}; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i += 64, along += 64, stop += 64, pace += 64) { uint8x16_t m[4];
        for (uint32_t j = 0; j < 4; j++) { const uint8x16_t p = vld1q_u8(pace + j * 16); const uint16x8_t a = vaddw_u8(vld1q_u16(along + j * 16), vget_low_u8(p)), b = vaddw_high_u8(vld1q_u16(along + j * 16 + 8), p); vst1q_u16(along + j * 16, a); vst1q_u16(along + j * 16 + 8, b);
            m[j] = vuzp1q_u8(vreinterpretq_u8_u16(vcgeq_u16(a, vld1q_u16(stop + j * 16))), vreinterpretq_u8_u16(vcgeq_u16(b, vld1q_u16(stop + j * 16 + 8)))); }
        const uint8x16_t any = vorrq_u8(vorrq_u8(m[0], m[1]), vorrq_u8(m[2], m[3])); if (__builtin_expect(vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(any), 4)), 0) == 0, 1)) continue;
        const uint8x16_t bit = vld1q_u8(B), q = vpaddq_u8(vpaddq_u8(vandq_u8(m[0], bit), vandq_u8(m[1], bit)), vpaddq_u8(vandq_u8(m[2], bit), vandq_u8(m[3], bit))); // one bit for each of the 64
        for (uint64_t w = vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(q, q)), 0); w; w &= w - 1) out[k++] = i + (uint32_t)__builtin_ctzll(w); }
    return k;
}
// mood = (15 mood + want + 8) / 16 is mood + (want + 8 - mood) / 16, and that fits in 8 bits because want + 8 is at most 255
static void feel_n(uint8_t *food, uint8_t *mood, const uint8_t *paid, uint32_t n) {
    const uint8x16_t one = vdupq_n_u8(1), k48 = vdupq_n_u8(48);
    #define FEEL(o) { const uint8x16_t f = vqsubq_u8(vld1q_u8(food + (o)), one), m = vld1q_u8(mood + (o)), w = vsraq_n_u8(vaddq_u8(vld1q_u8(paid + (o)), k48), f, 1); vst1q_u8(food + (o), f); vst1q_u8(mood + (o), vreinterpretq_u8_s8(vsraq_n_s8(vreinterpretq_s8_u8(m), vreinterpretq_s8_u8(vhsubq_u8(w, m)), 3))); }
    uint32_t i = 0; for (; i + 64 <= n; i += 64) { FEEL(i) FEEL(i + 16) FEEL(i + 32) FEEL(i + 48) } for (; i < n; i += 16) FEEL(i)
}
static uint32_t drive_n(int32_t *pos, int32_t *speed, const int32_t *top, const int32_t *gap, const int32_t *end, uint32_t n, uint32_t *out) {
    const int32x4_t acc = vdupq_n_s32(ACC), zero = vdupq_n_s32(0); uint32_t k = 0;
    for (uint32_t i = 0; i < n; i += 16, pos += 16, speed += 16, top += 16, gap += 16, end += 16) { const int32x4x4_t v = vld1q_s32_x4(speed), t = vld1q_s32_x4(top), g = vld1q_s32_x4(gap), p = vld1q_s32_x4(pos), e = vld1q_s32_x4(end); int32x4x4_t w, q; uint32x4_t m[4];
        for (int j = 0; j < 4; j++) { w.val[j] = vminq_s32(vminq_s32(vaddq_s32(v.val[j], acc), t.val[j]), vshrq_n_s32(vmaxq_s32(g.val[j], zero), 5)); q.val[j] = vaddq_s32(p.val[j], w.val[j]); m[j] = vcgeq_s32(q.val[j], e.val[j]); }
        vst1q_s32_x4(speed, w); vst1q_s32_x4(pos, q); const uint8x16_t b = vuzp1q_u8(vreinterpretq_u8_u16(vuzp1q_u16(vreinterpretq_u16_u32(m[0]), vreinterpretq_u16_u32(m[1]))), vreinterpretq_u8_u16(vuzp1q_u16(vreinterpretq_u16_u32(m[2]), vreinterpretq_u16_u32(m[3]))));
        uint64_t x = vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(b), 4)), 0) & 0x1111111111111111u;
        out[k] = i + ((uint32_t)(x ? __builtin_ctzll(x) : 0) >> 2); k += x != 0; // always writes down the first one, but only keeps the line if there was one: nothing to guess
        for (x &= x - 1; __builtin_expect(x != 0, 0); x &= x - 1) out[k++] = i + ((uint32_t)__builtin_ctzll(x) >> 2); }
    return k;
}
// Crossings have 1 to 4 roads, and guessing wrong how many costs more than the sums do. So it always looks at 4; those that are not there cost FAR_OFF, and can never be shorter.
const uint16_t HOT_GONE[5][4] = {{FAR_OFF, FAR_OFF, FAR_OFF, FAR_OFF}, {0, FAR_OFF, FAR_OFF, FAR_OFF}, {0, 0, FAR_OFF, FAR_OFF}, {0, 0, 0, FAR_OFF}, {0, 0, 0, 0}};
static uint32_t sweep_n(uint16_t (*dist)[LANES], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    uint16x8_t moved = vdupq_n_u16(0); for (uint32_t q = 0; q < nodes; q++) { const uint32_t n = order[q], fe = word(first + n), f = fe & 0xffff, e = fe >> 16; const uint16x8x4_t was = vld1q_u16_x4(dist[n]); uint16x8x4_t d = was;
        if (__builtin_expect(e - f - 1 < 4, 1)) { const uint16x4_t c = vorr_u16(vld1_u16(cost + f), vld1_u16(HOT_GONE[e - f])); uint64_t t; memcpy(&t, to + f, 8);
            #define BY(i) { const uint16x8_t w = vdupq_lane_u16(c, i); const uint16x8x4_t o = vld1q_u16_x4(dist[t >> (16 * i) & 0xffff]); for (int k = 0; k < 4; k++) d.val[k] = vminq_u16(d.val[k], vqaddq_u16(o.val[k], w)); }
            BY(0) BY(1) BY(2) BY(3) }
        else for (uint32_t l = f; l < e; l++) { const uint16x8_t c = vld1q_dup_u16(cost + l); const uint16x8x4_t o = vld1q_u16_x4(dist[to[l]]); for (int k = 0; k < 4; k++) d.val[k] = vminq_u16(d.val[k], vqaddq_u16(o.val[k], c)); }
        moved = vorrq_u16(moved, vorrq_u16(vorrq_u16(veorq_u16(d.val[0], was.val[0]), veorq_u16(d.val[1], was.val[1])), vorrq_u16(veorq_u16(d.val[2], was.val[2]), veorq_u16(d.val[3], was.val[3])))); vst1q_u16_x4(dist[n], d); }
    return vmaxvq_u16(moved) != 0;
}
// The distances are finished, so the way out is the first road that gives exactly this distance: the last road, unless an earlier one does.
static uint8x16_t same(uint16x8_t a, uint16x8_t b, uint16x8_t x, uint16x8_t y) { return vuzp1q_u8(vreinterpretq_u8_u16(vceqq_u16(a, x)), vreinterpretq_u8_u16(vceqq_u16(b, y))); }
static void pick_n(uint8_t *next, const uint16_t (*dist)[LANES], const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes) {
    const uint16x8_t off = vdupq_n_u16(FAR_OFF); for (uint32_t n = 0; n < nodes; n++, next += NODES) { const uint32_t fe = word(first + n), f = fe & 0xffff, e = fe >> 16; const uint16x8x4_t d = vld1q_u16_x4(dist[n]); uint8x16_t w0 = vdupq_n_u8((uint8_t)(e - f - 1)), w1 = w0;
        #define WAY(road, c) { const uint16x8x4_t o = vld1q_u16_x4(dist[road]); w0 = vbslq_u8(same(vqaddq_u16(o.val[0], c), vqaddq_u16(o.val[1], c), d.val[0], d.val[1]), i, w0); w1 = vbslq_u8(same(vqaddq_u16(o.val[2], c), vqaddq_u16(o.val[3], c), d.val[2], d.val[3]), i, w1); }
        if (__builtin_expect(e - f - 1 < 4, 1)) { const uint16x4_t c = vorr_u16(vld1_u16(cost + f), vld1_u16(HOT_GONE[e - f])); uint64_t t; memcpy(&t, to + f, 8);
            { const uint8x16_t i = vdupq_n_u8(2); WAY(t >> 32 & 0xffff, vdupq_lane_u16(c, 2)) } { const uint8x16_t i = vdupq_n_u8(1); WAY(t >> 16 & 0xffff, vdupq_lane_u16(c, 1)) } { const uint8x16_t i = vdupq_n_u8(0); WAY(t & 0xffff, vdupq_lane_u16(c, 0)) } }
        else for (uint32_t l = e > f ? e - 1 : f; l-- > f;) { const uint8x16_t i = vdupq_n_u8((uint8_t)(l - f)); WAY(to[l], vld1q_dup_u16(cost + l)) }
        vst1q_u8(next, vorrq_u8(w0, same(d.val[0], d.val[1], off, off))); vst1q_u8(next + 16, vorrq_u8(w1, same(d.val[2], d.val[3], off, off))); }
}
const Hot HOT_NEON = {"NEON", move_n, feel_n, drive_n, sweep_n, pick_n};

// ---- handwritten assembly: fast.S ----
uint32_t move_asm(uint16_t *, const uint16_t *, const uint8_t *, uint32_t, uint32_t *);
void feel_asm(uint8_t *, uint8_t *, const uint8_t *, uint32_t);
uint32_t drive_asm(int32_t *, int32_t *, const int32_t *, const int32_t *, const int32_t *, uint32_t, uint32_t *);
uint32_t sweep_asm(uint16_t (*)[LANES], const uint16_t *, const uint16_t *, const uint16_t *, const uint16_t *, uint32_t);
void pick_asm(uint8_t *, const uint16_t (*)[LANES], const uint16_t *, const uint16_t *, const uint16_t *, uint32_t);
const Hot HOT_ASM = {"assembly", move_asm, feel_asm, drive_asm, sweep_asm, pick_asm};
const Hot HOT_BEST = {"best", move_n, feel_t, drive_asm, sweep_asm, pick_asm}; // the winner of each race in `make speed`. After a tie, the one that is easier to change

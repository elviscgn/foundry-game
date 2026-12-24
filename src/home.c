// The home island. The coast, the hills and what grows where are real; beaches, reefs and creeks are filled in here.
#include "game.h"
#include "noise.h"
#include "home.h"
#include "zanzibar.h"
#ifndef MAP_FILE
#define MAP_FILE "assets/zanzibar.bin"
#endif
__asm__(".section __TEXT,__const\n.globl _home_map\n.p2align 4\n_home_map:\n.incbin \"" MAP_FILE "\"\n.text\n");
extern const Zanzibar home_map;
const Village HOME_VILLAGE[VILLAGES] = {{"Nungwi", -463, -1800}, {"Chwaka", 262, 327}, {"Makunduchi", 815, 1600}, {"Paje", 755, 839}, {"Matemwe", -166, -1196}, {"Kizimkazi", 428, 1769}, {"Jambiani", 830, 1116}, {"Kiwengwa", 10, -503}, {"Mkokotoni", -654, -1096}, {"Mahonda", -679, -543}, {"Fumba", -528, 1065}};

static float far_of(int v) { const float a = v / 127.f; return a * fabsf(a) * ZFAR; }
static float coast(float x, float z) { // metres to the sea on the map
    x = x / ZCELL + ZW / 2; z = z / ZCELL + ZH / 2; const float X = clampf(x, 0, ZW - 1.01f), Z = clampf(z, 0, ZH - 1.01f), past = hyp(x - X, z - Z) * ZCELL; x = X; z = Z; const int i = (int)x, j = (int)z; const int8_t *a = &home_map.coast[j][i];
    return -past + mixf(mixf(far_of(a[0]), far_of(a[1]), x - i), mixf(far_of(a[ZW]), far_of(a[ZW + 1]), x - i), z - j);
}
static float soft(const uint8_t *map, int step, float x, float z) { // a smooth curve through the nine samples around a place
    x = x / (ZCELL * ZC) + ZW / ZC / 2; z = z / (ZCELL * ZC) + ZH / ZC / 2; const int i = (int)lrintf(x), j = (int)lrintf(z); if (i < 1 || j < 1 || i >= ZW / ZC - 1 || j >= ZH / ZC - 1) return 0;
    const float u = x - i, v = z - j, a[3] = {.5f * (.5f - u) * (.5f - u), .75f - u * u, .5f * (.5f + u) * (.5f + u)}, b[3] = {.5f * (.5f - v) * (.5f - v), .75f - v * v, .5f * (.5f + v) * (.5f + v)}; float t = 0;
    for (int q = 0; q < 9; q++) t += a[q % 3] * b[q / 3] * map[((j + q / 3 - 1) * (ZW / ZC) + i + q % 3 - 1) * step]; return t;
}
float home_cover(float x, float z, int what) { return soft(&home_map.cover[0][0][what], 4, x, z) / 255; }
float home_east(float x, float z) { return ramp(-60, 180, x + 420 - (z + 1888) * .28f); }
float home_town(float x, float z) { const float R = 125, a = fabsf(x - HOME_X) - HOME_HX + R, b = fabsf(z - HOME_Z) - HOME_HZ + R; return (a > 0 && b > 0 ? hyp(a, b) : fmaxf(a, b)) - R; }

float home_shape(float x, float z, uint32_t s) {
    const float town = home_town(x, z), calm = ramp(25, 130, town), east = home_east(x, z), n2 = fbm(x / 46, z / 46, s + 26, 3); float d = coast(x, z);
    if (d > -70) d += calm * (7 * fbm(x / 34, z / 34, s + 9, 3)); d = smax(d, -town, 45); // the town's front reaches out to the sea
    if (d < 0) { // a lagoon, then the reef's edge, then deep water. Wide on the ocean side
        const float q = -d, wide = mixf(34, 74, east) * (1 + .45f * fbm(x / 170, z / 170, s + 12, 2)), y = -(.055f * fminf(q, 24) + .011f * q + .5f * (1 - expf(-q / 6))) - .7f * ramp(8, 30, q) * (fbm(x / 30, z / 30, s + 21, 3) + .3f);
        return fminf(mixf(y, -24, ramp(wide, wide + 46, q)), -.02f * q);
    }
    const float real = soft(&home_map.high[0][0], 1, x, z) * .5f, wet = home_cover(x, z, MANGROVE) * calm, rock = calm * ramp(.02f, .16f, fbm(x / 150, z / 150, s + 17, 2) + .08f * east); // low coral cliffs here and there
    float y = 2.0f * (1 - expf(-d / 12)) + .006f * d + .50f * real * ramp(8, 70, d) + rock * (2.0f + noise(x / 40, z / 40, s + 18)) * ramp(0, 5, d + 3 * noise(x / 11, z / 11, s + 19)) + 1.7f * n2 * ramp(20, 120, d);
    y = mixf(y, .42f + 1.5f * fbm(x / 19, z / 19, s + 31, 3), ramp(.18f, .5f, wet)); // tidal flats with creeks
    return mixf(y, 2.1f * (1 - expf(-d / 10)) + .009f * d, ramp(150, 10, town));
}

float home_cloves(float x, float z, uint32_t s) { return (1 - home_east(x, z)) * ramp(60, 110, home_town(x, z)) * ramp(6, 12, soft(&home_map.high[0][0], 1, x, z) * .5f) * ramp(.34f, .55f, home_cover(x, z, TREES)) * ramp(.03f, .07f, .10f * ramp(-250, -520, x) + fbm(x / 170, z / 170, s + 41, 2)); }

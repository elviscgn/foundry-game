// Makes assets/zanzibar.bin from two free maps: Copernicus DEM GLO-30 (heights) and ESA WorldCover 2021 (what covers the land).
// Run once: cc -O2 -Isrc tools/zanzibar.c -lz -o build/pack && build/pack FOLDER assets/zanzibar.bin
// FOLDER holds dem_S06.tif dem_S07.tif (30 m) and cover_S06.tif cover_S09.tif (10 m).
#include "geo.h"
#include "zanzibar.h"
#include <math.h>
#include <string.h>
enum { FINE = 9 }; // map dots looked at along each side of a sample
#define M_LAT 110574.0
static Tiff dem[2], cov[2];
static int cover(double lon, double lat) { int k = lat <= -6; return (int)tiff_at(&cov[k], (int)((lon - 39) * 12000), (int)(((k ? -6 : -3) - lat) * 12000)); }
static float height(double lon, double lat) { int k = lat <= -6; return tiff_at(&dem[k], (int)((lon - 39) * 3600), (int)(((k ? -6 : -5) - lat) * 3600)); }
static double lon_of(double x) { return ZLON + x * ZSCALE / (111320 * cos(ZLAT * M_PI / 180)); }
static double lat_of(double z) { return ZLAT - z * ZSCALE / M_LAT; }
static float land[ZH][ZW], kind[ZH][ZW][4], high[ZH][ZW], tmp[ZH][ZW], dist[ZH][ZW]; static uint8_t sea[ZH][ZW]; static Zanzibar out;
static void blur(float (*a)[ZW], int times) { while (times--) { memcpy(tmp, a, sizeof tmp); for (int j = 1; j < ZH - 1; j++) for (int i = 1; i < ZW - 1; i++) a[j][i] = .25f * tmp[j][i] + .125f * (tmp[j][i - 1] + tmp[j][i + 1] + tmp[j - 1][i] + tmp[j + 1][i]) + .0625f * (tmp[j - 1][i - 1] + tmp[j - 1][i + 1] + tmp[j + 1][i - 1] + tmp[j + 1][i + 1]); } }
int main(int argc, char **argv) {
    if (argc < 3) die("FOLDER OUT", "usage: pack"); char p[1024]; const char *N[4] = {"dem_S06", "dem_S07", "cover_S06", "cover_S09"};
    for (int k = 0; k < 4; k++) { snprintf(p, sizeof p, "%s/%s.tif", argv[1], N[k]); *(k < 2 ? &dem[k] : &cov[k - 2]) = tiff_open(p); }
    for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) {
        double x = (i - ZW / 2) * ZCELL, z = (j - ZH / 2) * ZCELL; int n[5] = {0};
        for (int b = 0; b < FINE; b++) for (int a = 0; a < FINE; a++) { int c = cover(lon_of(x + ((a + .5) / FINE - .5) * ZCELL), lat_of(z + ((b + .5) / FINE - .5) * ZCELL)); n[c == 80 || c == 0 ? 4 : c == 10 ? 0 : c == 50 ? 2 : c == 95 ? 3 : 1]++; }
        int all = FINE * FINE, dry = all - n[4]; land[j][i] = (float)dry / all; for (int k = 0; k < 4; k++) kind[j][i][k] = dry ? (float)n[k] / dry : 0;
        float low[9]; int m = 0; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) { float h = height(lon_of(x + a * 2.5), lat_of(z + b * 2.5)); int q = m++; while (q && low[q - 1] > h) { low[q] = low[q - 1]; q--; } low[q] = h; } // the maps see roofs and treetops: the lower dots are the ground
        high[j][i] = fmaxf(low[1] - 3 * kind[j][i][0], 0);
    }
    static int todo[ZW * ZH]; int n = 0; todo[n++] = 0; sea[0][0] = 1; // water that touches the sea; ponds are left out
    while (n) { int q = todo[--n], x = q % ZW, z = q / ZW; for (int k = 0; k < 4; k++) { int u = x + (k == 0) - (k == 1), v = z + (k == 2) - (k == 3); if (u >= 0 && v >= 0 && u < ZW && v < ZH && !sea[v][u] && land[v][u] < .5f) { sea[v][u] = 1; todo[n++] = v * ZW + u; } } }
    int count = 0, x0 = ZW, x1 = 0, z0 = ZH, z1 = 0; for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) { if (!sea[j][i]) { land[j][i] = fmaxf(land[j][i], .51f); count++; if (i < x0) x0 = i; if (i > x1) x1 = i; if (j < z0) z0 = j; if (j > z1) z1 = j; } else land[j][i] = fminf(land[j][i], .49f); }
    for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) { // distance to the coast, to a part of a sample
        float best = 1e9f, f = land[j][i] - .5f; const int R = 38; for (int b = -R; b <= R; b++) for (int a = -R; a <= R; a++) { int u = i + a, v = j + b; if (u < 0 || v < 0 || u >= ZW || v >= ZH || sea[v][u] == sea[j][i]) continue; float g = land[v][u] - .5f, d = sqrtf((float)(a * a + b * b)), t = fabsf(f) / (fabsf(f) + fabsf(g)); best = fminf(best, d <= 1.5f ? d * t : d - .5f); }
        dist[j][i] = (sea[j][i] ? -1 : 1) * fminf(best * ZCELL, ZFAR); }
    blur(dist, 1); blur(high, 3); for (int k = 0; k < 4; k++) { static float a[ZH][ZW]; for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) a[j][i] = kind[j][i][k]; blur(a, 1); for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) kind[j][i][k] = a[j][i]; }
    float top = 0; for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) out.coast[j][i] = (int8_t)lrintf(copysignf(sqrtf(fabsf(dist[j][i]) / ZFAR), dist[j][i]) * 127);
    for (int j = 0; j < ZH / ZC; j++) for (int i = 0; i < ZW / ZC; i++) { top = fmaxf(top, high[j * ZC][i * ZC]); out.high[j][i] = (uint8_t)lrintf(fminf(high[j * ZC][i * ZC] * 2, 255)); for (int k = 0; k < 4; k++) out.cover[j][i][k] = (uint8_t)lrintf(255 * kind[j * ZC][i * ZC][k]); }
    FILE *f = fopen(argv[2], "wb"); if (!f || fwrite(&out, sizeof out, 1, f) != 1 || fclose(f)) die("cannot write", argv[2]);
    printf("%zu bytes, land %.2f km2 here, x %d..%d z %d..%d m, top %.0f m\n", sizeof out, count * 16e-6, (x0 - ZW / 2) * ZCELL, (x1 - ZW / 2) * ZCELL, (z0 - ZH / 2) * ZCELL, (z1 - ZH / 2) * ZCELL, top);
}

// Which way a ship sails: a search over the seas, with the canals opened by hand. Only for looking at, so nothing here is saved.
#include "game.h"
#include "countries.h"
#include "noise.h"
#include <string.h>
#define RAD .0174532925f
#define GW 360 // one degree a cell
#define GH 180
#define CELLS (GW * GH)
#define POOL 160000
enum { SHUT, COAST, OPEN }; // coast: ships go there only if they must
static uint8_t sea[GH][GW]; static int port[COUNTRIES], begun, used, last = -1; // last: whose search is still there
 static float pool[POOL][3];
static struct { int at, n; } way[COUNTRIES][COUNTRIES]; // n 0: not looked for yet, -1: there is none
static float far_[CELLS]; static int from_[CELLS], heap[CELLS * 4], heaps; static float key[CELLS * 4];

static float mid[CELLS][3], across[GH]; // across: how wide a cell is there
static void find_middle(int c, float o[3]) { const float la = (c / GW + .5f - 90) * RAD, lo = (c % GW + .5f - 180) * RAD; o[0] = cosf(la) * sinf(lo); o[1] = sinf(la); o[2] = cosf(la) * cosf(lo); }
static void middle(int c, float o[3]) { memcpy(o, mid[c], sizeof mid[c]); }
static int cell(const float d[3]) { const int y = (int)clampf(floorf(asinf(clampf(d[1], -1, 1)) / RAD + 90), 0, GH - 1), x = (int)clampf(floorf(atan2f(d[0], d[2]) / RAD + 180), 0, GW - 1); return y * GW + x; }
static void unit(float a[3]) { const float l = 1 / (sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) + 1e-20f); for (int k = 0; k < 3; k++) a[k] *= l; }
static float gap(const float a[3], const float b[3]) { const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
static void push(int c, float k) { if (heaps >= CELLS * 4) return; int i = heaps++; while (i && key[(i - 1) / 2] > k) { heap[i] = heap[(i - 1) / 2]; key[i] = key[(i - 1) / 2]; i = (i - 1) / 2; } heap[i] = c; key[i] = k; }
static int pop(float *k) { const int c = heap[0]; *k = key[0]; const int l = heap[--heaps]; const float q = key[heaps]; int i = 0; for (;;) { int j = 2 * i + 1; if (j >= heaps) break; if (j + 1 < heaps && key[j + 1] < key[j]) j++; if (key[j] >= q) break; heap[i] = heap[j]; key[i] = key[j]; i = j; } heap[i] = l; key[i] = q; return c; }
static void search(int start) { // how far every sea is from here
    for (int i = 0; i < CELLS; i++) far_[i] = 1e9f, from_[i] = -1; heaps = 0; far_[start] = 0; push(start, 0);
    while (heaps) { float k; const int c = pop(&k), y = c / GW, x = c % GW; if (k > far_[c]) continue; const float wide = across[y];
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { const int b = y + dy, a = (x + dx + GW) % GW; if ((!dx && !dy) || b < 14 || b > 164 || !sea[b][a]) continue; if (dx && dy && !sea[y][a] && !sea[b][x]) continue; // not between two corners of land
            const float d = k + sqrtf(dy * dy + dx * dx * wide * wide) * (sea[b][a] == COAST ? 1.8f : 1); if (d < far_[b * GW + a]) far_[b * GW + a] = d, from_[b * GW + a] = c, push(b * GW + a, d); } }
}
void routes_ready(void) {
    if (begun) return; for (int c = 0; c < CELLS; c++) find_middle(c, mid[c]); for (int y = 0; y < GH; y++) across[y] = cosf((y + .5f - 90) * RAD);
    static const int8_t CUT[][3] = {{32, 29, 31}, {33, 27, 29}}; begun = 1; Ground g; float d[3]; // Suez
    static const int16_t DUG[][2] = {{-80, 8}, {-80, 9}, {-79, 8}, {-80, 10}, {-6, 35}, {-5, 35}, {-6, 36}, {26, 40}, {27, 40}, {28, 40}, {29, 41}, {25, 40}, {29, 40}, {56, 26}, {55, 26}, {56, 25}, {43, 12}, {43, 13}, {42, 13}, {44, 12}, {103, 1}, {102, 1}, {101, 2}, {100, 3}, {104, 1}, {10, 57}, {11, 56}, {12, 55}, {12, 56}, {10, 58}, {13, 55}, {1, 50}, {2, 51}, {0, 50}}; // Panama, Gibraltar, Bosporus, Hormuz, Bab-el-Mandeb, Malacca, the way into the Baltic, the Channel. The corner of the cell, west and south
    static uint8_t wet[GH][GW]; for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) { int n = 0; for (int i = 0; i < 16; i++) { const float la = (y + (i / 4 + .5f) / 4 - 90) * RAD, lo = (x + (i % 4 + .5f) / 4 - 180) * RAD; d[0] = cosf(la) * sinf(lo); d[1] = sinf(la); d[2] = cosf(la) * cosf(lo); n += !globe_ground(d, &g); } wet[y][x] = (uint8_t)n; }
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) { int land = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (y + dy >= 0 && y + dy < GH) land |= wet[y + dy][(x + dx + GW) % GW] < 12; sea[y][x] = wet[y][x] < 9 ? SHUT : land ? COAST : OPEN; }
    for (int i = 0; i < 2; i++) for (int la = CUT[i][1]; la <= CUT[i][2]; la++) sea[la + 90][CUT[i][0] + 180] = COAST; for (unsigned i = 0; i < sizeof DUG / sizeof *DUG; i++) sea[DUG[i][1] + 90][DUG[i][0] + 180] = COAST;
    search(90 * GW + 30); for (int i = 0; i < COUNTRIES; i++) { float at[3], best = .16f, q[3]; const float la = (i ? COUNTRY[i].lat : -6.05f) * RAD, lo = (i ? COUNTRY[i].lon : 42.05f) * RAD; at[0] = cosf(la) * sinf(lo); at[1] = sinf(la); at[2] = cosf(la) * cosf(lo); port[i] = -1; for (int c = 0; c < CELLS; c++) if (far_[c] < 1e8f) { middle(c, q); const float r = gap(at, q); if (r < best) best = r, port[i] = c; } } // from the middle of the Pacific: a lake has no way there
}
static int clear(const float a[3], const float b[3], int least) { const int n = 2 + (int)(gap(a, b) / (.35f * RAD)); for (int i = 1; i < n; i++) { float q[3]; for (int k = 0; k < 3; k++) q[k] = a[k] + (b[k] - a[k]) * (float)i / (float)n; unit(q); const int c = cell(q); if (sea[c / GW][c % GW] < least) return 0; } return 1; }
static void walk(int a, int b) { // from the search: the cells, then straight lines over open sea, then soft corners
    static float p[2000][3], q[2000][3]; static int least[2000]; int n = 0; if (port[b] < 0 || far_[port[b]] > 1e8f || port[a] == port[b]) { way[a][b].n = way[b][a].n = -1; return; }
    for (int c = port[b]; c >= 0 && n < 2000; c = from_[c]) middle(c, p[n]), least[n++] = sea[c / GW][c % GW];
    int m = 0, i = 0; memcpy(q[m++], p[0], sizeof *p); while (i < n - 1) { int to = i + 1, low = OPEN; for (int j = i + 1; j < n && j < i + 90; j++) { if (least[j] < low) low = least[j]; if (gap(p[i], p[j]) > 1.2f) break; if (clear(p[i], p[j], low)) to = j; else if (j > to + 8) break; } i = to; memcpy(q[m++], p[i], sizeof *p); }
    n = 0; for (int k = 0; k + 1 < m; k++) { const int s = 1 + (int)(gap(q[k], q[k + 1]) / RAD); for (int j = 0; j < s && n < 1999; j++, n++) { for (int c = 0; c < 3; c++) p[n][c] = q[k][c] + (q[k + 1][c] - q[k][c]) * (float)j / (float)s; unit(p[n]); } } memcpy(p[n++], q[m - 1], sizeof *p);
    for (int pass = 0; pass < 14; pass++) for (int k = 1; k + 1 < n; k++) { float o[3]; for (int c = 0; c < 3; c++) o[c] = p[k - 1][c] + 2 * p[k][c] + p[k + 1][c]; unit(o); const int c = cell(o), was = cell(p[k]); if (sea[c / GW][c % GW] >= sea[was / GW][was % GW]) memcpy(p[k], o, sizeof o); }
    if (n < 2 || used + n > POOL) { way[a][b].n = way[b][a].n = -1; return; } way[a][b].at = way[b][a].at = used; way[b][a].n = n; way[a][b].n = n; for (int k = 0; k < n; k++) memcpy(pool[used + k], p[a < b ? n - 1 - k : k], sizeof *p); used += n; // kept from the lower number to the higher
}
const float (*route(int a, int b, int *n, int *budget))[3] { // the way from the lower of the two to the higher, about a degree between points. budget: how many small pieces of work this picture may still do
    *n = 0; if (a == b || a < 0 || b < 0 || a >= COUNTRIES || b >= COUNTRIES) return 0; routes_ready();
    if (!way[a][b].n) { if (*budget < 1) return 0; --*budget; if (port[a] < 0) way[a][b].n = way[b][a].n = -1; else { if (last != a) search(port[a]), last = a; walk(a, b); } } // in one go: two who ask by turns would otherwise undo each other's search for ever
    *n = way[a][b].n > 0 ? way[a][b].n : 0; return (const float (*)[3])(pool + way[a][b].at);
}

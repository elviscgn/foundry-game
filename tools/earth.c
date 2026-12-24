// Makes assets/earth.bin: the real Earth, cut into our 48 countries and 150 provinces and smoothed into chunky pieces.
// sips -s format bmp earth-terrain.jpg --out build/terrain.bmp
// clang -O2 -std=gnu11 -Isrc -o build/earth tools/earth.c -lz && ./build/earth earth.json settlements.json etopo1-30min.bin build/terrain.bmp FOLDER assets/earth.bin
// FOLDER holds cover_S06.tif and cover_S09.tif, the maps the 3D island is made from: home has the same coast here and there.
#include <math.h>
#include <stdbool.h>
#include "countries.h"
#include "earth.h"
#include "geo.h"
#include "json.h"

#define W 14400 // the picture everything is cut from: 0.025 degrees, 2.8 km
#define H 7200
#define KM 6371.0
#define PI 3.14159265358979323846
#define ICE 2000 // Antarctica in that picture
#define GROW 5.0 // home is drawn this much bigger, and further from the coast, or you could never find it
#define HOME_LON 42.3
#define HOME_LAT -6.0
typedef struct { double x, y, z; } V3;
static double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return (V3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 mix3(V3 a, V3 b, double t) { return (V3){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
static V3 unit(V3 a) { const double l = 1 / sqrt(dot(a, a)); return (V3){a.x * l, a.y * l, a.z * l}; }
static double apart(V3 a, V3 b) { const V3 d = {a.x - b.x, a.y - b.y, a.z - b.z}; return sqrt(dot(d, d)); }
static V3 dir(double lon, double lat) { lon *= PI / 180; lat *= PI / 180; return (V3){cos(lat) * sin(lon), sin(lat), cos(lat) * cos(lon)}; }
static double lon_of(V3 p) { return atan2(p.x, p.z) * 180 / PI; }
static double lat_of(V3 p) { return asin(p.y < -1 ? -1 : p.y > 1 ? 1 : p.y) * 180 / PI; }
static double clamp(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static void *need(size_t n, size_t size) { void *p = calloc(n, size); if (!p) stop("no memory", "earth"); return p; }

// ---- the provinces as StateCraft had them ----
typedef struct { char name[64]; int country, group; double km2, people; V3 mid; } Old;
static Old old[ICE + 1]; static int nold;
// Fourteen countries were part of a bigger one there.
static const struct { const char *to, *from, *names; } SPLIT[] = {
    {"Mombasa", "Swahilia", "|Coast|"},
    {"Misr", "Nubia", "|Ad Daqahliyah|Al Buhayrah|Shamal Sina'|Matruh|Al Jizah|Janub Sina'|Al Minya|Al Bahr al Ahmar|Al Wadi at Jadid|Aswan|"},
    {"Punt", "Nubia", "|Bari|Somaliland|Nugaal|Mudug|Galguduud|Hiiraan|Bakool|Shabeellaha Dhexe|Bay|Gedo|Shabeellaha Hoose|Jubbada Dhexe|Jubbada Hoose|Dikhil|"},
    {"Abyssinia", "Nubia", "|Semenawi Keyih Bahri|Debub|Gash Barka|Debubawi Keyih Bahri|Tigray|Afar|Amhara|Benshangul-Gumaz|Gambela Peoples|Somali|Oromiya|Southern Nations, Nationalities and Peoples|"},
    {"Guinea", "Sahelia", "|Atakora|Alibori|Borgou|Zou|Sokoto|Katsina|Yobe|Zamfara|Jigawa|Borno|Kebbi|Kano|Bauchi|Gombe|Kaduna|Niger|Plateau|Adamawa|Kwara|Nassarawa|Oyo|Taraba|Benue|Kogi|Ogun|Ondo|Edo|Delta|Cross River|Bayelsa|Rivers|Gaoual|Siguiri|Mali|Faranah|Kouroussa|Boffa|Kankan|Kissidougou|Beyla|Extrême-Nord|Nord, Cameroon|Adamaoua|Nord-Ouest|Sud-Ouest|Centre|Est|Littoral|Sud|Upper West|Northern, Ghana|Brong Ahafo|Volta|Ashanti|Eastern, Ghana|Western, Ghana|Central, Ghana|Savanes|Denguélé|Zanzan|Worodougou|Vallée du Bandama|Dix-Huit Montagnes|N'zi-Comoé|Haut-Sassandra|Agnéby|Sud-Bandama|Lagunes|Bas-Sassandra|Kara|Plateaux, Togo|Northern, Sierra Leone|Eastern, Sierra Leone|Southern, Sierra Leone|Gbapolu|Grand Bassa|Grand Kru|Grand Gedeh|"},
    {"Oman", "Arabia", "|Al Dhahira|Ash Sharqiyah North|Ad Dakhliyah|Ash Sharqiyah South|Al Wusta|Dhofar|"},
    {"Indus", "Hindustan", "|Northern Areas|K.P.|F.A.T.A.|Punjab, Pakistan|Baluchistan|Sind|"},
    {"Lanka", "Hindustan", "|Anurādhapura|Puttalama|Mŏnarāgala|"},
    {"Goryeo", "Eastasia", "|Hamgyŏng-bukto|Chagang-do|Hamgyŏng-namdo|P'yŏngan-namdo|Hwanghae-bukto|Gangwon|North Gyeongsang|South Chungcheong|South Jeolla|"},
    {"Nippon", "Eastasia", "|Hokkaidō|Iwate|Nagano|Fukushima|Gifu|Shizuoka|Hyōgo|Hiroshima|Mie|Kōchi|Fukuoka|Miyazaki|"},
    {"Malacca", "Nusantara", "|Sabah|Perak|Pahang|Sarawak|Johor|"},
    {"Luzonia", "Nusantara", "|Ilocos Sur|Nueva Vizcaya|Nueva Ecija|Laguna|Camarines Sur|Samar|Negros Occidental|Agusan del Sur|Bukidnon|Zamboanga del Norte|Davao Oriental|Sarangani|"},
    {"Etruria", "Danubria", "|Bozen|Sondrio|Venezia|Alessandria|Parma|Perugia|Grosseto|Foggia|Roma|Potenza|Cagliari|Cosenza|Agrigento|"},
    {"Cariba", "Meso-Cariba", "|Matanzas|Villa Clara|Camagüey|Holguín|Ouest|Duarte|Puerto Rico|"},
};
static int country(const char *name) { for (int c = 0; c < COUNTRIES; c++) if (!strcmp(COUNTRY[c].name, name)) return c; stop("no such country", name); return 0; }
static int belongs(const char *was, const char *name) {
    char q[80]; snprintf(q, sizeof q, "|%s|", name); for (size_t i = 0; i < sizeof SPLIT / sizeof *SPLIT; i++) if (!strcmp(SPLIT[i].from, was) && strstr(SPLIT[i].names, q)) return country(SPLIT[i].to);
    return country(was);
}

// ---- the picture: which province every spot belongs to ----
static uint16_t (*map)[W]; static double cell_km2[H]; // row 0 is the south pole, column 0 is 180 west
static int by_x(const void *a, const void *b) { const double d = *(const double *)a - *(const double *)b; return d < 0 ? -1 : d > 0; }
#define AT(x, y) map[y][((x) % W + W) % W]
static void paint(const Json *rings, uint16_t id) { // one piece with its holes
    static double cut[20000]; int y0 = H, y1 = -1;
    for (const Json *r = rings->kid; r; r = r->next) for (const Json *v = r->kid; v; v = v->next) { const double y = (v->kid->next->n / 1e6 + 90) / 180 * H - .5; if (y < y0) y0 = (int)floor(y); if (y > y1) y1 = (int)ceil(y); }
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < H; y++) { int n = 0;
        for (const Json *r = rings->kid; r; r = r->next) { const Json *a = r->kid; if (!a) continue; const Json *first = a;
            for (; a; a = a->next) { const Json *b = a->next ? a->next : first; const double ax = (a->kid->n / 1e6 + 180) / 360 * W - .5, ay = (a->kid->next->n / 1e6 + 90) / 180 * H - .5, bx = (b->kid->n / 1e6 + 180) / 360 * W - .5, by = (b->kid->next->n / 1e6 + 90) / 180 * H - .5;
                if ((ay > y) != (by > y)) { if (n == 20000) stop("too many corners in one row", "a province"); cut[n++] = ax + (bx - ax) * (y - ay) / (by - ay); } } }
        qsort(cut, (size_t)n, sizeof *cut, by_x); for (int i = 0; i + 1 < n; i += 2) for (int x = (int)ceil(cut[i]); x <= (int)floor(cut[i + 1]); x++) AT(x, y) = id; }
}
// The map has no lakes, so the ones big enough to see are drawn by hand: longitude, latitude, tenths of a degree, 999 ends a lake.
static const short LAKES[] = {
    -920,467, -908,470, -900,467, -889,471, -879,475, -884,469, -874,465, -862,465, -850,468, -846,465, -848,471, -850,477, -863,487, -875,489, -884,486, -892,484, -900,478, -912,472, 999,
    -876,417, -868,417, -863,424, -864,431, -865,437, -862,447, -855,450, -849,455, -851,460, -862,460, -870,457, -876,450, -880,445, -875,446, -877,437, -879,430, -878,422, 999,
    -844,458, -838,461, -825,462, -810,460, -799,450, -800,445, -809,447, -814,453, -816,452, -813,446, -817,435, -824,430, -826,439, -834,440, -839,437, -833,443, -833,451, 999,
    -834,417, -825,414, -817,415, -801,421, -789,428, -798,429, -810,427, -819,423, -831,421, 999,
    -798,433, -790,432, -770,433, -762,435, -763,441, -773,440, -785,439, -794,437, 999,
    317,-9, 320,1, 330,4, 340,2, 344,-3, 340,-10, 338,-18, 332,-23, 326,-24, 319,-25, 317,-18, 999,
    291,-34, 295,-34, 297,-48, 300,-57, 305,-69, 309,-77, 312,-86, 309,-88, 304,-83, 300,-74, 294,-65, 292,-57, 290,-45, 999,
    340,-96, 344,-101, 348,-111, 349,-121, 349,-131, 352,-142, 347,-141, 343,-130, 341,-120, 340,-109, 338,-99, 999,
    1037,515, 1050,515, 1064,520, 1081,528, 1093,537, 1098,546, 1100,556, 1092,558, 1086,547, 1074,538, 1059,528, 1047,520, 999,
    -1243,651, -1230,650, -1211,653, -1194,656, -1177,663, -1181,669, -1195,667, -1210,667, -1235,664, -1252,664, -1235,658, 999,
    -1170,610, -1152,608, -1130,611, -1112,621, -1096,626, -1114,629, -1135,623, -1154,625, -1163,618, 999,
    -968,504, -962,512, -969,523, -974,535, -987,539, -993,532, -985,522, -974,512, 999,
    311,599, 325,601, 330,608, 321,614, 309,617, 299,611, 304,604, 999,
    348,609, 363,610, 361,618, 352,626, 344,622, 345,615, 999};
static void lakes(void) {
    for (const short *a = LAKES, *end = LAKES + sizeof LAKES / sizeof *LAKES; a < end;) { int n = 0; while (a[n * 2] != 999) n++;
        for (int y = 0; y < H; y++) { const double lat = (-90 + (y + .5) * 180 / H) * 10; double cut[40]; int m = 0; for (int i = 0; i < n; i++) { const short *p = a + i * 2, *q = a + (i + 1) % n * 2; if ((p[1] > lat) != (q[1] > lat)) cut[m++] = p[0] + (q[0] - p[0]) * (lat - p[1]) / (q[1] - p[1]); }
            qsort(cut, (size_t)m, sizeof *cut, by_x); for (int i = 0; i + 1 < m; i += 2) for (int x = (int)ceil((cut[i] / 10 + 180) / 360 * W - .5); x <= (int)floor((cut[i + 1] / 10 + 180) / 360 * W - .5); x++) AT(x, y) = 0; }
        a += n * 2 + 1; }
}
static Tiff cover[2]; static bool is_home(double lon, double lat) { // on the main island or on Pemba, by satellite
    if (!((lon > 39.17 && lon < 39.60 && lat > -6.50 && lat < -5.70) || (lon > 39.55 && lon < 39.90 && lat > -5.52 && lat < -4.85))) return false;
    int land = 0; for (int k = 0; k < 25; k++) { const double a = lon + (k % 5 - 2) * .001, b = lat + (k / 5 - 2) * .001; const int s = b <= -6; const float v = tiff_at(&cover[s], (int)((a - 39) * 12000), (int)(((s ? -6 : -3) - b) * 12000)); land += v != 80 && v != 0; } return land > 12;
}
static uint32_t *stack; static int *part; // part: which connected piece every spot is in
static int alike(int a, int b, int how) { return how == 0 ? !a && !b : how == 1 ? a && b : how == 2 ? a && b && a != ICE && b != ICE && old[a].country == old[b].country : a && b && a != ICE && b != ICE && old[a].group == old[b].group; } // both sea, both land, the same country, the same province
static size_t flood(size_t from, int mark, int how) { // returns how many spots; they are left on the stack
    size_t n = 0, done = 0; stack[n++] = (uint32_t)from; part[from] = mark;
    while (done < n) { const uint32_t q = stack[done++]; const int x = (int)(q % W), y = (int)(q / W);
        for (int k = 0; k < 4; k++) { const int a = (x + (k == 0) - (k == 1) + W) % W, b = y + (k == 2) - (k == 3); if (b < 0 || b >= H) continue; const size_t t = (size_t)b * W + (size_t)a; if (!part[t] && alike(map[y][x], map[b][a], how)) { part[t] = mark; stack[n++] = (uint32_t)t; } } }
    return n;
}
static void give(size_t m, int how) { // the m spots on the stack go to the neighbour they share the longest border with. how: 0 any land, 2 another country, 3 another province of the same country
    static int with[ICE + 1]; memset(with, 0, sizeof with); const int me = map[stack[0] / W][stack[0] % W]; int best = 0;
    for (size_t k = 0; k < m; k++) { const int x = (int)(stack[k] % W), y = (int)(stack[k] / W); for (int d = 0; d < 4; d++) { const int b = y + (d == 2) - (d == 3); if (b < 0 || b >= H) continue; const int o = AT(x + (d == 0) - (d == 1), b); if (!o || (o == ICE && how) || alike(me, o, how) || (how == 3 && old[o].country != old[me].country)) continue; if (++with[o] > with[best]) best = o; } }
    if (best) for (size_t k = 0; k < m; k++) map[stack[k] / W][stack[k] % W] = (uint16_t)best;
}
static double size_of(size_t m) { double km2 = 0; for (size_t k = 0; k < m; k++) km2 += cell_km2[stack[k] / W]; return km2; }
static int16_t (*etopo)[721]; static double high_at(double lon, double lat) { // metres above the sea
    double x = (lon + 180) * 2, y = (lat + 90) * 2; x = clamp(x, 0, 719.999); y = clamp(y, 0, 359.999); const int i = (int)x, j = (int)y; x -= i; y -= j;
    return (etopo[j][i] * (1 - x) + etopo[j][i + 1] * x) * (1 - y) + (etopo[j + 1][i] * (1 - x) + etopo[j + 1][i + 1] * x) * y;
}

// ---- the lines between the pieces ----
typedef struct { int a, b, n, level, left, right; V3 *p; int *id; int m; } Chain; // raw points p[0..n), a and b: the crossings it runs between, -1 for a closed ring. id: the points it ends up with
static Chain *chain; static int nchain; static V3 *knot; static int nknot; // knots: where three pieces meet
static uint8_t (*lab)[W]; // the final picture: 0 sea, 1 to 150 our provinces, 151 Antarctica
static uint8_t LAB(int x, int y) { return lab[y < 0 ? 0 : y >= H ? H - 1 : y][(x % W + W) % W]; }
static V3 spot(int x, int y) { return dir(-180 + x * 360.0 / W, -90 + y * 180.0 / H); }
static bool east(int x, int y) { return LAB(x, y - 1) != LAB(x, y); }  // a line from corner x, y to x + 1, y
static bool north(int x, int y) { return y < H && LAB(x - 1, y) != LAB(x, y); }
static int turns(int x, int y) { return east(x, y) + east(x - 1, y) + north(x, y) + (y > 0 && north(x, y - 1)); }
static int *knot_at; static uint8_t (*walked)[W]; // 1: the line east of this corner, 2: the one north
static int knot_id(int x, int y) { int *k = &knot_at[(size_t)y * W + (size_t)(x + W) % W]; if (!*k) { knot[nknot] = spot(x, y); *k = ++nknot; } return *k - 1; }
static bool step(int *x, int *y, int d, int *left, int *right) { // d: 0 east, 1 north, 2 west, 3 south
    const int a = (*x + W) % W, b = *y; int cx = a, cy = b, bit = 1;
    if (d == 0) { if (!east(a, b)) return false; *left = LAB(a, b); *right = LAB(a, b - 1); }
    else if (d == 2) { cx = (a + W - 1) % W; if (!east(cx, b)) return false; *left = LAB(cx, b - 1); *right = LAB(cx, b); }
    else if (d == 1) { bit = 2; if (!north(a, b)) return false; *left = LAB(a - 1, b); *right = LAB(a, b); }
    else { bit = 2; cy = b - 1; if (cy < 0 || !north(a, cy)) return false; *left = LAB(a, cy); *right = LAB(a - 1, cy); }
    if (walked[cy][cx] & bit) return false; walked[cy][cx] |= (uint8_t)bit;
    *x = (a + (d == 0) - (d == 2) + W) % W; *y = b + (d == 1) - (d == 3); return true;
}
static void walk(int x, int y, bool ring) {
    static V3 *tmp; if (!tmp) tmp = need(4000000, sizeof *tmp);
    for (int d = 0; d < 4; d++) { int a = x, b = y, l, r; if (!step(&a, &b, d, &l, &r)) continue; Chain c = {.a = ring ? -1 : knot_id(x, y), .b = -1, .left = l, .right = r}; tmp[c.n++] = spot(x, y);
        for (;;) { if (ring && a == (x + W) % W && b == y) break; tmp[c.n++] = spot(a, b); if (!ring && turns(a, b) != 2) { c.b = knot_id(a, b); break; }
            int k = 0; for (; k < 4; k++) if (step(&a, &b, k, &l, &r)) break; if (k == 4) stop("a line that ends nowhere", "borders"); if (l != c.left || r != c.right) stop("a line changed sides", "borders"); }
        c.p = need((size_t)c.n, sizeof *c.p); memcpy(c.p, tmp, (size_t)c.n * sizeof *c.p); chain[nchain++] = c; if (ring) return; }
}

// ---- the flat picture the triangles are cut in: every circle on the ball stays a circle, and the one spot that would be infinitely far away lies in the middle of the Pacific ----
typedef struct { int32_t x, y; } P2;
static V3 C0, C1, C2; static P2 *pt; static V3 *pt3; static int npt, nedge0;
#define SCALE 8388608.0
static P2 flat(V3 p) { const double d = 2 * SCALE / (1 + dot(p, C0)); return (P2){(int32_t)lrint(dot(p, C1) * d), (int32_t)lrint(dot(p, C2) * d)}; }
static V3 round_again(double x, double y) { x /= SCALE; y /= SCALE; const double q = 4 / (4 + x * x + y * y), c = 2 * q - 1; return unit((V3){C1.x * x * q + C2.x * y * q + C0.x * c, C1.y * x * q + C2.y * y * q + C0.y * c, C1.z * x * q + C2.z * y * q + C0.z * c}); }
static int side(P2 a, P2 b, P2 c) { const int64_t d = ((int64_t)b.x - a.x) * ((int64_t)c.y - a.y) - ((int64_t)b.y - a.y) * ((int64_t)c.x - a.x); return (d > 0) - (d < 0); }

static int new_point(V3 p) { pt3[npt] = p; pt[npt] = flat(p); return npt++; }
static double off_line(V3 p, V3 a, V3 b) { const V3 ab = {b.x - a.x, b.y - a.y, b.z - a.z}, ap = {p.x - a.x, p.y - a.y, p.z - a.z}; const double l = dot(ab, ab), t = l > 0 ? clamp(dot(ap, ab) / l, 0, 1) : 0; return apart(p, mix3(a, b, t)); }
static void thin(const V3 *p, int a, int b, double most, uint8_t *keep) { // leaves out points that lie on the line anyway
    int far = -1; double worst = most; for (int i = a + 1; i < b; i++) { const double d = off_line(p[i], p[a], p[b]); if (d > worst) { worst = d; far = i; } }
    if (far < 0) { if (apart(p[a], p[b]) * KM > 420 && b > a + 1) { keep[(a + b) / 2] = 1; thin(p, a, (a + b) / 2, most, keep); thin(p, (a + b) / 2, b, most, keep); } return; }
    keep[far] = 1; thin(p, a, far, most, keep); thin(p, far, b, most, keep);
}
static const double SOFT[] = {1, 9, 5, 2.5, 1.2, 0}, NEAR[] = {1, .95, .7, .5, .4, .3}; // how much a line is smoothed and how far it may be off, km. Where two lines would touch they go down to the next
static void draw(Chain *c) { // from the raw steps to a smooth line
    static V3 *q, *s; static double *at; static uint8_t *keep; if (!q) { q = need(4000000, sizeof *q); s = need(4000000, sizeof *s); at = need(4000001, sizeof *at); keep = need(4000000, 1); }
    const bool ring = c->a < 0; double len = 0; for (int i = 0; i + 1 < c->n + ring; i++) len += apart(c->p[i], c->p[(i + 1) % c->n]) * KM;
    int n = (int)(len / 2.5) + 2; if (n < 8) n = 8; double done = 0; int i = 0, k = 0, last = c->n - 1 + ring; // even steps of about 2.5 km
    for (int j = 0; j < n; j++) { const double want = len * j / (ring ? n : n - 1); for (;;) { const double l = apart(c->p[i], c->p[(i + 1) % c->n]) * KM; if (done + l >= want || i + 1 >= last) { q[j] = mix3(c->p[i], c->p[(i + 1) % c->n], l > 0 ? clamp((want - done) / l, 0, 1) : 0); break; } done += l; i++; } }
    double soft = SOFT[c->level]; if (ring && soft > len / 26) soft = len / 26; const double sig = soft / (len / (ring ? n : n - 1)); const int r = (int)ceil(sig * 2.6);
    for (int j = 0; j < n; j++) { if (sig < .3 || (!ring && (j == 0 || j == n - 1))) { s[j] = unit(q[j]); continue; } V3 t = {0}; double w = 0;
        int far = r; double sg = sig; if (!ring) { const int end = j < n - 1 - j ? j : n - 1 - j; if (far > end) far = end, sg = fmin(sig, fmax(end / 2.6, .3)); } // less and less towards its ends, which stay put
        for (int o = -far; o <= far; o++) { const double g = exp(-.5 * o * o / (sg * sg)); const V3 v = q[((j + o) % n + n) % n]; t.x += v.x * g; t.y += v.y * g; t.z += v.z * g; w += g; } s[j] = unit((V3){t.x / w, t.y / w, t.z / w}); }
    memset(keep, 0, (size_t)n); keep[0] = 1; const double most = NEAR[c->level] / KM * (ring && len < 400 ? .6 : 1);
    if (ring) { const int h = n / 2; keep[h] = 1; thin(s, 0, h, most, keep); s[n] = s[0]; thin(s, h, n, most, keep); } else { keep[n - 1] = 1; thin(s, 0, n - 1, most, keep); }
    c->m = 0; for (int j = 0; j < n; j++) c->m += keep[j]; free(c->id); c->id = need((size_t)c->m + 1, sizeof *c->id);
    for (int j = 0; j < n; j++) if (keep[j]) c->id[k++] = !ring && j == 0 ? c->a : !ring && j == n - 1 ? c->b : new_point(s[j]);
    if (ring) c->id[c->m] = c->id[0]; else c->m--; // m: how many pieces of line
}
typedef struct { int a, b, chain; int32_t x0, x1, y0, y1; } Line; static Line *line; static int nline;
static int by_left(const void *a, const void *b) { const int32_t p = ((const Line *)a)->x0, q = ((const Line *)b)->x0; return (p > q) - (p < q); }
static bool clash(const Line *s, const Line *t) {
    const P2 a = pt[s->a], b = pt[s->b], c = pt[t->a], d = pt[t->b];
    if (s->a == t->a || s->a == t->b || s->b == t->a || s->b == t->b) { if ((s->a == t->a && s->b == t->b) || (s->a == t->b && s->b == t->a)) return true;
        const int m = s->a == t->a || s->a == t->b ? s->a : s->b, p = m == s->a ? s->b : s->a, q = m == t->a ? t->b : t->a; if (side(pt[m], pt[p], pt[q])) return false;
        return ((int64_t)pt[p].x - pt[m].x) * ((int64_t)pt[q].x - pt[m].x) + ((int64_t)pt[p].y - pt[m].y) * ((int64_t)pt[q].y - pt[m].y) > 0; }
    return side(a, b, c) * side(a, b, d) <= 0 && side(c, d, a) * side(c, d, b) <= 0;
}
static int untangle(void) { // returns how many lines touch another one, and makes those rougher
    nline = 0; for (int i = 0; i < nchain; i++) for (int k = 0; k < chain[i].m; k++) { const int a = chain[i].id[k], b = chain[i].id[k + 1]; const P2 p = pt[a], q = pt[b]; line[nline++] = (Line){a, b, i, p.x < q.x ? p.x : q.x, p.x < q.x ? q.x : p.x, p.y < q.y ? p.y : q.y, p.y < q.y ? q.y : p.y}; }
    qsort(line, (size_t)nline, sizeof *line, by_left); static int *live; if (!live) live = need(400000, sizeof *live); int n = 0, bad = 0; uint8_t *hit = need((size_t)nchain, 1);
    for (int i = 0; i < nline; i++) { int k = 0; for (int j = 0; j < n; j++) { const Line *o = &line[live[j]]; if (o->x1 < line[i].x0) continue; live[k++] = live[j]; if (o->y0 <= line[i].y1 && o->y1 >= line[i].y0 && clash(o, &line[i])) hit[o->chain] = hit[line[i].chain] = 1; } n = k; live[n++] = i; }
    for (int i = 0; i < nchain; i++) if (hit[i]) { bad++; if (chain[i].level < 5) chain[i].level++; } free(hit); return bad;
}

// ---- triangles ----
typedef struct { int v[3], n[3]; uint8_t wall; } Tri; static Tri *tri; static int ntri; // n[i]: the triangle across from corner i, wall: bit i when a border runs there
static bool in_circle(P2 a, P2 b, P2 c, P2 d) {
    const int64_t ax = (int64_t)a.x - d.x, ay = (int64_t)a.y - d.y, bx = (int64_t)b.x - d.x, by = (int64_t)b.y - d.y, cx = (int64_t)c.x - d.x, cy = (int64_t)c.y - d.y;
    return (__int128)(ax * ax + ay * ay) * (bx * cy - by * cx) + (__int128)(bx * bx + by * by) * (cx * ay - cy * ax) + (__int128)(cx * cx + cy * cy) * (ax * by - ay * bx) > 0;
}
static int corner(const Tri *t, int v) { return t->v[0] == v ? 0 : t->v[1] == v ? 1 : 2; }
static int across(const Tri *t, int n) { return t->n[0] == n ? 0 : t->n[1] == n ? 1 : 2; }
static void point_to(int t, int was, int now) { if (t >= 0) tri[t].n[across(&tri[t], was)] = now; }
static void flip(int t, int i) { // swaps the line across from corner i with the other one of the two triangles
    const int u = tri[t].n[i]; const int j = across(&tri[u], t); Tri *p = &tri[t], *q = &tri[u]; const int a = p->v[i], b = p->v[(i + 1) % 3], c = p->v[(i + 2) % 3], d = q->v[j];
    const int ab = p->n[(i + 2) % 3], ca = p->n[(i + 1) % 3], bd = q->n[(j + 1) % 3], dc = q->n[(j + 2) % 3]; const uint8_t wab = p->wall >> ((i + 2) % 3) & 1, wca = p->wall >> ((i + 1) % 3) & 1, wbd = q->wall >> ((j + 1) % 3) & 1, wdc = q->wall >> ((j + 2) % 3) & 1;
    *p = (Tri){{a, b, d}, {bd, u, ab}, (uint8_t)(wbd | wab << 2)}; *q = (Tri){{a, d, c}, {dc, ca, t}, (uint8_t)(wdc | wca << 1)}; point_to(bd, u, t); point_to(ca, t, u);
}
static void settle(int t, int v) { // v is the new corner of t: flip until every triangle around it is a good one
    static int todo[100000]; int n = 0; todo[n++] = t;
    while (n) { const int c = todo[--n], i = corner(&tri[c], v), u = tri[c].n[i]; if (u < 0 || tri[c].wall >> i & 1) continue; const int d = tri[u].v[across(&tri[u], c)];
        if (in_circle(pt[tri[c].v[0]], pt[tri[c].v[1]], pt[tri[c].v[2]], pt[d])) { flip(c, i); if (n + 2 >= 100000) stop("too many flips", "triangles"); todo[n++] = c; todo[n++] = u; } }
}
static int near_tri;
static void insert(int v) {
    int t = near_tri; for (int guard = 0;; guard++) { if (guard > 2000000) stop("lost", "triangles"); int i = 0; for (; i < 3; i++) if (side(pt[tri[t].v[(i + 1) % 3]], pt[tri[t].v[(i + 2) % 3]], pt[v]) < 0) break; if (i == 3) break; t = tri[t].n[i]; if (t < 0) stop("outside", "triangles"); }
    int on = -1; for (int i = 0; i < 3; i++) { if (pt[tri[t].v[i]].x == pt[v].x && pt[tri[t].v[i]].y == pt[v].y) stop("two points in one spot", "triangles"); if (!side(pt[tri[t].v[(i + 1) % 3]], pt[tri[t].v[(i + 2) % 3]], pt[v])) on = i; }
    const Tri o = tri[t];
    if (on < 0) { const int a = ntri++, b = ntri++; tri[t] = (Tri){{o.v[0], o.v[1], v}, {a, b, o.n[2]}, 0}; tri[a] = (Tri){{o.v[1], o.v[2], v}, {b, t, o.n[0]}, 0}; tri[b] = (Tri){{o.v[2], o.v[0], v}, {t, a, o.n[1]}, 0}; point_to(o.n[0], t, a); point_to(o.n[1], t, b); settle(t, v); settle(a, v); settle(b, v); }
    else { const int u = o.n[on], a = ntri++, b = ntri++, p = o.v[on], q = o.v[(on + 1) % 3], r = o.v[(on + 2) % 3]; const Tri s = tri[u]; const int j = across(&s, t), d = s.v[j];
        const int pq = o.n[(on + 2) % 3], rp = o.n[(on + 1) % 3], dr = s.n[(j + 2) % 3], qd = s.n[(j + 1) % 3]; // t: p q v, a: p v r, u: d v q, b: d r v
        tri[t] = (Tri){{p, q, v}, {u, a, pq}, 0}; tri[a] = (Tri){{p, v, r}, {b, rp, t}, 0}; tri[u] = (Tri){{d, v, q}, {t, qd, b}, 0}; tri[b] = (Tri){{d, r, v}, {a, u, dr}, 0}; point_to(rp, t, a); point_to(dr, u, b); point_to(pq, t, t); point_to(qd, u, u); settle(t, v); settle(a, v); settle(u, v); settle(b, v); }
    near_tri = t;
}
static int *of; // one triangle of every point
static bool find(int a, int b, int *t, int *i) { // the triangle that has the line from a to b on its left, and the corner across from it
    int c = of[a]; const int from = c; do { const int k = corner(&tri[c], a); if (tri[c].v[(k + 1) % 3] == b) { *t = c; *i = (k + 2) % 3; return true; } c = tri[c].n[(k + 1) % 3]; } while (c != from && c >= 0); return false;
}
static void turn(int t, int i) { const int u = tri[t].n[i]; flip(t, i); for (int k = 0; k < 3; k++) of[tri[t].v[k]] = t, of[tri[u].v[k]] = u; }
static void wall(int a, int b) { // makes the line from a to b part of the triangles: whatever crosses it is flipped until nothing does (Sloan 1993)
    static int way[200000][2]; int n = 0, at = 0, t, i;
    if (!find(a, b, &t, &i)) {
        int c = of[a]; const int from = c; int k, p, q; do { k = corner(&tri[c], a); p = tri[c].v[(k + 1) % 3]; q = tri[c].v[(k + 2) % 3]; const int s = side(pt[a], pt[b], pt[p]), r = side(pt[a], pt[b], pt[q]); if (s < 0 && r > 0) break; c = tri[c].n[(k + 1) % 3]; if (c == from) stop("a border through a point", "triangles"); } while (1);
        for (;;) { way[n][0] = p; way[n++][1] = q; const int u = tri[c].n[k], d = tri[u].v[across(&tri[u], c)]; if (d == b) break; const int s = side(pt[a], pt[b], pt[d]); if (!s) stop("a border through a point", "triangles"); if (s < 0) { p = d; } else q = d; c = u; k = 0; while (tri[c].v[k] == p || tri[c].v[k] == q) k++; }
        for (; at < n; at++) { if (n > 190000) stop("a border that can't be drawn", "triangles"); const int p = way[at][0], q = way[at][1]; if (!find(p, q, &t, &i)) stop("a lost line", "triangles"); if (tri[t].wall >> i & 1) stop("two borders cross", "triangles");
            const int o = tri[t].v[i], u = tri[t].n[i], d = tri[u].v[across(&tri[u], t)]; if (!(side(pt[o], pt[p], pt[d]) > 0 && side(pt[o], pt[d], pt[q]) > 0)) { way[n][0] = p; way[n++][1] = q; continue; }
            turn(t, i); if (o != a && o != b && d != a && d != b && side(pt[a], pt[b], pt[o]) * side(pt[a], pt[b], pt[d]) < 0) { way[n][0] = o; way[n++][1] = d; } }
        if (!find(a, b, &t, &i)) stop("a border that is not there", "triangles"); }
    tri[t].wall |= (uint8_t)(1 << i); const int u = tri[t].n[i]; tri[u].wall |= (uint8_t)(1 << across(&tri[u], t));
}
static uint64_t curve(P2 p) { uint64_t k = 0; const uint32_t x = (uint32_t)(p.x + (1 << 28)), y = (uint32_t)(p.y + (1 << 28)); for (int i = 28; i >= 0; i--) k = k << 2 | (x >> i & 1) << 1 | (y >> i & 1); return k; } // neighbours in the list are neighbours on the map
static int by_curve(const void *a, const void *b) { const uint64_t p = curve(pt[*(const int *)a]), q = curve(pt[*(const int *)b]); return (p > q) - (p < q); }

// ---- colours ----
static uint8_t *bmp; static int bw, bh, down; static size_t bstride, bstart; // down: the top row comes first
static bool land_colour(double lon, double lat, double c[3]) { // the picture of the land around here, without the water in it
    for (int r = 1; r <= 9; r += 2) { double n = 0; c[0] = c[1] = c[2] = 0; const int x = (int)((lon + 180) / 360 * bw), y = (int)((lat + 90) / 180 * bh);
        for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { const int a = ((x + i) % bw + bw) % bw, b = y + j; if (b < 0 || b >= bh) continue; const uint8_t *q = bmp + bstart + (size_t)(down ? bh - 1 - b : b) * bstride + (size_t)a * 3; if (q[0] > q[2] + 10 && q[0] > q[1] + 2 && q[2] < 205) continue; for (int k = 0; k < 3; k++) c[k] += q[2 - k]; n++; }
        if (n > 2) { for (int k = 0; k < 3; k++) c[k] /= n; return true; } }
    c[0] = 190; c[1] = 205; c[2] = 150; return false;
}

static Earth out;
// What the 150 provinces are called in the game, by the biggest old province in each.
static const char *const CALLED[EARTH_PROVINCES][2] = {
    {"Zanzibar", "Zanzibar"}, {"Coast", "Mombasa Coast"}, {"Gitega", "Lake Victoria"}, {"Rift Valley", "Nairobi"}, {"Pwani", "Dar es Salaam"},
    {"Somaliland", "Somaliland"}, {"Shabeellaha Hoose", "Mogadishu"}, {"Amhara", "Amhara"}, {"Somali", "Ogaden"}, {"Oromiya", "Oromia"}, {"Khartoum", "Khartoum"},
    {"Red Sea", "Port Sudan"}, {"North Kordufan", "Kordofan"}, {"Al Jizah", "Cairo"}, {"Al Wadi at Jadid", "Western Desert"}, {"Al Bahr al Ahmar", "Red Sea"},
    {"Kairouan", "Algiers and Tunis"}, {"Misratah", "Libya"}, {"Tamanghasset", "Sahara"}, {"Chaouia - Ouardigha", "Morocco"}, {"Fatick", "Dakar"},
    {"Chari-Baguirmi", "Lake Chad"}, {"Mou Houn", "Timbuktu"}, {"Lagunes", "Gold Coast"}, {"Bayelsa", "Lagos"}, {"Kano", "Kano"}, {"Boffa", "Conakry"},
    {"Bas-Congo", "Kinshasa"}, {"Orientale", "Orientale"}, {"Katanga", "Katanga"}, {"Bengo", "Luanda"}, {"Cuando Cubango", "Huila"}, {"Gaza", "Beira"},
    {"Mangochi", "Lake Malawi"}, {"Western, Zambia", "Upper Zambezi"}, {"Karas", "Namib"}, {"Central, Botswana", "Okavango"}, {"Eastern Cape", "Eastern Cape"},
    {"Gauteng", "Gauteng"}, {"Northern Cape", "The Cape"}, {"Analamanga", "Antananarivo"}, {"Atsimo-Andrefana", "Toliara"}, {"Ad Dakhliyah", "Muscat"},
    {"Dhofar", "Dhofar"}, {"Ar Riyad", "Riyadh"}, {"Ninawa", "Baghdad"}, {"Ash Sharqiyah", "The Gulf"}, {"Razavi Khorasan", "Khorasan"}, {"Semnan", "Tehran"},
    {"Baghlan", "Kabul"}, {"Erzurum", "Erzurum"}, {"Ankara", "Ankara"}, {"Rif Dimashq", "Levant"}, {"K.P.", "Khyber"}, {"Baluchistan", "Baluchistan"},
    {"Punjab, Pakistan", "Punjab"}, {"Uttar Pradesh", "Ganges"}, {"Haryana", "Delhi"}, {"West Bengal", "Kolkata"}, {"Maharashtra", "Deccan"}, {"Rajasthan", "Rajasthan"},
    {"Dhaka", "Bengal and Assam"}, {"Mŏnarāgala", "Colombo"}, {"Tashkent", "Samarkand"}, {"Qaraghandy", "Kazakh Steppe"}, {"Töv", "Mongolia"}, {"Aqtöbe", "Aral Steppe"},
    {"Moskovskaya", "Moscow"}, {"Irkutsk", "Lake Baikal"}, {"Krasnoyarsk", "Yenisei"}, {"Novosibirsk", "Novosibirsk"}, {"Kamchatka", "Kamchatka"},
    {"Sakha (Yakutia)", "Yakutia"}, {"Guangdong", "Guangdong"}, {"Inner Mongol", "Manchuria"}, {"Xizang", "Tibet"}, {"Sichuan", "Sichuan"}, {"Xinjiang", "Xinjiang"},
    {"Shandong", "Beijing"}, {"Hwanghae-bukto", "Pyongyang"}, {"Gangwon", "Seoul"}, {"Hokkaidō", "Hokkaido"}, {"Hyōgo", "Osaka"}, {"Shizuoka", "Tokyo"},
    {"Ha Noi", "Hanoi"}, {"Shan", "Mandalay"}, {"Phetchaburi", "Bangkok"}, {"Ben Tre", "Saigon"}, {"Sarawak", "Sarawak"}, {"Perak", "Kuala Lumpur"},
    {"Kalimantan Timur", "Borneo"}, {"Jawa Barat", "Java and Sumatra"}, {"Papua", "Papua"}, {"Nueva Ecija", "Luzon"}, {"Bukidnon", "Mindanao"},
    {"Negros Occidental", "Visayas"}, {"Kent", "Britain"}, {"Suðurland", "Iceland"}, {"Offaly", "Ireland"}, {"Toledo, Spain", "Iberia"}, {"Yvelines", "Paris"},
    {"Savoie", "Lyon"}, {"Baden-Württemberg", "Bavaria"}, {"Niedersachsen", "Hamburg"}, {"Silesian", "Warsaw"}, {"Sondrio", "Milan"}, {"Roma", "Rome"},
    {"Skåne", "Scandinavia"}, {"Lapland", "Lapland"}, {"Vilniaus", "The Baltic"}, {"Stereá Elláda", "The Balkans"}, {"Minsk", "Minsk"}, {"Kiev", "Kyiv"},
    {"Florida, United States of America", "The South"}, {"Québec (south)", "Quebec"}, {"Saskatchewan (south)", "Great Plains"}, {"Texas", "Texas"},
    {"New York", "New York"}, {"Ontario (south)", "Great Lakes"}, {"Washington", "Seattle"}, {"British Columbia (south)", "Vancouver"}, {"California", "California"},
    {"Manitoba (north)", "Hudson Bay"}, {"Qaasuitsup Kommunia", "Greenland"}, {"Alaska", "Alaska"}, {"Nunavut", "Nunavut"}, {"British Columbia (north)", "Yukon"},
    {"San Vicente", "Guatemala"}, {"Chihuahua", "Chihuahua"}, {"México", "Mexico City"}, {"Chontales", "Panama"}, {"Holguín", "Cuba"}, {"Duarte", "Hispaniola"},
    {"Lima", "Lima"}, {"Región Metropolitana de Santiago", "Santiago"}, {"Santa Cruz, Bolivia", "La Paz"}, {"Cundinamarca", "Bogota"},
    {"Rio de Janeiro", "Rio de Janeiro"}, {"Pará", "Para"}, {"Bahia", "Bahia"}, {"Amazonas, Brazil", "Amazonas"}, {"São Paulo", "Sao Paulo"},
    {"Buenos Aires", "Buenos Aires"}, {"Salta", "Salta"}, {"Chubut", "Patagonia"}, {"New South Wales", "Sydney"}, {"Queensland", "Queensland"},
    {"Western Australia", "Western Australia"}, {"Waikato", "New Zealand"}, {"Central, Papua New Guinea", "Melanesia"},};
static const char *called(const char *old) { for (int i = 0; i < EARTH_PROVINCES; i++) if (!strcmp(CALLED[i][0], old)) return CALLED[i][1]; stop("a province without a name", old); return NULL; }
int main(int argc, char **argv) {
    if (argc != 7) stop("needs: earth.json settlements.json etopo1-30min.bin terrain.bmp FOLDER out.bin", "earth"); size_t n; char path[1024]; for (int k = 0; k < 2; k++) { snprintf(path, sizeof path, "%s/cover_S0%d.tif", argv[5], k ? 9 : 6); cover[k] = tiff_open(path); }
    C0 = dir(56.6, 48.9); C1 = unit(cross((V3){0, 1, 0}, C0)); C2 = cross(C0, C1); // across from the emptiest spot of the Pacific
    etopo = (void *)read_all(argv[3], &n); if (n < 361 * 721 * 2) stop("too short", argv[3]);
    bmp = (uint8_t *)read_all(argv[4], &n); if (memcmp(bmp, "BM", 2) || bmp[28] != 24) stop("not a 24 bit BMP", argv[4]); int32_t bi[3]; memcpy(&bstart, bmp + 10, 4); bstart &= 0xffffffff; memcpy(bi, bmp + 18, 8); bw = bi[0]; bh = bi[1]; if (bh < 0) bh = -bh, down = 1; bstride = ((size_t)bw * 3 + 3) & ~(size_t)3;
    map = need(H, sizeof *map); stack = need((size_t)W * H, sizeof *stack); part = need((size_t)W * H, sizeof *part); lab = need(H, sizeof *lab);
    for (int y = 0; y < H; y++) cell_km2[y] = pow(KM * PI / H, 2) * cos((-90 + (y + .5) * 180.0 / H) * PI / 180);

    // paint every province
    const Json *root = json_read(argv[1]), *names = json_get(root, "countries"); const char *was[64]; int nwas = 0; for (const Json *c = names->kid; c; c = c->next) was[nwas++] = json_get(c, "name")->s;
    for (const Json *p = json_get(root, "provinces")->kid; p; p = p->next) { nold++; Old *o = &old[nold]; snprintf(o->name, sizeof o->name, "%s", json_get(p, "name")->s); o->country = belongs(was[(int)json_get(p, "owner")->n], o->name); if (o->country) for (const Json *g = json_get(p, "geometry")->kid; g; g = g->next) paint(json_get(g, "rings"), (uint16_t)nold); else if (nold != 1) stop("home is not the first province", argv[1]); }
    for (const Json *q = json_get(json_read(argv[2]), "settlements")->kid; q; q = q->next) old[(int)json_get(q, "province")->n + 1].people += json_get(q, "people")->n;
    for (int y = 0; y < (90 - 58) * H / 180; y++) for (int x = 0; x < W; x++) if (!map[y][x] && high_at(-180 + (x + .5) * 360 / W, -90 + (y + .5) * 180 / H) > 0 && y < (90 - 62) * H / 180) map[y][x] = ICE;

    // gaps between neighbours are filled, then the lakes go in
    int mark = 0; for (size_t i = 0; i < (size_t)W * H; i++) if (!part[i] && !map[i / W][i % W]) { const size_t m = flood(i, ++mark, 0); if (size_of(m) < 20000) give(m, 0); } lakes();
    // pieces of a country cut off by another one go to that one, crumbs of land go
    memset(part, 0, (size_t)W * H * sizeof *part); mark = 0; double biggest[COUNTRIES] = {0}; for (int pass = 0; pass < 2; pass++) { memset(part, 0, (size_t)W * H * sizeof *part);
        for (size_t i = 0; i < (size_t)W * H; i++) { const int id = map[i / W][i % W]; if (part[i] || !id || id == ICE) continue; const size_t m = flood(i, ++mark, 2); const double km2 = size_of(m); double *b = &biggest[old[id].country]; if (!pass) *b = fmax(*b, km2); else if (km2 < 1e5 && km2 < *b) give(m, 2); } }
    memset(part, 0, (size_t)W * H * sizeof *part); int kept = 0, gone = 0;
    for (size_t i = 0; i < (size_t)W * H; i++) if (!part[i] && map[i / W][i % W]) { const uint16_t id = map[i / W][i % W]; const size_t m = flood(i, ++mark, 1); const double km2 = size_of(m);
        const int c = id == ICE ? -1 : old[id].country; const double least = c < 0 ? 9000 : !strcmp(COUNTRY[c].name, "Moanara") || !strcmp(COUNTRY[c].name, "Cariba") ? 700 : 1500; if (km2 < least) { gone++; for (size_t k = 0; k < m; k++) map[stack[k] / W][stack[k] % W] = 0; } else kept++; }
    printf("%d provinces, %d pieces of land, %d crumbs left out\n", nold, kept, gone);
    static float mask[2][400][400]; const int hx = (int)((HOME_LON + 180) / 360 * W) - 200, hy = (int)((HOME_LAT + 90) / 180 * H) - 200; // home, with the smallest teeth of its coast rounded off
    for (int j = 0; j < 400; j++) for (int i = 0; i < 400; i++) mask[0][j][i] = is_home((-180 + (hx + i + .5) * 360 / W - HOME_LON) / GROW + 39.5, (-90 + (hy + j + .5) * 180 / H - HOME_LAT) / GROW - 5.75);
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < 400; j++) for (int i = 0; i < 400; i++) { double sum = 0, w = 0; for (int o = -9; o <= 9; o++) { const int a = pass ? i : i + o, b = pass ? j + o : j; if (a < 0 || b < 0 || a >= 400 || b >= 400) continue; const double g = exp(-o * o / (2 * 3.2 * 3.2)); sum += mask[pass][b][a] * g; w += g; } mask[1 - pass][j][i] = (float)(sum / w); if (pass && mask[0][j][i] > .5f) map[hy + j][hx + i] = 1; }
    memset(part, 0, (size_t)W * H * sizeof *part); for (size_t i = 0; i < (size_t)W * H; i++) if (!part[i] && map[i / W][i % W] < 2) { const bool sea = !map[i / W][i % W]; const size_t m = flood(i, ++mark, sea ? 0 : 1); if (size_of(m) < (sea ? 1000 : 260)) for (size_t k = 0; k < m; k++) map[stack[k] / W][stack[k] % W] = sea; } // and home has no crumbs or puddles

    // put the old provinces together into ours: always the two neighbours that make the roundest, most even piece
    static float (*touch)[1500]; touch = need(1500, sizeof *touch); if (nold >= 1500) stop("too many provinces", argv[1]);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const int a = map[y][x]; if (!a || a == ICE) continue; Old *o = &old[a]; const V3 p = spot(x, y); const double k = cell_km2[y]; o->km2 += k; o->mid.x += p.x * k; o->mid.y += p.y * k; o->mid.z += p.z * k; const int b = AT(x + 1, y), c = y + 1 < H ? map[y + 1][x] : 0; if (b && b != a && b != ICE) touch[a][b] += 1, touch[b][a] += 1; if (c && c != a && c != ICE) touch[a][c] += 1, touch[c][a] += 1; }
    int groups = 0; for (int c = 0; c < COUNTRIES; c++) { int in[1500], m = 0; for (int i = 1; i <= nold; i++) if (old[i].country == c && old[i].km2 > 0) { in[m++] = i; old[i].group = i; }
        if (m < COUNTRY[c].provinces) stop("fewer pieces than provinces", COUNTRY[c].name); static double km2[1500]; static V3 sum[1500]; for (int i = 0; i < m; i++) km2[in[i]] = old[in[i]].km2, sum[in[i]] = old[in[i]].mid;
        while (m > COUNTRY[c].provinces) { double best = 1e30; int a = 0, b = 0; for (int i = 0; i < m; i++) { bool alone = true; for (int j = 0; j < m; j++) if (i != j && touch[in[i]][in[j]] > 0) alone = false;
                for (int j = 0; j < m; j++) { if (i == j || (!alone && !(touch[in[i]][in[j]] > 0))) continue; const double A = km2[in[i]], B = km2[in[j]], d = apart(unit(sum[in[i]]), unit(sum[in[j]])), cost = A * B / (A + B) * d * d * fmin(A, B); if (cost < best) best = cost, a = i, b = j; } }
            const int u = in[a], v = in[b]; km2[u] += km2[v]; sum[u] = (V3){sum[u].x + sum[v].x, sum[u].y + sum[v].y, sum[u].z + sum[v].z}; for (int i = 1; i <= nold; i++) { if (old[i].group == v && old[i].country == c) old[i].group = u; touch[u][i] += touch[v][i]; touch[i][u] += touch[i][v]; } touch[u][u] = 0; in[b] = in[--m]; }
        for (int k = 0; k < m; k++) { EarthProvince *q = &out.province[groups]; int most = 0; for (int i = 1; i <= nold; i++) if (old[i].country == c && old[i].group == in[k] && (!most || old[i].people > old[most].people)) most = i; const V3 u = unit(sum[in[k]]); q->country = (uint8_t)c; q->km2 = (float)km2[in[k]]; q->lon = (float)lon_of(u); q->lat = (float)lat_of(u); snprintf(q->name, sizeof q->name, "%s", called(old[most].name)); groups++;
            printf("%s%s: %s %.0f %.0f (%.0fk km2)", k ? "" : "  ", k ? "" : COUNTRY[c].name, old[most].name, q->lon, q->lat, q->km2 / 1000); printf(k + 1 < m ? ", " : "\n"); for (int i = 1; i <= nold; i++) if (old[i].country == c && old[i].group == in[k]) old[i].group = -groups; } }
    if (groups != EARTH_PROVINCES) stop("not 150 provinces", "earth");
    memset(part, 0, (size_t)W * H * sizeof *part); for (size_t i = 0; i < (size_t)W * H; i++) { const int id = map[i / W][i % W]; if (part[i] || !id || id == ICE) continue; const size_t m = flood(i, ++mark, 3); if (size_of(m) < out.province[-old[id].group - 1].km2 * .3) give(m, 3); } // a province has no holes and no bits inside another one
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const int a = map[y][x]; lab[y][x] = (uint8_t)(!a ? 0 : a == ICE ? 151 : -old[a].group); }

    // the lines between them
    knot_at = need((size_t)W * (H + 1), sizeof *knot_at); walked = need(H + 1, sizeof *walked); knot = need(200000, sizeof *knot); chain = need(200000, sizeof *chain); line = need(400000, sizeof *line);
    for (int y = 1; y < H; y++) for (int x = 0; x < W; x++) if (turns(x, y) > 2) walk(x, y, false);
    for (int y = 1; y < H; y++) for (int x = 0; x < W; x++) if (east(x, y) && !(walked[y][x] & 1)) walk(x, y, true);
    pt = need(6000000, sizeof *pt); pt3 = need(6000000, sizeof *pt3); for (int i = 0; i < nknot; i++) new_point(knot[i]);
    int raw = 0; for (int i = 0; i < nchain; i++) raw += chain[i].n; for (int i = 0; i < nchain; i++) chain[i].level = chain[i].left == 1 || chain[i].right == 1 ? 2 : 1; // home is drawn finer
    for (int round = 0, bad; round < 12; round++) { static int8_t *have; if (!have) have = need((size_t)nchain, 1); for (int i = 0; i < nchain; i++) if (have[i] != chain[i].level) { draw(&chain[i]); have[i] = (int8_t)chain[i].level; } bad = untangle(); if (!bad) break; printf("  round %d: %d lines touch\n", round, bad); if (round == 11) stop("lines still touch", "borders"); }
    nedge0 = nline; int ends = 0; for (int i = 0; i < nchain; i++) ends += chain[i].m; printf("%d lines from %d steps down to %d\n", nchain, raw, ends);

    // triangles: the ends of all lines, and points inside, closer together in the mountains
    int *use = need(200000, sizeof *use), nuse = 0; uint8_t *seen = need((size_t)npt + 200000, 1); for (int i = 0; i < nline; i++) { if (!seen[line[i].a]) seen[line[i].a] = 1, use[nuse++] = line[i].a; if (!seen[line[i].b]) seen[line[i].b] = 1, use[nuse++] = line[i].b; }
    #define BOX .02
    #define BN 104
    static int (*box)[BN][BN]; box = need(BN, sizeof *box); typedef struct { V3 p; int next; } Near; Near *near = need(3000000, sizeof *near); int nnear = 1;
    for (int i = 0; i < nline; i++) { const V3 a = pt3[line[i].a], b = pt3[line[i].b]; const int k = (int)(apart(a, b) / .003) + 1; for (int j = 0; j < k; j++) { const V3 p = mix3(a, b, (double)j / k); int *t = &box[(int)((p.x + 1.02) / BOX)][(int)((p.y + 1.02) / BOX)][(int)((p.z + 1.02) / BOX)]; near[nnear] = (Near){p, *t}; *t = nnear++; } }
    const int border_points = nuse; for (int fine = 0; fine < 2; fine++) { const int N = fine ? 60000 : 15000; const double gap = sqrt(4 * PI / N);
        for (int i = 0; i < N; i++) { const double y = 1 - (2 * i + 1.) / N, r = sqrt(1 - y * y), f = i * PI * (3 - sqrt(5)); const V3 p = {r * cos(f), y, r * sin(f)}; const double lon = lon_of(p), lat = lat_of(p); const int l = LAB((int)((lon + 180) / 360 * W), (int)((lat + 90) / 180 * H)); if (!l) continue;
            double lo = 1e9, hi = -1e9; for (int k = 0; k < 9; k++) { const double e = high_at(lon + (k % 3 - 1) / fmax(.2, cos(lat * PI / 180)), lat + k / 3 - 1); lo = fmin(lo, e); hi = fmax(hi, e); } if ((hi - lo > 700 && l != 151) != fine) continue;
            bool close = false; const int bx = (int)((p.x + 1.02) / BOX), by = (int)((p.y + 1.02) / BOX), bz = (int)((p.z + 1.02) / BOX); for (int a = bx - 1; a <= bx + 1 && !close; a++) for (int b = by - 1; b <= by + 1 && !close; b++) for (int c = bz - 1; c <= bz + 1 && !close; c++) if (a >= 0 && b >= 0 && c >= 0 && a < BN && b < BN && c < BN) for (int t = box[a][b][c]; t; t = near[t].next) if (apart(near[t].p, p) < gap * .5) { close = true; break; }
            if (!close) use[nuse++] = new_point(p); } }
    tri = need((size_t)nuse * 2 + 100, sizeof *tri); of = need((size_t)npt + 8, sizeof *of); const int s0 = npt; pt[npt++] = (P2){-250000000, -250000000}; pt[npt++] = (P2){250000000, -250000000}; pt[npt++] = (P2){0, 250000000}; tri[ntri++] = (Tri){{s0, s0 + 1, s0 + 2}, {-1, -1, -1}, 0};
    qsort(use, (size_t)nuse, sizeof *use, by_curve); for (int i = 0; i < nuse; i++) insert(use[i]);
    for (int t = 0; t < ntri; t++) for (int k = 0; k < 3; k++) of[tri[t].v[k]] = t; for (int i = 0; i < nline; i++) wall(line[i].a, line[i].b);
    for (int again = 1, round = 0; again && round < 50; round++) { again = 0; for (int t = 0; t < ntri; t++) for (int i = 0; i < 3; i++) { const int u = tri[t].n[i]; if (u < 0 || tri[t].wall >> i & 1) continue; const int d = tri[u].v[across(&tri[u], t)], o = tri[t].v[i], p = tri[t].v[(i + 1) % 3], q = tri[t].v[(i + 2) % 3]; if (in_circle(pt[o], pt[p], pt[q], pt[d]) && side(pt[o], pt[p], pt[d]) > 0 && side(pt[o], pt[d], pt[q]) > 0) { turn(t, i); again = 1; } } }

    // whose is every triangle: the ones a border does not separate belong together, and the picture says to whom
    int *piece = need((size_t)ntri, sizeof *piece), *todo = need((size_t)ntri, sizeof *todo); for (int i = 0; i < ntri; i++) piece[i] = -1; int nface = 0, wrong = 0;
    for (int s = 0; s < ntri; s++) { if (piece[s] >= 0) continue; int m = 0, done = 0; todo[m++] = s; piece[s] = 0; double vote[152] = {0}, whole = 0;
        while (done < m) { const int t = todo[done++]; const P2 a = pt[tri[t].v[0]], b = pt[tri[t].v[1]], c = pt[tri[t].v[2]]; const V3 p = round_again(((double)a.x + b.x + c.x) / 3, ((double)a.y + b.y + c.y) / 3); int l = LAB((int)((lon_of(p) + 180) / 360 * W), (int)((lat_of(p) + 90) / 180 * H)); if (tri[t].v[0] >= s0 || tri[t].v[1] >= s0 || tri[t].v[2] >= s0) l = 0;
            const V3 A = round_again(a.x, a.y), B = round_again(b.x, b.y), C = round_again(c.x, c.y); const V3 q = cross((V3){B.x - A.x, B.y - A.y, B.z - A.z}, (V3){C.x - A.x, C.y - A.y, C.z - A.z}); const double size = sqrt(dot(q, q)); vote[l] += size; whole += size;
            for (int i = 0; i < 3; i++) { const int u = tri[t].n[i]; if (u >= 0 && !(tri[t].wall >> i & 1) && piece[u] < 0) piece[u] = 0, todo[m++] = u; } }
        int best = 0; for (int i = 1; i < 152; i++) if (vote[i] > vote[best]) best = i; if (vote[best] < whole * .7) wrong++; for (int i = 0; i < m; i++) piece[todo[i]] = best; }
    int *num = need((size_t)npt, sizeof *num); int np = 0;
    for (int t = 0; t < ntri; t++) { if (!piece[t]) continue; if (nface == EARTH_FACES) stop("too many triangles", "earth"); EarthFace *f = &out.face[nface++]; int v[3] = {tri[t].v[0], tri[t].v[1], tri[t].v[2]}; const V3 a = pt3[v[0]], b = pt3[v[1]], c = pt3[v[2]]; if (dot(cross((V3){b.x - a.x, b.y - a.y, b.z - a.z}, (V3){c.x - a.x, c.y - a.y, c.z - a.z}), a) < 0) { const int k = v[1]; v[1] = v[2]; v[2] = k; }
        for (int k = 0; k < 3; k++) { if (!num[v[k]]) { if (np == EARTH_POINTS) stop("too many points", "earth"); num[v[k]] = ++np; const V3 p = pt3[v[k]]; EarthPoint *o = &out.point[np - 1]; o->p[0] = (int16_t)lrint(p.x * ONE); o->p[1] = (int16_t)lrint(p.y * ONE); o->p[2] = (int16_t)lrint(p.z * ONE); const double lon = lon_of(p), lat = lat_of(p); double col[3]; land_colour(lon, lat, col); for (int j = 0; j < 3; j++) o->col[j] = (uint8_t)lrint(col[j]);
                o->high = (uint8_t)clamp(high_at(lon, lat) / 40, 0, 255); o->green = (uint8_t)clamp((col[1] - col[0]) * 5 + (170 - col[2]) * 1.2, 0, 255); } f->p[k] = (uint16_t)(num[v[k]] - 1); }
        f->province = (uint8_t)(piece[t] == 151 ? 255 : piece[t] - 1); f->country = piece[t] == 151 ? EARTH_ICE : out.province[piece[t] - 1].country; }
    int ne = 0; for (int i = 0; i < nline; i++) { const Chain *c = &chain[line[i].chain]; if (!num[line[i].a] || !num[line[i].b]) continue; if (ne == EARTH_EDGES) stop("too many lines", "earth"); EarthEdge *e = &out.edge[ne++]; e->a = (uint16_t)(num[line[i].a] - 1); e->b = (uint16_t)(num[line[i].b] - 1); for (int k = 0; k < 2; k++) { const int l = k ? c->right : c->left; e->province[k] = (uint8_t)(l && l < 151 ? l - 1 : 255); *(k ? &e->right : &e->left) = (uint8_t)(!l ? 255 : l == 151 ? EARTH_ICE : out.province[l - 1].country); } }
    out.magic = EARTH_MAGIC; out.points = (uint32_t)np; out.faces = (uint32_t)nface; out.edges = (uint32_t)ne; printf("%d points (%d on borders), %d triangles, %d pieces of border, %d pieces that don't match the picture\n", np, border_points, nface, ne, wrong);

    // the sea: how far to land, how deep
    static int (*src)[SHORE_W]; src = need(SHORE_H, sizeof *src); for (int y = 0; y < SHORE_H; y++) for (int x = 0; x < SHORE_W; x++) { src[y][x] = -1; const int X = (x * 2 + 1) * W / (SHORE_W * 2), Y = (y * 2 + 1) * H / (SHORE_H * 2); for (int j = -3; j <= 3; j += 3) for (int i = -3; i <= 3; i += 3) if (LAB(X + i, Y + j)) src[y][x] = y * SHORE_W + x; }
    V3 *mid = need(SHORE_W * SHORE_H, sizeof *mid); for (int i = 0; i < SHORE_W * SHORE_H; i++) mid[i] = dir(-180 + (i % SHORE_W + .5) * 360 / SHORE_W, -90 + (i / SHORE_W + .5) * 180 / SHORE_H);
    for (int round = 0; round < 6; round++) for (int k = 0; k < SHORE_W * SHORE_H; k++) { const int i = round & 1 ? SHORE_W * SHORE_H - 1 - k : k, x = i % SHORE_W, y = i / SHORE_W; double best = src[y][x] < 0 ? 9 : apart(mid[i], mid[src[y][x]]); for (int j = -1; j <= 1; j++) for (int a = -1; a <= 1; a++) { const int b = y + j; if (b < 0 || b >= SHORE_H) continue; const int s = src[b][(x + a + SHORE_W) % SHORE_W]; if (s >= 0) { const double d = apart(mid[i], mid[s]); if (d < best) best = d, src[y][x] = s; } } }
    for (int y = 0; y < SHORE_H; y++) for (int x = 0; x < SHORE_W; x++) { const int i = y * SHORE_W + x; out.shore[y][x][0] = (uint8_t)clamp(apart(mid[i], mid[src[y][x]]) * KM / 1000 * 255, 0, 255); out.shore[y][x][1] = (uint8_t)clamp(-high_at(-180 + (x + .5) * 360 / SHORE_W, -90 + (y + .5) * 180 / SHORE_H) / 6000 * 255, 0, 255); }
    FILE *f = fopen(argv[6], "wb"); if (!f || fwrite(&out, sizeof out, 1, f) != 1 || fclose(f)) stop("can't write", argv[6]); printf("%s: %.1f MB\n", argv[6], sizeof out / 1e6); return 0;
}

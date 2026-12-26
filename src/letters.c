// Letters and icons as distance pictures: every dot says how far it is from the edge, so one small picture stays sharp at any size.
#include "game.h"
#include "noise.h"
#include <CoreText/CoreText.h>
#include <dispatch/dispatch.h>
#include <stdlib.h>
#include <string.h>

// Drawings on a 24 by 24 grid, y down, in layers from back to front with | between. A layer: its colour (see INK in pen.h, a capital is a hole while the
// drawing has one colour), then f filled, r filled with round corners, or s and two digits a line that many tenths wide, then SVG paths plus O x y r for a circle.
static const char *const ICON[ICONS] = {
    [I_SURVEY] = "kr M12 14.4L20 17.8L12 21.2L4 17.8Z|Ws38 M12 9.2L20.4 12.7L12 16.2L3.6 12.7Z|yr M12 9.2L20.4 12.7L12 16.2L3.6 12.7Z|Ws38 M12 3.2L20.6 7.2L12 11.2L3.4 7.2Z|gr M12 3.2L20.6 7.2L12 11.2L3.4 7.2Z",
    [I_WALK] = "ns27 M11.2 13.8L14.1 16.4L14.9 20.8 M11.2 13.8L9.9 17.4L7 20.6|os22 M12.6 9L8.9 10.7L7.9 13.8 M13 9.1L15.5 11.7L18.7 12.5|os38 M12.7 9.2L11.4 13.2|kf O13.8 3.9 2.4",
    [I_WORLDS] = "yr M3.4 20.4C6 16.4 18 16.4 20.6 20.4Z|ks20 M12 17.4C11.7 13 12.2 10.4 13.2 8|gs26 M13.2 7.6C10.6 5.7 8 6.3 6.6 8.8 M13.2 7.6C16 5.6 18.8 6.4 19.9 9.2 M13.2 7.6C12.5 5 14 3.2 16.4 2.8 M13.2 7.6C11 8.6 10 10.4 10.2 12.4",
    [I_BACK] = "ns30 M14.5 5.5L8 12l6.5 6.5",
    [I_NEXT] = "ns30 M9.5 5.5L16 12l-6.5 6.5",
    [I_LESS] = "ns30 M6 12L18 12",
    [I_MORE] = "ns30 M6 12L18 12 M12 6L12 18",
    [I_EXPORT] = "ns28 M12 15.5V4.5 M7.5 8.6L12 4.5L16.5 8.6 M5 19.5H19",
    [I_IMPORT] = "ns28 M12 4.5V15.5 M7.5 11.4L12 15.5L16.5 11.4 M5 19.5H19",
    [I_CLOSE] = "ns30 M6 6L18 18 M18 6L6 18",
    [I_PORT] = "bs27 M12 8.4V20.4 M8 11.4H16 M4.2 13.8C4.8 18.2 7.8 20.5 12 20.5C16.2 20.5 19.2 18.2 19.8 13.8|bs22 O12 5 2.3",
    [I_HOUSE] = "yr M6 11H18V20H6Z|mr M12 4L20.6 11.2H3.4Z|Wf M9.9 20.7V15.6C9.9 13 14.1 13 14.1 15.6V20.7Z",
    [I_LIGHT] = "mr M10 11H14L15.4 20.2H8.6Z|Wf M9 13.4H15L15.3 16.2H8.7Z|ys32 M12 6.6V7.6|nr M9.8 4.6L12 2.8L14.2 4.6Z|ys20 M17.4 6.8L20.8 5.6 M6.6 6.8L3.2 5.6",
    [I_MINE] = "ks30 M4.8 19.6L14.6 9|sr M6.8 4.4C12.4 2.8 19.6 8.8 19.8 16.4C17.4 12 12.4 6.8 6.8 4.4Z",
    [I_PEOPLE] = "br M12.6 19.4C12.6 15 14 13 16.8 13C19.6 13 21 15 21 18.4V19.4Z|kf O16.6 7.4 3|Ws40 M3.4 19.4C3.4 15.8 5.6 13.8 8.9 13.8C12.2 13.8 14.4 15.8 14.4 19.4Z|or M3.4 19.4C3.4 15.8 5.6 13.8 8.9 13.8C12.2 13.8 14.4 15.8 14.4 19.4Z|kf O8.9 7.8 3.6",
    [I_JOBS] = "ns22 M8.8 8V4.8H15.2V8|kr M4 8.6H20V19.2H4Z|Wf M3 12.8H21V14.2H3Z|yr M11.2 12.4H12.8V14.6H11.2Z",
    [I_BUILD] = "ks32 M4.9 19.3L12.4 11.6|sr M8.6 7.4L12.6 3.4C15.4 3.6 17.6 4.8 19 6.8L18.2 8L20.8 10.6L17.4 14L14.8 11.4L13 12Z",
    [I_CANNERY] = "sr M16.6 12V3.8H19.2V12Z|mr M3.4 20.2V11.2L8.2 8.4V11.2L13 8.4V11.2H20.6V20.2Z|Wf M6.2 15.9C8.4 13 12.2 13 14.4 15.4L17.6 13.4V18.4L14.4 16.4C12.2 18.8 8.4 18.8 6.2 15.9Z",
    [I_ROAD] = "ar M9.4 4H14.6L19.6 20.2H4.4Z|Ws18 M12 4.9V6.8 M12 10.2V13 M12 16.6V19.4",
    [I_LORRY] = "br M3 6.6H12.6V16H3Z|or M15.4 10H18L20.9 13V16H15.4Z|Wf M16.3 10.8H17.8L19.6 12.8H16.3Z|Wf O7.2 17.4 3.5 O17.2 17.4 3.5|nf O7.2 17.4 2.4 O17.2 17.4 2.4",
    [I_BOAT] = "or M6.8 9.4H12.2V14H6.8Z|Wf M8.2 10.2H11V12H8.2Z|ks18 M16.2 14V4 M16.2 4.4L12.4 7.6|Ws34 M3.4 14.6H20.6L18.4 19.4H6Z|br M3.4 14.6H20.6L18.4 19.4H6Z",
    [I_WHEAT] = "ks18 M12 21.4V8|yf M12 7.8C9 6.2 9 3.8 12 1.8C15 3.8 15 6.2 12 7.8Z M11.6 13C8.2 12.8 6.2 10.8 6.2 7.6C9.4 7.8 11.4 9.6 11.6 13Z M12.4 13C15.8 12.8 17.8 10.8 17.8 7.6C14.6 7.8 12.6 9.6 12.4 13Z M11.6 18.6C8.2 18.4 6.2 16.4 6.2 13.2C9.4 13.4 11.4 15.2 11.6 18.6Z M12.4 18.6C15.8 18.4 17.8 16.4 17.8 13.2C14.6 13.4 12.6 15.2 12.4 18.6Z",
    [I_TRAIN] = "br M5.8 17V7.6L8.2 4.4H15.8L18.2 7.6V17Z|Wf M8 7.8H16V11.4H8Z|Wf O8.8 14.2 1.2|Wf O15.2 14.2 1.2|ks22 M8.4 18L6 21 M15.6 18L18 21",
    [I_CRANE] = "os24 M8 19.6V4.4 M3.8 7.8H20.2 M8 3.8L19 7.6|ns14 M17 8V13|ns30 M5.2 20H10.8|br M14.8 13.4H19.4V17.4H14.8Z",
    [I_STORE] = "br M3.2 20.2V10L12 4.4L20.8 10V20.2Z|Wf M7.4 20.2V12.4H16.6V20.2Z|bs18 M7.4 15H16.6 M7.4 17.6H16.6",
    [I_TRADE] = "bs26 M4 8.4H19 M14.6 4L19.4 8.4L14.6 12.8|rs26 M20 16H5 M9.4 11.6L4.6 16L9.4 20.4",
    [I_ORDERS] = "br M5.4 3.8H18.6V20.6H5.4Z|Wf M7.4 6.4H16.6V18.6H7.4Z|ns16 M9.4 9.6H14.6 M9.4 12.4H14.6|os22 M9.6 15.4L11 16.8L14.4 13.6",
    [I_STEEL] = "sr M4.6 4.4H19.4V8H14V16H19.4V19.6H4.6V16H10V8H4.6Z",
    [I_ORE] = "ar M3.4 19.4L5.4 13.4L9.8 12L12.4 15.4L11.6 19.4Z M13.2 19.4L13.8 14L17.6 12.6L20.8 16L20 19.4Z|mr M7.6 11L9 5.8L13.4 4.4L17 7.6L16 11.4L12.4 13.2Z",
    [I_FUEL] = "nr M6.2 4.4H17.8V19.8H6.2Z|Ws14 M6 8.8H18 M6 15.4H18|of M12 9.6C13.6 11.4 14 12.2 14 13C14 14.2 13.1 15 12 15C10.9 15 10 14.2 10 13C10 12.2 10.4 11.4 12 9.6Z",
    [I_COTTON] = "ks20 M12 21V14|gf M11.8 18.4C8 18.6 5.8 16.8 5.2 13.6C8.8 13.4 11 15 11.8 18.4Z M12.2 18.4C16 18.6 18.2 16.8 18.8 13.6C15.2 13.4 13 15 12.2 18.4Z|cf O9 8.8 4 O15 8.8 4 O12 6 3.8 O12 11.4 3.8",
    [I_CEMENT] = "ar M5.4 6.8L7 4.2H17L18.6 6.8V19.8H5.4Z|Ws15 M5.4 8.4H18.6|Wf M8.4 11.4H15.6V16.6H8.4Z",
    [I_COPPER] = "or M7.6 5.4H16.4L18.2 11H5.8Z|kr M3.6 13.4H10.4L12 19H2.2Z M13.8 13.4H20.4L21.8 19H12.6Z",
    [I_SCHOOL] = "ar M3 20.2V12H21V20.2Z|nr M7.6 20.2V8.6L12 5L16.4 8.6V20.2Z|or M12 1.6V5.4H16.8V1.6Z|Wf M10.4 20.2V15.6H13.6V20.2Z M4.6 14.4H6.4V16.8H4.6Z M17.6 14.4H19.4V16.8H17.6Z",
    [I_BASE] = "ar M3 20.2V11.4L12 6.6L21 11.4V20.2Z|or M12 1.4V6.6 M12 1.8H17.4V4.8H12Z|Wf M9.6 20.2V14.4H14.4V20.2Z",
    [I_SHELLS] = "ar M3.4 20.4V10.2C3.4 7 4.6 4.8 5.9 3.6C7.2 4.8 8.4 7 8.4 10.2V20.4Z|ar M9.5 20.4V10.2C9.5 7 10.7 4.8 12 3.6C13.3 4.8 14.5 7 14.5 10.2V20.4Z|ar M15.6 20.4V10.2C15.6 7 16.8 4.8 18.1 3.6C19.4 4.8 20.6 7 20.6 10.2V20.4Z",
    [I_FORGE] = "ar M2.8 20.2V8.4L8.6 12V8.4L14.4 12V8.4L21.2 12.4V20.2Z|or O12 16.2 3.4|Wf O12 16.2 1.4",
    [I_KILN] = "ar M4.6 20.2V6.2L6.6 4H8.6L10.6 6.2V20.2Z|nr M10.6 13.4L20.6 10.2V14L10.6 17.2Z|or M13 20.2V16.4L15 15.8V20.2Z M17.2 20.2V15L19.2 14.4V20.2Z|Wf M4.6 8.8H10.6V10.8H4.6Z",
    [I_MILL] = "ar M4.4 11V3.8H7.4V11Z M9.4 11V5.8H12.4V11Z|nr M3.2 20.2V10.8H13.4L20.8 14V20.2Z|of M6 14H11V17.6H6Z|os22 M13.4 17.6H18",
    [I_POWER] = "yr M13.6 2.8L5.4 13.4H11L9.6 21.2L18.6 10H12.8Z",
    [I_GENERATOR] = "sr M4.6 9.4V3.8H6.9V9.4Z M8.6 9.4V5.4H10.9V9.4Z|nr M2.8 20V9.2H21.2V20Z|yf M13 10.6L8.6 15.4H11.4L10.8 18.8L15.4 13.6H12.4Z|Ws14 M17.8 12V17.2",
    [I_SOLAR] = "yf O 18.2 6 2.9|br M6.6 9.4H18.6L21.6 19H2.4Z|Ws12 M4.6 14H19.4 M10.6 9.6L9.2 18.8 M14.2 9.6L14.8 18.8|ns18 M12 19.4V21.4",
    [I_LINE] = "ks20 M12 3.6V21|ks20 M5.4 7.2H18.6|ns12 M2.4 10.4C3.6 11 4.8 9.6 5.4 7.4 M18.6 7.4C19.2 9.6 20.4 11 21.6 10.4|yf O 12 4 1.7",
    [I_FARM] = "nr M2.8 20.2V11L8.4 5.8L14 11V20.2Z|Wf M6 20.2V13.6H10.8V20.2Z|ar M15.8 20.2V8.4H20.8V20.2Z|or M15.4 8.4L18.3 4.6L21.2 8.4Z",
    [I_RANK] = "cr M4.2 14.6H7V20H4.2Z|br M10.6 10H13.4V20H10.6Z|or M17 4.6H19.8V20H17Z",
    [I_WAR] = "ss26 M4.4 3.8L15.6 15|Ws46 M19.6 3.8L8.4 15|ss26 M19.6 3.8L8.4 15|os25 M13.4 18.4L18.8 13 M10.6 18.4L5.2 13|ks27 M17.2 16.8L19.8 19.4 M6.8 16.8L4.2 19.4",
    [I_BIGGER] = "mr M3.2 20.2V13L7 10.8V13L10.8 10.8V13H13.6V20.2Z|gs30 M18.6 19.8V7 M15 9.6L18.6 6L21.6 9.6",
    [I_FISH] = "br M3.4 12C6.4 7 12.4 7 15.6 12C12.4 17 6.4 17 3.4 12Z M15.4 12L20.6 8.4V15.6Z|Wf O7.2 11 1.25|Ws13 M10.9 9.4C12 11 12 13 10.9 14.6",
    [I_PAUSE] = "ns36 M8.4 6.6V17.4 M15.6 6.6V17.4",
    [I_PLAY] = "nr M8.2 5.8L18.2 12L8.2 18.2Z",
    [I_FASTER] = "nr M4.4 6.8L10.8 12L4.4 17.2Z M13 6.8L19.6 12L13 17.2Z",
    [I_EARTH] = "bf O12 12 9.6|Gf M8.4 3C11.4 2.4 13 5 11.2 7C9.6 8.6 11 10.2 8.9 11.3C7 12.2 6.6 10 4.6 10.8L2.5 11.2C2.8 7.2 5 4.2 8.4 3Z M13.4 10.6C16 9.2 19.6 10.2 21.5 12.8C21 16.2 19 19 16.2 20.6C14 20 15 17.4 13.8 16C12.4 14.4 11.2 11.8 13.4 10.6Z",
    [I_FLAG] = "ks25 M5.8 20.8V3.6|or M7.6 4.8C11 3.2 14 6.6 19.8 4.8V12.8C14 14.6 11 11.2 7.6 12.8Z",
    [I_GEM] = "tr M7.6 4.6H16.4L20.6 9.8L12 20L3.4 9.8Z|Ws13 M2.6 9.8H21.4 M8.2 9.8L12 4.2L15.8 9.8L12 20.4",
    [I_GRID] = "br M4.4 4.4H19.6V19.6H4.4Z|Ws13 M9.4 4V20 M14.6 4V20 M4 9.4H20 M4 14.6H20",
    [I_MAP] = "gr M3.6 6.8L7.8 5V17.4L3.6 19.2Z|yr M10.4 5L13.6 6.6V19L10.4 17.4Z|br M16.2 6.6L20.4 4.8V17.2L16.2 19Z",
    [I_MENU] = "ns29 M5 6.6H19 M5 12H19 M5 17.4H19",
    [I_FULL] = "ns27 M4.6 9V4.6H9 M15 4.6H19.4V9 M19.4 15V19.4H15 M9 19.4H4.6V15",
    [I_QUIT] = "nr M4.6 4.6H11.4V19.4H4.6Z|os28 M14.8 12H20 M17.4 8.4L21 12L17.4 15.6",
    [I_DRAG] = "ns18 M12 3.4C8.4 3.4 6.5 5.7 6.5 9V15C6.5 18.3 8.4 20.6 12 20.6C15.6 20.6 17.5 18.3 17.5 15V9C17.5 5.7 15.6 3.4 12 3.4Z M12 3.4V10.4 M6.5 10.4H12 M9.2 6.9V7.7",
    [I_SWIPE] = "ns22 M9 8.6V8.7 M15 8.6V8.7 M4 16H20 M6.8 13.2L4 16L6.8 18.8 M17.2 13.2L20 16L17.2 18.8",
    [I_PINCH] = "ns22 M13.8 10.2L19.6 4.4 M15 4.4H19.6V9 M10.2 13.8L4.4 19.6 M4.4 15V19.6H9",
    [I_TWIST] = "ns22 M19.4 12C19.4 7.9 16.1 4.6 12 4.6C8.9 4.6 6.3 6.4 5.2 9 M4.6 4.8V9.2H9 M9.2 13V13.1 M14.8 13V13.1",
};
static const struct { const char *file; int weight; float dots, space; } FONT[FONTS] = {{"ClashDisplay-Variable.ttf", 600, 108, .07f}, {"switzer-500.woff2", 0, 50, .03f}, {"switzer-600.woff2", 0, 50, .03f}}; // space: how much wider a space gets, so small words stay apart
#define ICON_DOTS 66.0f
#define REACH (LETTER_REACH) // how far the distance is known, in letter heights

typedef struct { float (*p)[4]; int n, cap; CGPoint at, from; } Edge; // an outline as short straight pieces
static void line_to(Edge *e, CGPoint q) { if (e->n == e->cap) e->p = realloc(e->p, sizeof *e->p * (size_t)(e->cap = e->cap ? e->cap * 2 : 128)); float *p = e->p[e->n++]; p[0] = (float)e->at.x; p[1] = (float)e->at.y; p[2] = (float)q.x; p[3] = (float)q.y; e->at = q; }
static void cubic(Edge *e, CGPoint b, CGPoint c, CGPoint d) { const CGPoint a = e->at; const double size = fabs(d.x - a.x) + fabs(d.y - a.y) + fabs(b.x - a.x) + fabs(c.y - d.y); const int n = 3 + (int)fmin(size / 3, 13);
    for (int i = 1; i <= n; i++) { double t = (double)i / n, u = 1 - t, A = u * u * u, B = 3 * u * u * t, C = 3 * u * t * t, D = t * t * t; line_to(e, (CGPoint){A * a.x + B * b.x + C * c.x + D * d.x, A * a.y + B * b.y + C * c.y + D * d.y}); } }
static void piece(void *to, const CGPathElement *q) {
    Edge *e = to; const CGPoint *p = q->points, a = e->at;
    switch (q->type) {
    case kCGPathElementMoveToPoint: e->at = e->from = p[0]; break;
    case kCGPathElementAddLineToPoint: line_to(e, p[0]); break;
    case kCGPathElementAddQuadCurveToPoint: cubic(e, (CGPoint){a.x + (p[0].x - a.x) * 2 / 3, a.y + (p[0].y - a.y) * 2 / 3}, (CGPoint){p[1].x + (p[0].x - p[1].x) * 2 / 3, p[1].y + (p[0].y - p[1].y) * 2 / 3}, p[1]); break;
    case kCGPathElementAddCurveToPoint: cubic(e, p[0], p[1], p[2]); break;
    case kCGPathElementCloseSubpath: line_to(e, e->from); break;
    }
}
static void soak(const Edge *e, float x0, float y0, int w, int h, float reach, uint8_t *out) { // y down, x0 and y0: the outline's place of the first dot
    float *d = malloc(sizeof *d * (size_t)(w * h)); int *turn = calloc((size_t)((w + 1) * h), sizeof *turn); for (int i = 0; i < w * h; i++) d[i] = reach * reach;
    for (int k = 0; k < e->n; k++) {
        const float ax = e->p[k][0] - x0, ay = -e->p[k][1] - y0, bx = e->p[k][2] - x0, by = -e->p[k][3] - y0, dx = bx - ax, dy = by - ay, l = 1 / (dx * dx + dy * dy + 1e-9f);
        int i0 = (int)floorf(fminf(ax, bx) - reach), i1 = (int)ceilf(fmaxf(ax, bx) + reach), j0 = (int)floorf(fminf(ay, by) - reach), j1 = (int)ceilf(fmaxf(ay, by) + reach); if (i0 < 0) i0 = 0; if (j0 < 0) j0 = 0; if (i1 > w) i1 = w; if (j1 > h) j1 = h;
        for (int j = j0; j < j1; j++) { float py = j + .5f - ay; for (int i = i0; i < i1; i++) { float px = i + .5f - ax, t = clampf((px * dx + py * dy) * l, 0, 1), u = px - dx * t, v = py - dy * t, q = u * u + v * v; if (q < d[j * w + i]) d[j * w + i] = q; } }
        for (int j = (int)fmaxf(ceilf(fminf(ay, by) - .5f), 0); j < h && j + .5f < fmaxf(ay, by); j++) { float py = j + .5f; if ((ay <= py) == (by <= py)) continue; int c = (int)clampf(ceilf(ax + (py - ay) / dy * dx - .5f), 0, (float)w); turn[j * (w + 1) + c] += by > ay ? 1 : -1; } // which way the outline crosses this row
    }
    for (int j = 0; j < h; j++) for (int i = 0, in = 0; i < w; i++) { in += turn[j * (w + 1) + i]; float q = sqrtf(d[j * w + i]) / reach; out[j * LETW + i] = (uint8_t)(127.5f + 127.5f * (in ? q : -q) + .5f); }
    free(d); free(turn);
}

static CGPathRef drawing(const char *s) { // one layer of an icon as an outline
    const char how = s[1]; const double wide_ = how == 's' ? ((s[2] - '0') * 10 + s[3] - '0') / 10.0 : how == 'r' ? 1.4 : 0; s += how == 's' ? 4 : 2;
    CGMutablePathRef p = CGPathCreateMutable(); char c = 0; double x = 0, y = 0, a[6]; const char *next;
    while (*s && *s != '|') {
        while (*s == ' ' || *s == ',') s++;
        if (!*s || *s == '|') break;
        if (*s >= 'A') { c = *s++; if (c == 'Z' || c == 'z') { CGPathCloseSubpath(p); continue; } }
        const int small = c >= 'a', n = c == 'C' || c == 'c' ? 6 : c == 'O' ? 3 : c == 'H' || c == 'h' || c == 'V' || c == 'v' ? 1 : 2;
        for (int i = 0; i < n; i++) { while (*s == ' ' || *s == ',') s++; const char *e = s; int dot = 0; if (*e == '-') e++; while ((*e >= '0' && *e <= '9') || (*e == '.' && !dot)) dot |= *e++ == '.'; char t[16] = ""; memcpy(t, s, (size_t)(e - s) < 15 ? (size_t)(e - s) : 15); a[i] = atof(t); next = e; if (next == s) { CGPathRelease(p); return NULL; } s = next; }
        if (c == 'O') { CGPathAddEllipseInRect(p, NULL, CGRectMake(a[0] - a[2], a[1] - a[2], a[2] * 2, a[2] * 2)); continue; }
        if (small) for (int i = 0; i < n; i++) a[i] += n == 1 ? (c == 'h' ? x : y) : i & 1 ? y : x;
        if (n == 1) { if (c == 'H' || c == 'h') x = a[0]; else y = a[0]; } else { x = a[n - 2]; y = a[n - 1]; }
        if (c == 'M' || c == 'm') { CGPathMoveToPoint(p, NULL, x, y); c = c == 'M' ? 'L' : 'l'; } else if (n == 6) CGPathAddCurveToPoint(p, NULL, a[0], a[1], a[2], a[3], x, y); else CGPathAddLineToPoint(p, NULL, x, y);
    }
    CGPathRef o; if (wide_ > 0) { CGPathRef l = CGPathCreateCopyByStrokingPath(p, NULL, wide_, kCGLineCapRound, kCGLineJoinRound, 10); if (how == 'r') { CGPathRef in = CGPathCreateCopyByNormalizing(p, false), out = CGPathCreateCopyByNormalizing(l, false); o = CGPathCreateCopyByUnioningPath(in, out, false); CGPathRelease(in); CGPathRelease(out); CGPathRelease(l); } else o = l; } else o = CGPathCreateCopy(p);
    CGPathRelease(p); const double k = ICON_DOTS / 24; CGAffineTransform t = {k, 0, 0, -k, 0, 0}; CGPathRef r = CGPathCreateCopyByTransformingPath(o, &t); CGPathRelease(o); return r;
}

static CTFontRef font(int f) {
    char path[96]; snprintf(path, sizeof path, "assets/fonts/%s", FONT[f].file); CTFontRef out = NULL; CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false); CFArrayRef all = CTFontManagerCreateFontDescriptorsFromURL(url); CFRelease(url);
    if (all && CFArrayGetCount(all)) { CTFontDescriptorRef d = CFRetain(CFArrayGetValueAtIndex(all, 0)); if (FONT[f].weight) { int axis = 'wght'; CFNumberRef a = CFNumberCreate(NULL, kCFNumberIntType, &axis); CTFontDescriptorRef e = CTFontDescriptorCreateCopyWithVariation(d, a, FONT[f].weight); CFRelease(a); CFRelease(d); d = e; } out = CTFontCreateWithFontDescriptor(d, FONT[f].dots, NULL); CFRelease(d); }
    if (all) CFRelease(all);
    return out ? out : CTFontCreateUIFontForLanguage(kCTFontUIFontEmphasizedSystem, FONT[f].dots, NULL); // a missing file still leaves readable text
}
static UniChar letter(int i) { return i < 95 ? (UniChar)(32 + i) : i == 95 ? 0x2019 : 0xb7; }
static void kerning(CTFontRef font, const CGSize *adv, float dots, float out[GLYPHS][GLYPHS]) { // write every pair once and see how far apart the letters end up
    enum { N = GLYPHS * GLYPHS * 2 }; UniChar *s = malloc(N * sizeof *s); CGPoint *at = malloc(N * sizeof *at); int n = 0; for (int a = 0; a < GLYPHS; a++) for (int b = a; b < GLYPHS; b++) { s[n++] = letter(a); s[n++] = letter(b); }
    CFStringRef t = CFStringCreateWithCharacters(NULL, s, n); int off = 0; CFNumberRef no = CFNumberCreate(NULL, kCFNumberIntType, &off); const void *k[2] = {kCTFontAttributeName, kCTLigatureAttributeName}, *v[2] = {font, no}; CFDictionaryRef d = CFDictionaryCreate(NULL, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef q = CFAttributedStringCreate(NULL, t, d); CTLineRef l = CTLineCreateWithAttributedString(q); CFArrayRef runs = CTLineGetGlyphRuns(l); int m = 0; for (CFIndex r = 0; r < CFArrayGetCount(runs); r++) { CTRunRef u = CFArrayGetValueAtIndex(runs, r); int c = (int)CTRunGetGlyphCount(u); if (m + c <= N) CTRunGetPositions(u, CFRangeMake(0, 0), at + m); m += c; }
    if (m == n) for (int i = 0; i + 1 < n; i++) { int a = s[i] == 0x2019 ? 95 : s[i] == 0xb7 ? 96 : s[i] - 32, b = s[i + 1] == 0x2019 ? 95 : s[i + 1] == 0xb7 ? 96 : s[i + 1] - 32; out[a][b] = (float)(at[i + 1].x - at[i].x - adv[a].width) / dots; }
    CFRelease(l); CFRelease(q); CFRelease(d); CFRelease(no); CFRelease(t); free(s); free(at);
}

void letters_make(Type *t, uint8_t *picture) {
    enum { ALL = FONTS * GLYPHS + ICONS * LAYERS }; CGPathRef *shape = calloc(ALL, sizeof *shape); CTFontRef f[FONTS]; memset(t, 0, sizeof *t); memset(picture, 0, LETW * LETH); int x = 0, y = 0, tall = 0;
    for (int k = 0; k < FONTS; k++) { f[k] = font(k); UniChar s[GLYPHS]; CGGlyph g[GLYPHS]; static CGSize adv[FONTS][GLYPHS]; for (int i = 0; i < GLYPHS; i++) s[i] = letter(i); CTFontGetGlyphsForCharacters(f[k], s, g, GLYPHS); CTFontGetAdvancesForGlyphs(f[k], kCTFontOrientationHorizontal, g, adv[k], GLYPHS);
        for (int i = 0; i < GLYPHS; i++) { t->g[k][i].adv = (float)adv[k][i].width / FONT[k].dots; CGPathRef p = CTFontCreatePathForGlyph(f[k], g[i], NULL); if (p) { shape[k * GLYPHS + i] = CGPathCreateCopyByNormalizing(p, false); CGPathRelease(p); } }
        t->g[k][0].adv += FONT[k].space; kerning(f[k], adv[k], FONT[k].dots, t->kern[k]); CFRelease(f[k]); }
    for (int i = 0; i < ICONS; i++) for (const char *c = ICON[i]; c && t->layers[i] < LAYERS; c = strchr(c, '|'), c = c ? c + 1 : NULL) { const int at = i * LAYERS + t->layers[i]; t->ink[at] = c[0]; t->layers[i]++; CGPathRef p = drawing(c); if (p) { shape[FONTS * GLYPHS + at] = CGPathCreateCopyByNormalizing(p, false); CGPathRelease(p); } }
    for (int i = 0; i < ALL; i++) { if (!shape[i] || CGPathIsEmpty(shape[i])) continue; Glyph *g = i < FONTS * GLYPHS ? &t->g[i / GLYPHS][i % GLYPHS] : &t->icon[i - FONTS * GLYPHS]; const float dots = i < FONTS * GLYPHS ? FONT[i / GLYPHS].dots : ICON_DOTS, r = REACH * dots; CGRect b = CGPathGetPathBoundingBox(shape[i]);
        float x0 = floorf((float)CGRectGetMinX(b) - r), y0 = floorf(-(float)CGRectGetMaxY(b) - r); int w = (int)ceilf((float)CGRectGetMaxX(b) + r - x0), h = (int)ceilf(-(float)CGRectGetMinY(b) + r - y0); if (x + w > LETW) { x = 0; y += tall; tall = 0; } if (y + h > LETH) { fprintf(stderr, "letters: the picture is full\n"); break; }
        *g = (Glyph){(float)x, (float)y, (float)(x + w), (float)(y + h), x0 / dots, y0 / dots, (x0 + w) / dots, (y0 + h) / dots, g->adv}; x += w + 1; if (h + 1 > tall) tall = h + 1; }
    dispatch_apply(ALL, DISPATCH_APPLY_AUTO, ^(size_t i) { const Glyph *g = i < FONTS * GLYPHS ? &t->g[i / GLYPHS][i % GLYPHS] : &t->icon[i - FONTS * GLYPHS]; if (!shape[i] || g->u1 <= g->u0) return; const float dots = i < FONTS * GLYPHS ? FONT[i / GLYPHS].dots : ICON_DOTS; Edge e = {0}; CGPathApply(shape[i], &e, piece); if (e.n) soak(&e, g->x0 * dots, g->y0 * dots, (int)(g->u1 - g->u0), (int)(g->v1 - g->v0), REACH * dots, picture + (int)g->v0 * LETW + (int)g->u0); free(e.p); });
    for (int i = 0; i < ALL; i++) if (shape[i]) CGPathRelease(shape[i]);
    free(shape);
}

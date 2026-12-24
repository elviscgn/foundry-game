// Letters and icons as distance pictures: every dot says how far it is from the edge, so one small picture stays sharp at any size.
#include "game.h"
#include "noise.h"
#include <CoreText/CoreText.h>
#include <dispatch/dispatch.h>
#include <stdlib.h>
#include <string.h>

// Line drawings on a 24 by 24 grid, y down. The same letters as SVG paths, plus O x y r for a circle.
#define MOUSE "M12 3.4C8.4 3.4 6.5 5.7 6.5 9V15C6.5 18.3 8.4 20.6 12 20.6C15.6 20.6 17.5 18.3 17.5 15V9C17.5 5.7 15.6 3.4 12 3.4Z"
static const char *const ICON[ICONS] = {
    [I_SURVEY] = "M12 3.6L20.6 8L12 12.4L3.4 8Z M3.6 12.2L12 16.5L20.4 12.2 M3.6 16.3L12 20.6L20.4 16.3",
    [I_WALK] = "O13.2 4.4 1.7 M12.7 8.3L11 13.6l2.9 3 .9 4.6 M11 13.6l-1.2 3.6-2.6 3.6 M12.7 8.3L9 10.2l-1 3 M12.7 8.3l2.5 2.9 2.8.9",
    [I_WORLDS] = "M3.4 19.2C6.4 15.2 17.6 15.2 20.6 19.2 M12 16.2C11.7 12.4 12.3 9.9 13.4 7.6 M13.4 7.6C10.8 5.7 8.2 6.3 6.9 8.6 M13.4 7.6C16 5.8 18.6 6.6 19.6 9 M13.4 7.6C12.6 5.2 14 3.4 16.2 3 M13.4 7.6c-2.3.9-3.3 2.6-3.1 4.7",
    [I_BACK] = "M14.5 5.5L8 12l6.5 6.5", [I_NEXT] = "M9.5 5.5L16 12l-6.5 6.5", [I_CLOSE] = "M6 6L18 18 M18 6L6 18",
    [I_PORT] = "O12 5.2 2 M12 7.2V20.4 M8.2 10.8H15.8 M4 13.4C4.4 18 7.6 20.4 12 20.4C16.4 20.4 19.6 18 20 13.4",
    [I_HOUSE] = "M3.4 11.4L12 4.2L20.6 11.4 M5.8 9.8V19.8H18.2V9.8 M10 19.8V14.4H14V19.8",
    [I_LIGHT] = "M9 20.4L10 9.6H14L15 20.4Z M9.8 9.4V6.4L12 3.8L14.2 6.4V9.4 M9.6 14.8H14.4 M17.4 6.6L20.6 5.4 M6.6 6.6L3.4 5.4",
    [I_MINE] = "M4.6 19.8L14.8 8.8 M7 4.8C12 3.4 18.4 8.4 19.6 15.6",
    [I_PEOPLE] = "O9 8 3.2 M3.2 19.4C3.2 15.4 5.6 13.8 9 13.8C12.4 13.8 14.8 15.4 14.8 19.4 M15.8 5C18.6 5.6 18.6 10.4 15.8 11 M17.6 14.2C19.8 14.8 20.9 16.6 20.9 19.4",
    [I_JOBS] = "M3.8 8.2H20.2V19.2H3.8Z M8.8 8.2V5H15.2V8.2 M3.8 13.2H20.2",
    [I_BUILD] = "M4.4 19.6L12.4 11.6 M10.2 7.2L14.2 3.2L20.8 9.8L16.8 13.8Z",
    [I_CANNERY] = "M6.4 6.2C6.4 3.4 17.6 3.4 17.6 6.2C17.6 9 6.4 9 6.4 6.2 M6.4 6.2V17.8C6.4 20.6 17.6 20.6 17.6 17.8V6.2 M6.4 12.2C6.4 15 17.6 15 17.6 12.2",
    [I_ROAD] = "M8.6 4L4 20 M15.4 4L20 20 M12 4.6V7.4 M12 10.8V13.6 M12 17V19.8",
    [I_LORRY] = "M2.8 6.4H14V16.4H2.8Z M14 10H18L21.2 13.2V16.4H14 O7.2 18.4 1.9 O17 18.4 1.9",
    [I_BOAT] = "M3 14.4H21L18.4 19.6H6Z M7.4 14.4V9.8H13V14.4 M16.4 14.4V4.4 M16.4 4.8L11 9.6",
    [I_WHEAT] = "M12 21.2V6.8 M12 6.8C9.6 5.6 9.6 3.8 12 2.4C14.4 3.8 14.4 5.6 12 6.8 M12 12C9 11.8 7.2 10 7.2 7.4C10 7.4 11.8 9 12 12 M12 12C15 11.8 16.8 10 16.8 7.4C14 7.4 12.2 9 12 12 M12 17.4C9 17.2 7.2 15.4 7.2 12.8C10 12.8 11.8 14.4 12 17.4 M12 17.4C15 17.2 16.8 15.4 16.8 12.8C14 12.8 12.2 14.4 12 17.4",
    [I_CRANE] = "M8 20.4V4.4 M5 20.4H11 M4 7.4H20.4 M8 3.6L20 7.2 M17 7.6V12.4 M14.6 12.4H19.4V16H14.6Z",
    [I_RANK] = "M4 4V20H20.6 M7.8 15.6L11.6 10.8L14.8 13.2L20 6 M15.8 5.8H20.2V10.2",
    [I_WAR] = "M4.4 4L17 16.6 M19.6 4L7 16.6 M13.8 19.6L20 13.4 M10.2 19.6L4 13.4 M17 16.6L20 19.6 M7 16.6L4 19.6",
    [I_BIGGER] = "M12 3.6V13 M7.8 7.8L12 3.6L16.2 7.8 M4 13.4V20H20V13.4",
    [I_FISH] = "M3.2 12C6.4 6.8 12.6 6.8 16.2 12C12.6 17.2 6.4 17.2 3.2 12 M16.2 12L20.8 8V16Z O7.6 11.2 .3",
    [I_PAUSE] = "M8.6 5.6V18.4 M15.4 5.6V18.4", [I_PLAY] = "M8 5.2L18.6 12L8 18.8Z", [I_FASTER] = "M4.8 6L11.4 12L4.8 18 M12.6 6L19.2 12L12.6 18",
    [I_EARTH] = "O12 12 8.6 M12 3.4C7.4 7.4 7.4 16.6 12 20.6C16.6 16.6 16.6 7.4 12 3.4 M3.4 12H20.6",
    [I_FLAG] = "M6 21V3.8 M6 4.6C9.4 2.8 13 6.6 19.4 4.4V13.4C13 15.6 9.4 11.8 6 13.6", [I_GEM] = "M7.4 4H16.6L20.8 9.6L12 20.4L3.2 9.6Z M3.2 9.6H20.8 M8.6 9.6L12 4.2L15.4 9.6L12 20",
    [I_GRID] = "M4 4H20V20H4Z M4 9.3H20 M4 14.7H20 M9.3 4V20 M14.7 4V20", [I_MAP] = "M3.4 6.4L9 4L15 6.4L20.6 4V17.6L15 20L9 17.6L3.4 20Z M9 4V17.6 M15 6.4V20",
    [I_MENU] = "M4.6 7H19.4 M4.6 12H19.4 M4.6 17H19.4", [I_FULL] = "M4.4 9V4.4H9 M15 4.4H19.6V9 M19.6 15V19.6H15 M9 19.6H4.4V15", [I_QUIT] = "M12.6 4.4H5V19.6H12.6 M10 12H20.2 M16 7.8L20.2 12L16 16.2",
    [I_DRAG] = MOUSE " M12 3.4V10.4 M6.5 10.4H12 M9.2 6.9V7.7", [I_SWIPE] = "M9 8.6V8.7 M15 8.6V8.7 M4 16H20 M6.8 13.2L4 16L6.8 18.8 M17.2 13.2L20 16L17.2 18.8", [I_PINCH] = "M13.8 10.2L19.6 4.4 M15 4.4H19.6V9 M10.2 13.8L4.4 19.6 M4.4 15V19.6H9", [I_TWIST] = "M19.4 12C19.4 7.9 16.1 4.6 12 4.6C8.9 4.6 6.3 6.4 5.2 9 M4.6 4.8V9.2H9 M9.2 13V13.1 M14.8 13V13.1"};
#define PEN 1.75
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

static CGPathRef drawing(const char *s) { // an icon's text as a thick line's outline
    CGMutablePathRef p = CGPathCreateMutable(); char c = 0; double x = 0, y = 0, a[6]; const char *next;
    while (*s) {
        while (*s == ' ' || *s == ',') s++;
        if (!*s) break;
        if (*s >= 'A') { c = *s++; if (c == 'Z' || c == 'z') { CGPathCloseSubpath(p); continue; } }
        const int small = c >= 'a', n = c == 'C' || c == 'c' ? 6 : c == 'O' ? 3 : c == 'H' || c == 'h' || c == 'V' || c == 'v' ? 1 : 2;
        for (int i = 0; i < n; i++) { while (*s == ' ' || *s == ',') s++; const char *e = s; int dot = 0; if (*e == '-') e++; while ((*e >= '0' && *e <= '9') || (*e == '.' && !dot)) dot |= *e++ == '.'; char t[16] = ""; memcpy(t, s, (size_t)(e - s) < 15 ? (size_t)(e - s) : 15); a[i] = atof(t); next = e; if (next == s) { CGPathRelease(p); return NULL; } s = next; }
        if (c == 'O') { CGPathAddEllipseInRect(p, NULL, CGRectMake(a[0] - a[2], a[1] - a[2], a[2] * 2, a[2] * 2)); continue; }
        if (small) for (int i = 0; i < n; i++) a[i] += n == 1 ? (c == 'h' ? x : y) : i & 1 ? y : x;
        if (n == 1) { if (c == 'H' || c == 'h') x = a[0]; else y = a[0]; } else { x = a[n - 2]; y = a[n - 1]; }
        if (c == 'M' || c == 'm') { CGPathMoveToPoint(p, NULL, x, y); c = c == 'M' ? 'L' : 'l'; } else if (n == 6) CGPathAddCurveToPoint(p, NULL, a[0], a[1], a[2], a[3], x, y); else CGPathAddLineToPoint(p, NULL, x, y);
    }
    CGPathRef o = CGPathCreateCopyByStrokingPath(p, NULL, PEN, kCGLineCapRound, kCGLineJoinRound, 10); CGPathRelease(p); const double k = ICON_DOTS / 24; CGAffineTransform t = {k, 0, 0, -k, 0, 0}; CGPathRef r = CGPathCreateCopyByTransformingPath(o, &t); CGPathRelease(o); return r;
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
    enum { ALL = FONTS * GLYPHS + ICONS }; CGPathRef *shape = calloc(ALL, sizeof *shape); CTFontRef f[FONTS]; memset(t, 0, sizeof *t); memset(picture, 0, LETW * LETH); int x = 0, y = 0, tall = 0;
    for (int k = 0; k < FONTS; k++) { f[k] = font(k); UniChar s[GLYPHS]; CGGlyph g[GLYPHS]; static CGSize adv[FONTS][GLYPHS]; for (int i = 0; i < GLYPHS; i++) s[i] = letter(i); CTFontGetGlyphsForCharacters(f[k], s, g, GLYPHS); CTFontGetAdvancesForGlyphs(f[k], kCTFontOrientationHorizontal, g, adv[k], GLYPHS);
        for (int i = 0; i < GLYPHS; i++) { t->g[k][i].adv = (float)adv[k][i].width / FONT[k].dots; CGPathRef p = CTFontCreatePathForGlyph(f[k], g[i], NULL); if (p) { shape[k * GLYPHS + i] = CGPathCreateCopyByNormalizing(p, false); CGPathRelease(p); } }
        t->g[k][0].adv += FONT[k].space; kerning(f[k], adv[k], FONT[k].dots, t->kern[k]); CFRelease(f[k]); }
    for (int i = 0; i < ICONS; i++) { CGPathRef p = drawing(ICON[i]); if (p) { shape[FONTS * GLYPHS + i] = CGPathCreateCopyByNormalizing(p, false); CGPathRelease(p); } }
    for (int i = 0; i < ALL; i++) { if (!shape[i] || CGPathIsEmpty(shape[i])) continue; Glyph *g = i < FONTS * GLYPHS ? &t->g[i / GLYPHS][i % GLYPHS] : &t->icon[i - FONTS * GLYPHS]; const float dots = i < FONTS * GLYPHS ? FONT[i / GLYPHS].dots : ICON_DOTS, r = REACH * dots; CGRect b = CGPathGetPathBoundingBox(shape[i]);
        float x0 = floorf((float)CGRectGetMinX(b) - r), y0 = floorf(-(float)CGRectGetMaxY(b) - r); int w = (int)ceilf((float)CGRectGetMaxX(b) + r - x0), h = (int)ceilf(-(float)CGRectGetMinY(b) + r - y0); if (x + w > LETW) { x = 0; y += tall; tall = 0; } if (y + h > LETH) { fprintf(stderr, "letters: the picture is full\n"); break; }
        *g = (Glyph){(float)x, (float)y, (float)(x + w), (float)(y + h), x0 / dots, y0 / dots, (x0 + w) / dots, (y0 + h) / dots, g->adv}; x += w + 1; if (h + 1 > tall) tall = h + 1; }
    dispatch_apply(ALL, DISPATCH_APPLY_AUTO, ^(size_t i) { const Glyph *g = i < FONTS * GLYPHS ? &t->g[i / GLYPHS][i % GLYPHS] : &t->icon[i - FONTS * GLYPHS]; if (!shape[i] || g->u1 <= g->u0) return; const float dots = i < FONTS * GLYPHS ? FONT[i / GLYPHS].dots : ICON_DOTS; Edge e = {0}; CGPathApply(shape[i], &e, piece); if (e.n) soak(&e, g->x0 * dots, g->y0 * dots, (int)(g->u1 - g->u0), (int)(g->v1 - g->v0), REACH * dots, picture + (int)g->v0 * LETW + (int)g->u0); free(e.p); });
    for (int i = 0; i < ALL; i++) if (shape[i]) CGPathRelease(shape[i]);
    free(shape);
}

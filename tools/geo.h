// Reads the two kinds of map file Zanzibar is made from: tiled, deflated TIFFs, heights as floats or land cover as bytes.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct { uint8_t *b; size_t n; uint32_t w, h, tw, th, bits, predictor, tiles; size_t off, len; uint8_t **tile; } Tiff; // off, len: where the lists of tile places and sizes stand
static void die(const char *why, const char *what) { fprintf(stderr, "%s: %s\n", what, why); exit(1); }
static uint32_t u16(const Tiff *t, size_t at) { if (at + 2 > t->n) die("cut short", "map file"); return t->b[at] | (uint32_t)t->b[at + 1] << 8; }
static uint32_t u32(const Tiff *t, size_t at) { return u16(t, at) | u16(t, at + 2) << 16; }

static Tiff tiff_open(const char *path) {
    Tiff t = {.predictor = 1}; FILE *f = fopen(path, "rb"); if (!f) die("can't open", path);
    fseek(f, 0, SEEK_END); t.n = (size_t)ftell(f); rewind(f); t.b = malloc(t.n); if (!t.b || fread(t.b, 1, t.n, f) != t.n) die("can't read", path); fclose(f);
    if (t.n < 8 || memcmp(t.b, "II*\0", 4)) die("not a little-endian TIFF", path);
    size_t d = u32(&t, 4); uint32_t compression = 0, count = 0;
    for (uint32_t i = 0, n = u16(&t, d); i < n; i++) {
        size_t e = d + 2 + i * 12; uint32_t tag = u16(&t, e), type = u16(&t, e + 2), many = u32(&t, e + 4), v = type == 3 ? u16(&t, e + 8) : u32(&t, e + 8);
        switch (tag) {
        case 256: t.w = v; break; case 257: t.h = v; break; case 258: t.bits = v; break; case 259: compression = v; break; case 317: t.predictor = v; break;
        case 322: t.tw = v; break; case 323: t.th = v; break;
        case 324: if (type != 4) die("odd tile list", path); t.off = many == 1 ? e + 8 : v; t.tiles = many; break;
        case 325: if (type != 4) die("odd tile list", path); t.len = many == 1 ? e + 8 : v; count = many; break; }
    }
    if (compression != 8 || !t.tw || !t.th || t.tw > 4096 || t.th > 4096 || !t.w || !t.h || t.w > 100000 || t.h > 100000 || (t.bits != 8 && t.bits != 32)) die("a layout this doesn't read", path);
    if (t.tiles != ((t.w + t.tw - 1) / t.tw) * ((t.h + t.th - 1) / t.th) || count != t.tiles) die("wrong number of tiles", path);
    t.tile = calloc(t.tiles, sizeof *t.tile); return t;
}
static const uint8_t *tiff_tile(Tiff *t, uint32_t k) {
    if (t->tile[k]) return t->tile[k];
    const size_t at = u32(t, t->off + k * 4), len = u32(t, t->len + k * 4), size = (size_t)t->tw * t->th * (t->bits / 8); if (at > t->n || len > t->n - at) die("tile outside the file", "map file");
    uint8_t *o = calloc(size, 1); uLongf got = size; if (!o) die("no memory", "map file"); if (len && uncompress(o, &got, t->b + at, len) != Z_OK) die("damaged tile", "map file");
    if (t->bits == 32 && t->predictor == 3) { // the bytes of a row are differences, sorted by weight: highest bytes first
        const uint32_t w = t->tw; uint8_t *row = malloc(w * 4);
        for (uint32_t y = 0; y < t->th; y++) { uint8_t *r = o + (size_t)y * w * 4; for (uint32_t i = 1; i < w * 4; i++) r[i] = (uint8_t)(r[i] + r[i - 1]); memcpy(row, r, w * 4); for (uint32_t i = 0; i < w; i++) for (uint32_t b = 0; b < 4; b++) r[i * 4 + b] = row[(3 - b) * w + i]; }
        free(row);
    } else if (t->predictor != 1) die("a layout this doesn't read", "map file");
    return t->tile[k] = o;
}
static float tiff_at(Tiff *t, int x, int y) { // the dot at column x, row y; the nearest one outside the picture
    x = x < 0 ? 0 : x >= (int)t->w ? (int)t->w - 1 : x; y = y < 0 ? 0 : y >= (int)t->h ? (int)t->h - 1 : y;
    const uint32_t a = (uint32_t)x / t->tw, b = (uint32_t)y / t->th; const uint8_t *o = tiff_tile(t, b * ((t->w + t->tw - 1) / t->tw) + a); const size_t i = (size_t)((uint32_t)y % t->th) * t->tw + (uint32_t)x % t->tw;
    if (t->bits == 8) return o[i]; float v; memcpy(&v, o + i * 4, 4); return v;
}

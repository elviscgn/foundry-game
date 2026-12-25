// Every country's flag. The graphics chip paints and waves them, so one flag is one piece on the screen. A new country needs one line here, in the order of countries.h.
#pragma once
#include "pen.h"
enum { THREE_ROWS, THREE_COLS, TWO_ROWS, NORDIC, HOIST, SLASH, WEDGE, EDGES, CANTON, RAYS }; // how the cloth is divided: a, b, c
enum { BARE, DISC_, STAR, MOON, RING, GEM, SUN, PLUS };                                        // and what is on it
typedef struct { uint32_t a, b, c, m; uint8_t cloth, mark; } Flag;
static const Flag FLAGS[] = {
    {0x1b8ad6, 0x15181c, 0x22a04c, 0, THREE_ROWS, BARE},
    {0xd8432f, 0xf7f1e3, 0x1d6b4f, 0xf7f1e3, HOIST, MOON}, {0x1f8a4c, 0x2b6fc2, 0x14181d, 0xf7f1e3, SLASH, BARE}, {0x3f9bdc, 0x3f9bdc, 0xffffff, 0xffffff, EDGES, STAR}, {0x2c8b45, 0xf0b429, 0xd13c2c, 0x1f4fa3, THREE_ROWS, STAR},
    {0xb8332a, 0xf7f1e3, 0x1c1f24, 0x1c1f24, WEDGE, BARE}, {0xc8382c, 0xf7f1e3, 0x1c1f24, 0xc8382c, THREE_ROWS, SUN}, {0x1c7a4a, 0xf7f1e3, 0, 0xc8382c, THREE_COLS, MOON}, {0xe08a2c, 0xf7f1e3, 0x2d8a45, 0xe08a2c, THREE_COLS, DISC_}, {0x1f8f55, 0xf7f1e3, 0x1f8f55, 0x1f8f55, THREE_COLS, GEM},
    {0x2a86cc, 0xd13c2c, 0xf0c23c, 0xf0c23c, SLASH, STAR}, {0xc62f2f, 0x191b20, 0, 0xf0c23c, TWO_ROWS, SUN}, {0x238a4a, 0x238a4a, 0xe5732a, 0xe5732a, EDGES, RING}, {0x6fb7dd, 0x191b20, 0xffffff, 0, NORDIC, BARE}, {0x1f7d4d, 0xe0a52b, 0x14181d, 0xffffff, WEDGE, BARE}, {0xf7f1e3, 0xd1402f, 0x1f8a50, 0, HOIST, BARE},
    {0xf7f1e3, 0x1f8a50, 0xc8322c, 0xf7f1e3, HOIST, MOON}, {0x17683f, 0x17683f, 0xf7f1e3, 0xf7f1e3, EDGES, GEM}, {0x2a9150, 0xf7f1e3, 0xcf3a30, 0xcf3a30, THREE_ROWS, SUN}, {0xd62f32, 0xd62f32, 0xd62f32, 0xffffff, EDGES, MOON}, {0x14603c, 0xf7f1e3, 0xf7f1e3, 0xf7f1e3, CANTON, STAR}, {0xef8a2e, 0xf7f1e3, 0x23874a, 0x24479a, THREE_ROWS, RING}, {0x8d2336, 0xe9a93a, 0x1f7d63, 0xe9a93a, HOIST, SUN},
    {0x27a3b8, 0x27a3b8, 0xf2c84b, 0xf2c84b, EDGES, SUN}, {0xf4f6f8, 0x2f56a6, 0xc7362f, 0, THREE_ROWS, BARE}, {0xd42c27, 0xd42c27, 0xb01f1d, 0xf6c945, CANTON, STAR}, {0xf4f6f8, 0xf4f6f8, 0x2b57a4, 0xd23a3e, EDGES, DISC_}, {0xf7f7f5, 0xf7f7f5, 0xf7f7f5, 0xc4233f, EDGES, DISC_}, {0xcf3230, 0x2c55a0, 0xcf3230, 0xf6c945, THREE_ROWS, STAR}, {0xe23c3c, 0xf7f7f5, 0x24479a, 0xf6c945, CANTON, MOON}, {0xd63a34, 0xf7f1e3, 0, 0, TWO_ROWS, BARE}, {0x2857ae, 0xcd2f3b, 0xf7f7f5, 0xf0b732, WEDGE, SUN},
    {0x23407f, 0xf4f6f8, 0xc9303a, 0, NORDIC, BARE}, {0x2a4da0, 0xf4f6f8, 0xd8392f, 0, THREE_COLS, BARE}, {0x1d2026, 0xc7302c, 0xe9b13a, 0, THREE_ROWS, BARE}, {0x2a8a52, 0xf4f6f8, 0xcf3440, 0, THREE_COLS, BARE}, {0x2a6bb0, 0xf3c63f, 0xf3c63f, 0, NORDIC, BARE}, {0xf2c53d, 0x2f63b5, 0, 0, TWO_ROWS, BARE},
    {0xc73540, 0xf4f6f8, 0x27407f, 0xffffff, CANTON, STAR}, {0x1e6f5c, 0xf4f6f8, 0x2b6cb0, 0xf4f6f8, TWO_ROWS, GEM}, {0xd23b34, 0xf4f6f8, 0xd23b34, 0xd23b34, THREE_COLS, STAR}, {0x1f7a4d, 0xf4f6f8, 0xc9343a, 0x9a5b2d, THREE_COLS, SUN}, {0x2b62b8, 0xf4f6f8, 0xcf3438, 0xffffff, WEDGE, STAR}, {0xce332f, 0xf4f6f8, 0xce332f, 0xe0a52b, THREE_COLS, SUN}, {0x1f9a50, 0x1f9a50, 0x1f9a50, 0xf5d03f, EDGES, GEM}, {0x79b8e6, 0xf7f7f5, 0x79b8e6, 0xefab2e, THREE_ROWS, SUN}, {0x1f3c86, 0x1f3c86, 0xd23a3e, 0xffffff, CANTON, STAR}, {0x186a8a, 0xf4f6f8, 0x16323f, 0xffffff, RAYS, BARE},
};
__attribute__((unused)) static void flag(Pen *p, int c, float x, float y, float w, float alpha) { // around this point, w wide
    const float h = w * 2 / 3; const Flag *f = &FLAGS[c]; Quad *q = quad(p, Q_FLAG, x - w / 2, y - h / 2, x + w / 2, y + h / 2, f->a, alpha); q->tex[0] = (float)f->b; q->tex[1] = (float)f->c; q->tex[2] = (float)f->m; q->tex[3] = (float)(f->cloth * 8 + f->mark); q->p = w * .055f; q->q = p->u->clock + (float)c * 1.7f;
}

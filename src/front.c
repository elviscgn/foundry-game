// The start screen and the Esc menu: the same few big choices. The game stands still behind both.
#include "pen.h"
#include "home.h"

enum { ROW_PLAY, ROW_NEW, ROW_FULL, ROW_QUIT, ROW_KEEP, ROW_SURE, ROW_WORLDS, ROW_HOME, ROWS };
enum { ROOM = 56 };
static int row(Pen *p, int id, float x, float y, float w, int art, const char *name, const char *more) { // one choice on the card, y: its top. Returns 1 when clicked
    const float k = p->k, m = y + (ROOM - 4) * k / 2; const int in = over(p, x, y, x + w, y + (ROOM - 4) * k), go = id == ROW_PLAY || id == ROW_KEEP; const float g = warm(p, W_FRONT + id, in);
    if (go) { Quad *q = quad(p, Q_SOFT, x - 9 * k, y - 5 * k, x + w + 9 * k, y + (ROOM + 8) * k, GO, .30f); q->p = 14 * k; q->q = 9 * k; round_box(p, x - g * k, y - g * k, x + w + g * k, y + (ROOM - 4 + g) * k, 14 * k, 0, GO, 1); } else if (g > .01f) round_box(p, x, y, x + w, y + (ROOM - 4) * k, 14 * k, 0, INSET, g);
    icon(p, art, x + (30 + 2 * g) * k, m, 22, go ? WHITE : TEXT, 1, 1); say(p, F_BIG, 20, x + (58 + 2 * g) * k, m + (*more ? 1 : 7) * k, LEFT, go ? WHITE : TEXT, 1, "%s", name); if (*more) say(p, F_TEXT, 14, x + (58 + 2 * g) * k, m + 18 * k, LEFT, FAINT, 1, "%s", more); return in && p->f->click;
}
static void logo(Pen *p, float x, float y, float size, int which) { // y: the line the letters stand on
    const float k = p->k, e = size * k; float at = x; p->slow = fmaxf(p->f->since - .25f, 0);
    if (which == 1) { at += say(p, F_BIG, size, x, y, LEFT, WHITE, 1, "Foundry"); const float in = ramp(.8f, 1.1f, p->f->since); disc(p, at + e * .13f, y - e * .085f, e * .085f * in, 0, RED, in); }
    else if (which == 2) { const float r = e * .62f, in = ramp(0, .8f, p->f->since); disc(p, x + r, y - e * .34f, r * mixf(.8f, 1, in), 0, RED, in); say(p, F_BIG, size, x + e * .22f, y, LEFT, WHITE, 1, "Foundry"); }
    else if (which == 3) { const float w = wide(p, F_BIG, size, "FOUNDRY"), in = ramp(.5f, 1.2f, p->f->since), t = e * .055f; say(p, F_BIG, size, x, y, LEFT, WHITE, 1, "FOUNDRY"); for (int i = 0; i < 3; i++) round_box(p, x + e * .04f, y + e * .15f + (float)i * t, x + e * .04f + (w - e * .08f) * in, y + e * .15f + (float)(i + 1) * t, 0, 0, FLAG[i], in > 0); }
    else { say(p, F_BIG, size, x, y, LEFT, WHITE, 1, "FOUNDRY"); at += wide(p, F_BIG, size, "FO") - wide(p, F_BIG, size, "O"); p->slow = fmaxf(p->slow - .05f, 0); p->plain = 1; say(p, F_BIG, size, at, y, LEFT, RED, 1, "O"); p->plain = 0; } // the hot one: metal just poured
    p->slow = -1;
}
void front(void *pen, float in) { // in: how much of it shows. From half on it covers the world
    Pen *p = pen; const Face *f = p->f; Ui *u = p->u; const State *s = p->s; const Play *c = &s->world.play; const float k = p->k, W = f->w, H = f->h, a = p->a; const int start = f->front, first = start || f->fade > 0, sure = u->tool == TOOL_SURE; char day[96], n[24], name[40]; if (in < .01f) return;
    land_name(s->world.kind, s->world.seed, name); const int begun = !c->made || c->tick > 0; if (c->made) snprintf(day, sizeof day, "%s, day %u · $%s", name, (unsigned)(c->tick / DAY + 1), commas(n, (double)(c->cash / 100))); else snprintf(day, sizeof day, "%s", name);
    p->a = in; if (!start && f->fade <= 0) round_box(p, 0, 0, W, H, 0, 0, 0x06202f, .5f); else { quad(p, Q_SHADE, 0, 0, W, H * .55f, DEEP, .75f)->p = 1; quad(p, Q_SHADE, 0, H * .5f, W, H, DEEP, .5f)->p = -1; }
    const int live = start || u->tool >= TOOL_MENU; if (live) p->d->hot |= HOT_COVER; // on its way out it can't be clicked
    const int worlds = !start && c->made, away = !start && s->world.kind != LAND_ZANZIBAR, again = begun && !away, rows = sure ? 2 : 3 + again + worlds + away; // away: on an island that is not yours
    const float w = 380 * k, head = sure ? 92 * k : first && !begun ? 20 * k : first ? 58 * k : 92 * k, tall = head + ((float)rows * ROOM + 16) * k; int did = -1; float x = first ? 62 * k : W / 2 - w / 2, y = first ? H * .30f : fmaxf(H / 2 - tall / 2, 90 * k);
    if (first) logo(p, x, y, 128, f->logo), y += 48 * k; if (start) p->a *= ramp(.9f, 1.4f, f->since); const int plain = p->plain; p->plain = 0; card(p, x, y, x + w, y + tall, 20); const float in_ = x + 26 * k;
    if (sure) say(p, F_BIG, 24, in_, y + 44 * k, LEFT, TEXT, 1, "Start again from day 1?"), say(p, F_TEXT, 15, in_, y + 70 * k, LEFT, FAINT, 1, "Your old island is put away, not deleted"); else if (!first) say(p, F_BIG, 32, in_, y + 48 * k, LEFT, TEXT, 1, "Paused"), say(p, F_TEXT, 15, in_, y + 74 * k, LEFT, FAINT, 1, "%s", day); else if (begun) say(p, F_TEXT, 16, in_, y + 37 * k, LEFT, TEXT, 1, "%s", day);
    y += head; x += 14 * k; const float rw = w - 28 * k, step = ROOM * k;
    if (sure) { if (row(p, ROW_KEEP, x, y, rw, I_BACK, "No, go back", "") || f->key == KEY_ESC || f->key == KEY_ENTER) did = ROW_KEEP; if (row(p, ROW_SURE, x, y + step, rw, I_BOAT, "Yes, start again", "")) did = ROW_SURE; }
    else { if (row(p, ROW_PLAY, x, y, rw, I_PLAY, !first ? "Resume" : begun ? "Continue" : "Play", "") || f->key == KEY_ENTER || (!start && live && f->key == KEY_ESC)) did = ROW_PLAY; y += step;
        if (away) { if (row(p, ROW_HOME, x, y, rw, I_HOUSE, "Go home to Zanzibar", "")) did = ROW_HOME; y += step; }
        if (again) { if (row(p, ROW_NEW, x, y, rw, I_BOAT, "New game", "")) did = ROW_NEW; y += step; }
        if (worlds) { if (row(p, ROW_WORLDS, x, y, rw, I_WORLDS, "Other islands", "")) did = ROW_WORLDS; y += step; }
        if (row(p, ROW_FULL, x, y, rw, I_FULL, "Full screen", "")) did = ROW_FULL; y += step;
        if (row(p, ROW_QUIT, x, y, rw, I_QUIT, "Quit", begun ? "Your game is saved" : "")) did = ROW_QUIT; }
    p->plain = plain;
    if (live && in > .5f && !(f->front && f->since < .5f)) switch (did) { case ROW_PLAY: u->tool = TOOL_NONE; p->d->go_on = 1; break; case ROW_NEW: u->tool = TOOL_SURE; break; case ROW_HOME: ui_home(u); p->d->go_on = 1; break; case ROW_WORLDS: u->tool = TOOL_WORLDS; u->kind = s->world.kind; u->seed = s->world.seed; u->drawn = 0; p->d->go_on = 1; break; case ROW_KEEP: u->tool = start ? TOOL_NONE : TOOL_MENU; break; case ROW_SURE: u->tool = TOOL_NONE; p->d->fresh = 1; break; case ROW_FULL: p->d->full = 1; break; case ROW_QUIT: p->d->quit = 1; break; }
    p->a = a;
}

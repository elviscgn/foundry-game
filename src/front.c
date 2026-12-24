// The start screen and the Esc menu: the same few big choices. The game stands still behind both.
#include "pen.h"
#include "home.h"

enum { ROW_PLAY, ROW_NEW, ROW_FULL, ROW_QUIT, ROW_KEEP, ROW_SURE, ROW_WORLDS, ROWS };
static int row(Pen *p, int id, float x, float y, int art, const char *name, const char *more) { // one choice. Returns 1 when clicked
    const float k = p->k, w = fmaxf(wide(p, F_BIG, 28, name), wide(p, F_TEXT, 15, more)); const int in = over(p, x - 26 * k, y - 31 * k, x + 60 * k + w, y + 31 * k); const float g = warm(p, W_FRONT + id, in);
    knob(p, x, y, 23, art, 25, g, g); say(p, F_BIG, 28, x + (42 + 6 * g) * k, y + (*more ? 3 : 10) * k, LEFT, WHITE, 1, "%s", name); if (*more) say(p, F_TEXT, 15, x + (43 + 6 * g) * k, y + 24 * k, LEFT, WHITE, .95f, "%s", more); return in && p->f->click;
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
    Pen *p = pen; const Face *f = p->f; Ui *u = p->u; const State *s = p->s; const Play *c = &s->world.play; const float k = p->k, W = f->w, H = f->h, a = p->a, x = 88 * k; const int start = f->front, first = start || f->fade > 0, sure = u->tool == TOOL_SURE; char day[96], n[24], name[40]; if (in < .01f) return;
    land_name(s->world.kind, s->world.seed, name); const int begun = !c->made || c->tick > 0; if (c->made) snprintf(day, sizeof day, "%s, day %u · $%s", name, (unsigned)(c->tick / DAY + 1), commas(n, (double)(c->cash / 100))); else snprintf(day, sizeof day, "%s", name);
    p->a = 1; if (!start && f->fade <= 0) { Quad *q = quad(p, Q_BLUR, 0, 0, W, H, NAVY, in); q->p = 1; q->q = 1; if (in > .995f) p->d->hot |= HOT_STILL; } else { p->a = in; quad(p, Q_SHADE, 0, 0, W, H * .55f, DEEP, .75f)->p = 1; quad(p, Q_SHADE, 0, H * .5f, W, H, DEEP, .5f)->p = -1; }
    const int live = start || u->tool >= TOOL_MENU; p->a = in; if (live) p->d->hot |= HOT_COVER; // on its way out it can't be clicked
    float y = H * .30f; if (first) logo(p, 62 * k, y, 128, f->logo), y += 26 * k; else say(p, F_BIG, 64, 62 * k, y, LEFT, WHITE, 1, "Paused"), say(p, F_TEXT, 18, 65 * k, y + 32 * k, LEFT, WHITE, .95f, "%s", day), y += 32 * k;
    const float step = 76 * k; y += 74 * k; int did = -1; if (start) p->a *= ramp(.9f, 1.4f, f->since);
    if (sure) { char what[96]; snprintf(what, sizeof what, "Start again from day 1?"); say(p, F_BIG, 28, 65 * k, y, LEFT, WHITE, 1, "%s", what); say(p, F_TEXT, 15, 66 * k, y + 25 * k, LEFT, WHITE, .95f, "Your old island is put away, not deleted"); y += 82 * k;
        if (row(p, ROW_KEEP, x, y, I_BACK, "No, go back", "") || f->key == KEY_ESC || f->key == KEY_ENTER) did = ROW_KEEP; if (row(p, ROW_SURE, x, y + step, I_BOAT, "Yes, start again", "")) did = ROW_SURE; }
    else { if (row(p, ROW_PLAY, x, y, I_PLAY, !first ? "Resume" : begun ? "Continue" : "Play", first && begun ? day : "") || f->key == KEY_ENTER || (!start && live && f->key == KEY_ESC)) did = ROW_PLAY; y += step;
        if (begun) { if (row(p, ROW_NEW, x, y, I_BOAT, "New game", "")) did = ROW_NEW; y += step; }
        if (!start && c->made) { if (row(p, ROW_WORLDS, x, y, I_WORLDS, "Other islands", "")) did = ROW_WORLDS; y += step; }
        if (row(p, ROW_FULL, x, y, I_FULL, "Full screen", "")) did = ROW_FULL; y += step;
        if (row(p, ROW_QUIT, x, y, I_QUIT, "Quit", begun ? "Your game is saved" : "")) did = ROW_QUIT; }
    if (live && in > .5f && !(f->front && f->since < .5f)) switch (did) { case ROW_PLAY: u->tool = TOOL_NONE; p->d->go_on = 1; break; case ROW_NEW: u->tool = TOOL_SURE; break; case ROW_WORLDS: u->tool = TOOL_WORLDS; u->kind = s->world.kind; u->seed = s->world.seed; u->drawn = 0; p->d->go_on = 1; break; case ROW_KEEP: u->tool = start ? TOOL_NONE : TOOL_MENU; break; case ROW_SURE: u->tool = TOOL_NONE; p->d->fresh = 1; break; case ROW_FULL: p->d->full = 1; break; case ROW_QUIT: p->d->quit = 1; break; }
    p->a = a;
}

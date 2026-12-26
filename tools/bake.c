// Works out the first eight years of the world, so that a new game starts at once: writes assets/world.bin. With "check" it only looks whether the file still fits the rules in nations.c.
#include <stdio.h>
#include <stdlib.h>
#include "../src/nations.c"
int main(int argc, char **argv) {
    Start *w = calloc(1, sizeof *w), *old = calloc(1, sizeof *old); nations_start(&w->n, 1, 0); const int days = EARTH_YEARS * 365, step = DAYS_IN_ONE;
    for (int d = 0; d < days; d++) { const int left = days - d; if (left <= BEFORE * step && left % step == 0) EACH_N(n) { const int k = BEFORE - left / step; w->was[n][k] = nations_gdp(&w->n.of[n]); w->knew[n][k] = nations_skill(&w->n.of[n]); w->sold[n][k] = nations_sells(&w->n, n); w->guns[n][k] = (float)w->n.of[n].guns; } nations_day(&w->n); }
    const char *file = "assets/world.bin"; FILE *f;
    if (argc > 1) { f = fopen(file, "rb"); const int same = f && fread(old, sizeof *old, 1, f) == 1 && !memcmp(old, w, sizeof *w); printf(same ? "the baked world fits the rules\n" : "assets/world.bin is out of date: run make world\n"); return !same; }
    f = fopen(file, "wb"); if (!f || fwrite(w, sizeof *w, 1, f) != 1) return 1; fclose(f); printf("%s: %zu KB\n", file, sizeof *w / 1024); return 0;
}

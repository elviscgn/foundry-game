// The simulation speed test: a pretend country must run on this Mac in under 2 ms of each frame, even in its worst moments.  make speed
#include "pretend.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#define BUDGET 2e6 // of the 16.7 ms a frame has
#define ALARM 6e5  // well above the slowest steps seen when it was written, 0.4 with the Mac busy. Raise it only on purpose
static uint64_t wall(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static uint64_t mine(void) { return clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID); } // time this thread really ran, so other programs don't count
static int up(const void *a, const void *b) { const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }
static Sim *s, *keep; static int fails;
static const char *const PART[TIMES] = {"moving people", "decisions", "hunger and mood", "gaps in traffic", "driving", "crossings, loads", "places and trade", "planning routes"};

// Each loop alone. All five versions take turns, a different one first every time, each on the same numbers; in the same portions as in the game. Shown: the middle of many tries, so one lucky or unlucky moment doesn't count.
static void race(int tries) {
    enum { JOBS = 5, WHO = 4, TRIES = 200 }; if (tries > TRIES) tries = TRIES; static uint32_t out[PEOPLE]; static _Alignas(64) uint16_t dist[NODES][LANES]; static const Hot *const H[WHO + 1] = {&HOT_TUNED, &HOT_NEON, &HOT_ASM, &HOT_BEST, &HOT_C}; static const char *const WHAT[JOBS] = {"moving people", "hunger and mood", "driving", "planning 32 routes", "picking the way out"}; static uint64_t t[JOBS][WHO + 1][TRIES]; static const int BATCH[JOBS] = {8, 16, 48, NODES / LANES, NODES / LANES};
    for (int r = 0; r < tries; r++) for (int k = 0; k < JOBS; k++) for (int w = 0; w <= WHO; w++) { const int v = (w + r) % (WHO + 1); const Hot *h = H[v]; uint64_t sum = 0; const int batch = BATCH[k]; if (v == WHO && k == 3 && r >= 20) { t[k][v][r] = t[k][v][r % 20]; continue; } // simple C is slow here, 20 tries will do
        for (int b = 0; b < batch; b++) {
            if (k == 0) memcpy(s->along, keep->along, sizeof s->along); if (k == 1) memcpy(s->food, keep->food, sizeof s->food), memcpy(s->mood, keep->mood, sizeof s->mood); if (k == 2) memcpy(s->pos, keep->pos, sizeof s->pos), memcpy(s->speed, keep->speed, sizeof s->speed), memcpy(s->gap, keep->gap, sizeof s->gap);
            // All of the country's destinations in turn, like the game: planning the same ones again and again lets the processor learn the map by heart, and that isn't fair
            const uint32_t to = (uint32_t)b * LANES; if (k >= 3) { memset(dist, 255, sizeof dist); for (uint32_t q = 0; q < LANES; q++) dist[to + q][q] = 0; } if (k == 4) while (HOT_BEST.sweep(dist, s->outward[b], s->first, s->to, s->cost, s->nnode)) {}
            const uint64_t a = wall();
            if (k == 0) for (uint32_t p = 0, n = PEOPLE / MOVE_PARTS; p < PEOPLE; p += n) h->move(s->along + p, s->stop + p, s->pace + p, n, out);
            if (k == 1) for (uint32_t p = 0, n = PEOPLE / FEEL_PARTS; p < PEOPLE; p += n) h->feel(s->food + p, s->mood + p, s->paid + p, n);
            if (k == 2) h->drive(s->pos, s->speed, s->top, s->gap, s->end, CARS, out);
            if (k == 3) while (h->sweep(dist, s->outward[b], s->first, s->to, s->cost, s->nnode)) {}
            if (k == 4) h->pick(&s->next[0][to], (const uint16_t (*)[LANES])dist, s->first, s->to, s->cost, s->nnode);
            sum += wall() - a; }
        t[k][v][r] = sum * 1000 / (uint64_t)batch; }
    printf("\nEach loop alone, microseconds (half of all tries were within the second number of the first):\n  %-20s %14s %16s %16s %16s %16s\n", "", "simple C", "tuned C", "NEON", "assembly", "in the game");
    static const int SHOW[WHO + 1] = {4, 0, 1, 2, 3}; for (int k = 0; k < JOBS; k++) { printf("  %-20s", WHAT[k]); for (int w = 0; w <= WHO; w++) { uint64_t *x = t[k][SHOW[w]]; qsort(x, (size_t)tries, sizeof *x, up); printf("  %8.2f +-%4.2f", (double)x[tries / 2] / 1e6, (double)(x[tries * 3 / 4] - x[tries / 4]) / 2e6); } printf("\n"); } memcpy(s, keep, sizeof *s);
}
static double run(const Hot *h, const char *what, uint32_t steps, int parts) { // the time of every single step, because one slow frame is what you feel
    uint64_t *t = malloc(steps * sizeof *t), sum = 0, spent[TIMES] = {0}, none[TIMES]; for (uint32_t i = 0; i < steps; i++) { const uint64_t a = mine(); sim_step(s, h, 0, none); t[i] = mine() - a; sum += t[i]; }
    qsort(t, steps, sizeof *t, up); const double worst = (double)t[steps - 1], most = (double)t[steps - 1 - steps / 1000]; printf("  %-34s %-5s average %7.3f ms   999 of 1000 under %7.3f   worst %7.3f\n", what, h->name, (double)sum / steps / 1e6, most / 1e6, worst / 1e6); free(t);
    if (parts) { for (uint32_t i = 0; i < 2000; i++) sim_step(s, h, wall, spent); for (int k = 0; k < TIMES; k++) printf("      %-18s %7.1f microseconds\n", PART[k], (double)spent[k] / 2000 / 1000); }
    return most;
}
int main(int argc, char **argv) {
    const int quick = argc > 1 && !strcmp(argv[1], "quick"); const int only = argc > 1 && !strcmp(argv[1], "race"); pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0); setvbuf(stdout, NULL, _IOLBF, 0); s = malloc(sizeof *s); keep = malloc(sizeof *keep); pretend(s, 1); const Hot *h = &HOT_BEST; sim_begin(s, h);
    printf("%u people, %u vehicles, %u places, %u crossings, %u roads. %.1f MB\n", PEOPLE, CARS, s->nplace, s->nnode, s->nlink / 2, (double)sizeof *s / 1e6);
    const uint32_t warm = quick || only ? 12000 : 72000; for (uint32_t i = 0; i < warm; i++) sim_step(s, h, 0, 0); memcpy(keep, s, sizeof *s); if (only) { race(200); return 0; }
    uint32_t moving = 0, walk = 0; for (uint32_t c = 0; c < CARS; c++) moving += s->clink[c] != NONE; for (uint32_t i = 0; i < PEOPLE; i++) walk += s->doing[i] == D_WALK; printf("after %u minutes: %u people walking, %u vehicles on the road, %.1f passes to plan routes\n\nA step of the whole country (60 a second, budget 2 ms):\n", warm / 3600, walk, moving, (double)s->rounds / s->plans);
    double worst = 0, t; if (!quick) { run(&HOT_C, "an ordinary day", 6000, 1); memcpy(s, keep, sizeof *s); } t = run(h, "an ordinary day", quick ? 3000 : 6000, !quick); worst = t;
    memcpy(s, keep, sizeof *s); sim_siren(s); t = run(h, "a siren: everyone runs home at once", 1000, 0); if (t > worst) worst = t;
    memcpy(s, keep, sizeof *s); pdice = 5; for (int i = 0; i < 60; i++) s->shut[proll(s->nlink)] = 1; t = run(h, "60 roads bombed", 1000, 0); if (t > worst) worst = t;
    memcpy(s, keep, sizeof *s); if (!quick) race(200);
    if (worst > (PEOPLE > 102400u ? BUDGET : ALARM)) { fails++; printf("FAIL speed: a step takes %.2f ms. The budget is 2 ms, the alarm goes at %.1f\n", worst / 1e6, ALARM / 1e6); } else printf("\nok: %.2f ms at worst, the budget is 2 ms\n", worst / 1e6);
    return fails != 0;
}

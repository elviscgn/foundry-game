// The simulation speed test: a pretend country must run on this Mac in under 2 ms of each frame, even in its worst moments.  make speed
#include "pretend.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#define BUDGET 2e6 // of the 16.7 ms a frame has
#define ALARM 6e5  // about three times what it took when it was written. Raise it only on purpose
static uint64_t wall(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static uint64_t mine(void) { return clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID); } // time this thread really ran, so other programs don't count
static int up(const void *a, const void *b) { const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }
static Sim *s, *keep; static int fails;
static const char *const PART[TIMES] = {"moving people", "decisions", "hunger and mood", "gaps in traffic", "driving", "crossings, loads", "places and trade", "planning routes"};

static void race(void) { // each loop alone, on the same numbers, the best of many tries
    static uint32_t out[PEOPLE]; static uint16_t dist[NODES][LANES]; const Hot *H[3] = {&HOT_C, &HOT_NEON, &HOT_ASM}; const char *const WHAT[5] = {"move everyone", "hunger and mood", "drive", "plan 32 routes", "pick ways out"}; double t[5][3];
    for (int h = 0; h < 3; h++) for (int k = 0; k < 5; k++) { uint64_t best = ~0ull; for (int r = 0; r < (h || k != 3 ? 300 : 40); r++) {
            if (k == 0 && r % 50 == 0) memcpy(s, keep, sizeof *s); if (k == 1 && r == 0) memcpy(s, keep, sizeof *s); if (k == 2) memcpy(s->pos, keep->pos, sizeof s->pos), memcpy(s->speed, keep->speed, sizeof s->speed);
            if (k == 3) { memset(dist, 255, sizeof dist); for (uint32_t q = 0; q < LANES; q++) dist[320 + q][q] = 0; }
            const uint64_t a = wall(); if (k == 0) H[h]->move(s->along, s->stop, s->pace, PEOPLE, out); if (k == 1) H[h]->feel(s->food, s->mood, s->paid, PEOPLE); if (k == 2) H[h]->drive(s->pos, s->speed, s->top, s->gap, s->end, CARS, out);
            if (k == 3) while (H[h]->sweep(dist, s->outward[320 / LANES], s->first, s->to, s->cost, s->nnode)) {} if (k == 4) H[h]->pick(&s->next[0][0], (const uint16_t (*)[LANES])dist, s->first, s->to, s->cost, s->nnode);
            const uint64_t b = wall() - a; if (b < best) best = b; } t[k][h] = (double)best / 1000; }
    printf("\nEach loop alone, microseconds:   C    NEON     asm\n"); for (int k = 0; k < 5; k++) printf("  %-22s %8.1f %7.1f %7.1f   %.1fx\n", WHAT[k], t[k][0], t[k][1], t[k][2], t[k][0] / (t[k][1] < t[k][2] ? t[k][1] : t[k][2])); memcpy(s, keep, sizeof *s);
}
static double run(const Hot *h, const char *what, uint32_t steps, int parts) { // the time of every single step, because one slow frame is what you feel
    uint64_t *t = malloc(steps * sizeof *t), sum = 0, spent[TIMES] = {0}, none[TIMES]; for (uint32_t i = 0; i < steps; i++) { const uint64_t a = mine(); sim_step(s, h, 0, none); t[i] = mine() - a; sum += t[i]; }
    qsort(t, steps, sizeof *t, up); const double worst = (double)t[steps - 1], most = (double)t[steps - 1 - steps / 1000]; printf("  %-34s %-5s average %7.3f ms   999 of 1000 under %7.3f   worst %7.3f\n", what, h->name, (double)sum / steps / 1e6, most / 1e6, worst / 1e6); free(t);
    if (parts) { for (uint32_t i = 0; i < 2000; i++) sim_step(s, h, wall, spent); for (int k = 0; k < TIMES; k++) printf("      %-18s %7.1f microseconds\n", PART[k], (double)spent[k] / 2000 / 1000); }
    return most;
}
int main(int argc, char **argv) {
    const int quick = argc > 1 && !strcmp(argv[1], "quick"); pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0); setvbuf(stdout, NULL, _IOLBF, 0); s = malloc(sizeof *s); keep = malloc(sizeof *keep); pretend(s, 1); const Hot *h = &HOT_BEST; sim_begin(s, h);
    printf("%u people, %u vehicles, %u places, %u crossings, %u roads. %.1f MB\n", PEOPLE, CARS, s->nplace, s->nnode, s->nlink / 2, (double)sizeof *s / 1e6);
    const uint32_t warm = quick ? 12000 : 72000; for (uint32_t i = 0; i < warm; i++) sim_step(s, h, 0, 0); memcpy(keep, s, sizeof *s);
    uint32_t moving = 0, walk = 0; for (uint32_t c = 0; c < CARS; c++) moving += s->clink[c] != NONE; for (uint32_t i = 0; i < PEOPLE; i++) walk += s->doing[i] == D_WALK; printf("after %u minutes: %u people walking, %u vehicles on the road, %.1f passes to plan routes\n\nA step of the whole country (60 a second, budget 2 ms):\n", warm / 3600, walk, moving, (double)s->rounds / s->plans);
    double worst = 0, t; if (!quick) { run(&HOT_C, "an ordinary day", 6000, 1); memcpy(s, keep, sizeof *s); } t = run(h, "an ordinary day", quick ? 3000 : 6000, !quick); worst = t;
    memcpy(s, keep, sizeof *s); sim_siren(s); t = run(h, "a siren: everyone runs home at once", 1000, 0); if (t > worst) worst = t;
    memcpy(s, keep, sizeof *s); pdice = 5; for (int i = 0; i < 60; i++) s->shut[proll(s->nlink)] = 1; t = run(h, "60 roads bombed", 1000, 0); if (t > worst) worst = t;
    memcpy(s, keep, sizeof *s); if (!quick) race();
    if (worst > (PEOPLE > 102400u ? BUDGET : ALARM)) { fails++; printf("FAIL speed: a step takes %.2f ms. The budget is 2 ms, the alarm goes at %.1f\n", worst / 1e6, ALARM / 1e6); } else printf("\nok: %.2f ms at worst, the budget is 2 ms\n", worst / 1e6);
    return fails != 0;
}

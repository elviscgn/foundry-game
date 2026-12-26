// You, on foot at the front: a rifle, a wall of sandbags, and soldiers who shoot back.
// Nothing of it is saved. Whoever quits in the middle is back above the island the next time.
#pragma once
#include <stdint.h>
#define GUN_EVERY 24      // ticks between two shots while you hold the mouse
#define GUN_ROUNDS 15
#define GUN_LOADS 190     // ticks to put in new ones
#define GUN_FAR 150.f     // how far you can hit
#define GUN_REST (15 * 120) // ticks until you may go back after you were carried off
#define GUN_SLOW .2f      // an hour of fighting does this much while you are down there, so that you have time to matter
#define GUN_LIES (4 * 120)  // how long whoever you hit lies there, before another one runs up
#define DOWNED 24
#define FOES 600
typedef struct { int id; float x, y, z, tall, wide; int fires; } Foe;             // an enemy you can hit. fires: he is shooting
typedef struct { int id; uint32_t at; float x, y, z, turn; } Downed;              // whom you hit, when, and where he fell
typedef struct {
    uint32_t on, mode, shots, hits, heads, men, rounds, load, next, spared, over, back, ndown; // mode: the stage the war was in. load: ticks until the rifle is ready. next: the tick of the next shot. spared: ticks since you were hit. back: the tick from which you may return
    float health, duck, kick, hurt, wall, wx, wz, wturn; uint32_t hit_at, head_at, hurts, dry; // duck: 0 to 1. wall: where on the way across the land your sandbags stand
    float spot[3]; uint32_t spot_at, spot_man;                                    // where your last shot went in
    Downed down[DOWNED];
} Gunner;
#define DUCKED .74f      // how much lower your eyes are when you duck

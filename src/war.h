// The war on your own land: a fleet comes, lies offshore for some days, lands on a beach, and both armies push. Plain numbers only, because all of this is saved.
#pragma once
#include <stdint.h>
enum { WAR_NONE, WAR_SAILS, WAR_WAITS, WAR_FIGHT, WAR_HELD }; // the fleet is on its way, lies off the beach, the armies fight, they hold the land
enum { AREA_TOWN, AREA_NORTH, AREA_SOUTH, AREAS };             // the parts of your country. The town around the port can't fall
enum { OURS, THEIRS };
#define GROUND 300.f          // they are back in the sea at this much, and the land is theirs at 0
#define WAR_SAIL_DAYS 2
#define WAR_WAIT_DAYS 3
#define WAR_HOLD_DAYS 20      // so long they can pay for an army on foreign land
#define MAN_COST 25000        // cents: boots, a rifle and two weeks of drill
#define MAN_WAGE 1800         // cents a day
#define GUN_MACH 1000         // kilos of machines in one big gun
#define GUN_STEEL 1000
#define GUN_FIRE 50.f         // one does as much as so many soldiers
#define MAN_SHOOTS .9f        // kilos of ammunition in a day of fighting
#define GUN_SHOOTS 900.f
#define MAN_EATS 2.4f         // kilos of cans in a day of fighting: the wounded need more. Half of it while they wait
#define AT_HOME_EDGE 1.25f    // you know every wall and every path
#define WAR_CARRY 500.f       // kilos an hour from the port to the beach on foot and by cart
#define WAR_ROAD 3.f          // times as much with a road or track of yours to that part of the country
#define WAR_PAST 60
#define WAR_TAKES .03 // of your treasury, every day that they hold your land
enum { UNIT_SQUAD, UNIT_GUN, UNIT_SHIP };
#define UNITS 144
typedef struct { float x, y, z, turn; uint32_t kind, side; int id, front; float deep; } Unit; // someone you can see and click. front: in the first row, or a ship under way
typedef struct {
    uint32_t stage, who, area, why, since, until, next, dice; // since, until: ticks of this stage. next: when somebody may come again
    float ground, men[2], guns[2], ammo[2], food[2], came[2]; // [OURS], [THEIRS]. ammo, food: kilos at the beach. came: soldiers and guns they landed with
    float new_men, new_guns, reserve, hit[2], dead[2];        // new: in training, or on the way. reserve: days of supplies their ships can still bring. hit: what each side did in the last hour
    int32_t spent, back, last_spent, won, fallen, bought_off; // dollars this war has cost you, what it brought back, and how many went which way
    uint32_t again, npast; float past[WAR_PAST];              // again: you are taking it back. past: ground, every second hour
    uint32_t spare[16];
} Siege;

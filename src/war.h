// The war on your own land. You make an enemy, its fleet comes, both armies fight on the beach, and the stronger one pushes the other away. Plain numbers only, because all of this is saved.
#pragma once
#include <stdint.h>
enum { WAR_NONE, WAR_SAILS, WAR_WAITS, WAR_FIGHT, WAR_HELD, WAR_LEAVES }; // the fleet is on its way, lies off the beach, the armies fight, they hold the land, they run back to their boats
enum { AREA_TOWN, AREA_NORTH, AREA_SOUTH, AREAS };             // the parts of your country. The town around the port can't fall
enum { OURS, THEIRS };
#define GROUND 300.f          // how far the front can go: here the land is all yours, and at 0 it is all theirs
#define WAR_SAIL_DAYS 2
#define WAR_WAIT_DAYS 3
#define WAR_LEAVE_DAYS 2
#define WAR_LANDING 8         // hours until they are off their boats and up at the front
#define WAR_MARCH 20          // hours from the town to the front
#define ITEM 100 // the game counts in kilos, the player in items: one is a crate of 100 kilos. Nobody ever reads a weight
#define MAN_COST 45000        // cents: a rifle, clothes, and learning to use it. What he shoots is an item of its own
#define AMMO_MAN .3f          // kilos of ammunition a soldier shoots in an hour of fighting
#define AMMO_GUN 8.f          // and a big gun
#define AMMO_LOAD 10          // and what you put into your own rifle each time
#define AMMO_DRY .35f         // an army without any fights this well
#define AMMO_HOURS 125        // to win all the land takes about so long for an army a little stronger than theirs (measured), and half of it half
typedef struct { uint32_t on; float part; } Arms; // on: this world counts ammunition. part: the bit of a kilo that is still to be paid
#define GUN_MACH 1000         // kilos of machines in one big gun
#define GUN_STEEL 1000
#define GUN_FIRE 50.f         // one is as strong as so many soldiers
#define WAR_NORTH -120.f      // where the town ends and the north begins, in metres along the shore from the port
#define WAR_SOUTH 150.f
enum { UNIT_SQUAD, UNIT_GUN, UNIT_SHIP };
#define SQUADS 44             // so many groups of soldiers can be seen on each side
#define SQUAD 90.f            // so many soldiers are in one, at least
#define GUNS_SEEN 24
#define UNITS 200
typedef struct { float x, y, z, turn; uint32_t kind, side; int id, front; float deep; } Unit; // someone you can see and click. front: with a flag, or a ship under way
typedef struct { uint32_t since; float men, guns; } March; // who runs from the town to the front, and since when. Nobody: an empty place
#define MARCHES 5
typedef struct {
    uint32_t stage, who, area, why, since, until, next, dice; // since, until: ticks of this stage. next: when an enemy looks at you again
    float ground, men[2], guns[2], old_a[4], came[2];         // [OURS], [THEIRS]: who is at the front. came: soldiers and guns they landed with. old: what older saves have here
    float new_men, new_guns, move, old_b[2], dead[2];         // new: they leave the town within the hour. move: how far the front went in the last hour
    int32_t spent, old_c, last_spent, won, fallen, old_d;     // dollars this war has cost you, and how many went which way
    uint32_t again, old_e; float old_f[60];                   // again: the front is at the edge of the area, because they have it all or you are taking it back
    March march[MARCHES]; uint32_t spare;
} Siege;
typedef struct { Pt at, n; float line, bent; int on; } Front; // where the armies meet: `line` metres from `at` in the direction n, which looks at them. What lies beyond is theirs while it is on. bent: how much the ends of the line curve back
#define WAR_CURVE .012f
#define WAR_DEEP 220.f        // metres from the edge of the area to where they are beaten when you take it back

// Bombers. While there is a war their planes come over every other day, say a day before where they fly to, and drop their bombs there. What is hit stands still until your people have mended it.
enum { PLACE_PORT = WORKS + PLANTS, PLACE_TRACK, HURTS }; // what bombs can hit: a building, by its number, then the power plants, then the port and the track
#define RAID_WARN DAY         // so long before you know where they fly to
#define RAID_SHOOTS 300       // ticks before the bombs fall: here your guns open fire, and it is settled who gets through
#define RAID_FAST 95.f        // metres in a second
#define RAID_FAR 1500.f       // metres out at sea where you see them first
#define RAID_HIGH 72.f
#define RAID_STAYS 3000       // ticks until they are out of sight again
#define BOMB_HOURS 6.f        // one plane's bombs take so long to mend
#define BOMB_MOST 48.f
#define WAR_PARTS 4           // what can go into something of the army: machines, steel, cement, ammunition
#define AIR_MACH 600          // kilos of machines in one anti-air gun
#define AIR_STEEL 400
#define AIR_AMMO 200          // and of ammunition
#define PLANES 10
typedef struct {
    uint32_t on, next, at, target, turned, dice;     // on: this war has planes. next: when they choose again. at: the tick when the bombs fall, 0: nobody is coming. turned: the tick when they were called back
    uint32_t planes, early, down;                    // in this raid: how many, how many are shot down before they drop anything, and in all
    uint32_t came, left, raids, shot, hits;          // of this war: planes they had and still have, raids, planes you shot down, raids that hit something
    float guns, new_guns, old_a;                     // your anti-air guns, and those on the way. Each stops one bomber in every raid, wherever it flies
    uint32_t old_b[3], first;                        // first: 1 + what you want mended first
    float hurt[HURTS], x, z;                         // hours of work until it runs again. x, z: where the track is broken, or will be
    uint32_t spare[16];
} Raid;
enum { UNIT_AIRGUN = 3, UNIT_BOMBER };
#define STANDS 16 // so many of your guns can be seen
#define FLYERS 32 // anti-air guns and bombers you can see

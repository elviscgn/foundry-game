// The country you run: money, fish, bread, the fishery, its lorries and the ship. Plain numbers only, because all of this is saved.
#pragma once
#include <stdint.h>
#define DAY 3600     // ticks in a day: 30 seconds
#define HOUR 150
#define BOATS 6      // as many as there are berths
#define SHOALS 4
#define WORKS 24     // everything you build that makes something
#define HOUSEHOLD 40 // people who come with every new house: poor and crowded
#define PEOPLE_A_JOB 16 // so many live from one job in what you built
#define HUNGRY .12f // nobody moves to a town that is hungrier than this
#define RISES 420 // ticks until a house stands
enum { GROW_YES, GROW_NO_WORK, GROW_HUNGRY, GROW_FULL };
#define HOMES 480    // room for houses in the home town
#define VILLAGES 11  // on Zanzibar
#define ZONES 4
#define LORRIES 64
#define ROADS 40     // roads you drew
#define ROADP 240    // points along one, 4 m apart
#define LOOPP 3600   // points along the round trip of a lorry, 2 m apart

// What you can tell your country to do. The buttons send these, recordings keep them, and nothing else changes the country.
enum { DO_NOTHING, DO_SPEED, DO_CRANE, DO_BOAT, DO_CANNERY, DO_ROAD, DO_BIGGER, DO_SEND, DO_SHORT, DO_STORE, DO_TAKE, DO_BUY, DO_MILL, DO_MORE, DO_FARM, DO_SEEN, DO_GENERATOR, DO_SOLAR, DO_LINE, DO_ZONE, DO_LOOKED, DO_RAIL, DO_KILN, DO_SCHOOL, DO_FORGE, DO_LEVEL, DO_BID, DO_UNBID, DO_DRAW, DO_UNROAD, DO_RAIL_LINK, DO_TRACK, DO_UNTRACK, DO_MEN, DO_GUNS, DO_RETAKE, DO_READY, DO_SEND_HOME, DO_AIR, DO_MEND, DO_JOIN, DO_AMMO, DO_SHELLS, DO_BASE, DO_MOVE };
enum { T_FISHERY, T_BIGGER, T_FARM, T_MILL, T_ZONE, T_BOAT, T_GENERATOR, T_SOLAR, T_LINE, T_ROAD, T_CRANE, T_RAIL, T_KILN, T_SCHOOL, T_FORGE, T_SHELLS, T_BASE, TRAY }; // the cards of the Build menu, and their bits in Play.open
typedef struct { uint32_t what, who; float x, z, u, v; } Order;

enum { IDLE, READY, LEAVING, SAILING, FISHING, HOMEWARD, DOCKING, UNLOADING }; // a boat
typedef struct { uint8_t on, doing, shoal, fresh; float x, z, turn, speed; int32_t fish, wait; } Boat; // fresh: just bought, still on its way in
typedef struct { float x, z; int32_t fish, most; } Shoal;
enum { SMALL = 1, BIG, STORE, MILL, FARM, KILN, SCHOOL, FORGE, SHELLS, BASE }; // BASE: where your army lives. No trucks, no power and nothing made. SHELLS: the ammo factory, steel and copper in, ammunition out. SCHOOL: no trucks and no power, only teachers. FORGE: the machine works, steel and copper in, machines out. // KILN: the cement works, which digs its own limestone, so like the farm it only sends out. the size of a fishery, or it is the warehouse or the steel mill. In the mill raw is ore and fuel, and cans is steel. On the farm cans is wheat
typedef struct { uint8_t on, size, linked, short_of; float x, z, turn, y; int32_t raw, cans, coming, rise, made; } Works; // short_of: 1 fish, 2 people, 3 money, 4 room, 5 power, 6 staff, 7 the enemy, 8 bombs. coming: fish on its way here. rise: ticks until it is built
enum { AT_WORKS, TO_PORT, AT_PORT, TO_WORKS };
typedef struct { uint8_t on, doing, works, spare; float at, speed; int32_t raw, cans, space, wait; } Lorry; // at: metres along the round trip. space: how much fish it has been promised at the harbour
typedef struct { uint8_t on, road, rows, spare; float x, z, dx, dz; uint32_t plots; } Zone; // a street for factories only. x, z: where it starts. d: which way it runs. rows: pairs of plots along it. plots: a bit for each one that fits, both sides of row 0 first. road: the street itself, in road[]
enum { ROAD_JOINED = 1, ROAD_DRAWN = 2 }; // what joined says: it is no loose end, and your own hand drew it
typedef struct { uint8_t works, joined; uint16_t n; float x[ROADP], z[ROADP]; } Road;
enum { AWAY, ARRIVING, AT_QUAY, DEPARTING };
typedef struct { uint8_t doing, crane, spare[2]; int32_t t, cans, wheat, box, hold; int64_t paid; } Ship; // box: what hangs on the rope, below zero is wheat coming ashore. hold: ticks until the next box. crane: 0 while it is still the old wooden derrick, then the seconds left to build it, plus 1. spare: for what orders bring and take, the good plus 1, and the order plus 1

enum { NEWS_NONE, NEWS_LANDED, NEWS_PAID, NEWS_WHEAT, NEWS_STORM_SOON, NEWS_STORM, NEWS_CALM, NEWS_BOOM, NEWS_SLUMP, NEWS_HUNGRY, NEWS_STRIKE, NEWS_FED, NEWS_THIN, NEWS_BROKE, NEWS_BUILT, NEWS_ROAD, NEWS_POOR, NEWS_FULL, NEWS_CHOICE, NEWS_CRANE, NEWS_PASSED, NEWS_BOAT, NEWS_GROWN, NEWS_TAKEN, NEWS_BOUGHT, NEWS_LANDED_IN, NEWS_SUNK, NEWS_DONE, NEWS_LATE, NEWS_MORE, NEWS_WALKED, NEWS_PLANT, NEWS_LINE, NEWS_OPEN, NEWS_ZONE, NEWS_LIGHT, NEWS_TRAIN, NEWS_BLOCK, NEWS_SKILL, NEWS_LEVEL, NEWS_FILLED, NEWS_UNROAD, NEWS_WAR, NEWS_FOE, NEWS_THANKS, NEWS_PEACE, NEWS_FLEET, NEWS_ANCHOR, NEWS_LANDS, NEWS_WAR_WON, NEWS_FALLEN, NEWS_THEY_LEFT, NEWS_NOTHING, NEWS_DARED, NEWS_RAID, NEWS_BOMBED, NEWS_MISSED, NEWS_MENDED, NEWS_LAST_PLANE };
enum { AIM_FISHERY, AIM_POWER, AIM_LINE, AIM_ROAD, AIM_CANS, AIM_SHIP, AIM_MORE, AIM_FARM, AIM_BOAT, AIM_BIGGER, AIM_CRANE, AIM_SELL, AIM_ORDER, AIM_BUY, AIM_MILL, AIM_START, AIM_LIGHT, AIM_TRAIN, AIM_KILN, AIM_SCHOOL, AIM_FORGE, AIMS }; // what to do next, one thing at a time
enum { STEP_NONE, STEP_WAIT, STEP_BUY, STEP_STEEL, STEP_ORE, STEP_FUEL, STEP_FISHERY, STEP_ROAD, STEP_POWER }; // what an order needs from you now
#define SELL_AIM 10000000 // cents sold abroad: the first big goal

// All money is in cents, all goods in kilograms.
typedef struct {
    uint32_t made, tick, speed; int64_t cash, pocket, abroad; // yours, the people's, the rest of the world's. Together they never change
    int32_t raw, cans, wheat; // what lies at the harbour
    double fish_price, bread_price, can_price; float hunger; uint8_t strike, unused[3]; int32_t storm; // storm: above zero, ticks until one; below zero, ticks it still lasts
    int32_t boom; float boom_by; uint32_t news, news_n; float makes; // makes: what your boats and factories add in a day, in cents, over the last days. It sits where version 7 had a hole, so old saves still fit
    int64_t news_what; uint32_t news_at;
    Boat boat[BOATS]; Shoal shoal[SHOALS]; Works works[WORKS]; Lorry lorry[LORRIES]; Ship ship; uint32_t nroad, nlaid; uint8_t laid[ROADS + WORKS]; // the order things were built in: works, CRANE_LAID, 100 + the number of a road
    // Counted for ever, for the tests and the aims. Fish and wheat never appear or vanish without a line here.
    int64_t landed, eaten, rotted, canned, tinned, shipped, bought, baked, caught_small, sold;
    int64_t today[2], day[2]; // money in and out, without what you build: today so far, and the last whole day
    Road road[ROADS]; Zone zone[ZONES];
    uint32_t open, fresh; // which cards the Build menu shows, a bit each, and which of them you haven't looked at
} Play;

// Food for the villages. Lorries bring fish from the harbour to the warehouse, and each village has a van that fetches its share there.
enum { AT_STORE, TO_VILLAGE, AT_VILLAGE, TO_STORE };
enum { L_SOLD, L_FOOD, L_TAX, L_BACK, L_BUILD, L_ROAD, L_WAGES, L_FUEL, L_GOODS, L_COUNTRY, L_FINES, LINES_OF }; // where money comes from, and from L_BUILD on where it goes
#define LEDGER_DAYS 30
#define PURSE 160 // four a day: forty days
typedef struct { uint32_t first, day, n, last; float cash[PURSE], sum[LEDGER_DAYS][LINES_OF]; int64_t all[LINES_OF]; } Ledger; // the treasury's own book, dollars by day and cents for ever. first, day: counted from 1. last: the quarter of a day that was written down last
#define FLOWS 8
typedef struct { int32_t seen[WORKS]; float made[FLOWS][WORKS]; uint32_t n, last; } Flow; // what every building made in the last eight half days, kilos. -1: it was not there yet. Fish comes in waves, so one day says little. seen: its counter at the last look
typedef struct { uint8_t doing, fed, spare[2]; float at, speed; int32_t fish, wait; } Van; // fed: it has been there at least once
typedef struct { Van van[VILLAGES]; int32_t stock[VILLAGES]; float hunger[VILLAGES]; int32_t own, bread, quay, grown; float growing; uint32_t stands[HOMES / 32]; uint16_t order[HOMES], after[HOMES]; int32_t blocks; float skill; int32_t village, round, spare[8]; } Food; // round: how many blocks stood when every house was one. The next ones are towers in their place
// village: 1 when the game began with a few huts, 0 in a game from when the town was there already. skill: how much of your country went to school, 0 to 1. blocks: how many houses are apartment blocks now, the oldest first. order: the houses as they went up, after: how much you had built by then. // stock: fish that lies in each village. own: of the wheat at the harbour, what your farm grew: nobody abroad is paid for it. bread: all it ever gave the bakeries. quay: all it ever put on the quay for orders

// Worked out again after loading: the way every lorry drives, from the fishery to the harbour and back, as one closed line.
typedef struct { int n; float len, port; float x[LOOPP], z[LOOPP], y[LOOPP], v[LOOPP]; } Loop; // port: where along it the fish is loaded. v: how fast a lorry may go there
typedef struct { float x, y, z; int64_t cents; uint32_t at; } Pop; // money you can see

#define COST_CANNERY 3000000 // its lorries come by themselves
#define CASH_FIRST 6600000 // what you start with: enough for the first fishery, its power and a road to the port
#define COST_STORE 600000
#define COST_FARM 1500000
#define COST_KILN 4800000
#define KILN_DAY 24000 // kilos of cement in a day with power
#define WAGE 1400.f      // cents a day, for everyone who works for you
#define WAGE_IDLE .35f   // the part of it they get while there is nothing to do
#define KILN_FUEL .25f // kilos of fuel burned for one of cement
#define KILN_FULL 60000 // with this much on the quay it waits
#define BLOCK_TAKES 6000 // kilos of cement in one apartment block
#define BLOCKS_FIRST 140 // from here on the town only builds higher while work is left undone
#define BLOCK_MORE 160 // people more than the house that stood there
#define COST_SCHOOL 4000000
#define SCHOOL_SEATS 6000 // people one school is enough for
#define SCHOOL_GIVES .5f  // so much more every factory makes once everyone went to school
#define SCHOOL_AIM 1500000 // cents sold abroad before a school makes sense: every harder building waits for skills
#define COST_FORGE 16000000
enum { LEVEL_OK, LEVEL_GONE, LEVEL_TOP, LEVEL_SCHOOL, LEVEL_MONEY }; // what play_level_why() says
#define LEVELS_MOST 10
#define LEVEL_MORE .6f      // of what it wants at first: every level takes so much more power and people
#define LEVEL_BETTER .12f   // and it also gets better at it: every level adds more than the one before, so a big factory makes far more with each worker. That is what makes a country rich
#define LEVEL_DEARER 1.7    // times what the level before it cost
#define LEVEL_SKILL 3       // up to here anyone can do it. Every level after that takes another tenth of the country in school
#define FLEET (WORKS + PLANTS) // all your fishing boats together, counted after the buildings and the power plants
#define LEVEL_HOURS 10      // times the level: building goes on while it works
#define KILN_SKILL .05f   // how much of the country must have been to school before you can build it
#define MILL_SKILL .1f
#define FORGE_SKILL .3f
#define FORGE_HOUR 160    // kilos of machines in an hour, without skill
#define FORGE_STEEL 2     // kilos of steel in one of machines
#define FORGE_COPPER 1
#define FORGE_MIX (FORGE_STEEL + FORGE_COPPER)
#define FORGE_ROOM 60000  // of steel and copper in its yard, and in that of the ammo factory
#define COST_SHELLS 14000000
#define SHELLS_SKILL .2f
#define SHELLS_HOUR 320   // kilos of ammunition in an hour, without skill: half of it is steel, half copper
#define COST_BASE 6000000
static inline int on_foot(int size) { return size == SCHOOL || size == BASE; } // no trucks and no trains: people walk there
static inline int is_shop(int size) { return size == FORGE || size == SHELLS; } // both turn steel and copper into something better, each in its own mix
static inline int shop_part(int size, int i) { return size == FORGE ? i ? FORGE_COPPER : FORGE_STEEL : 1; } // i: 0 steel, 1 copper
static inline int shop_mix(int size) { return shop_part(size, 0) + shop_part(size, 1); }
static inline int shop_out(int size) { return size == FORGE ? 1 : 2; } // kilos that one mix gives
#define shop_good(size) ((size) == FORGE ? G_MACH : G_AMMO)
static inline int only_sends(int size) { return size == FARM || size == KILN || size == SCHOOL || size == BASE; } // makes its goods from its own land: trucks bring it nothing
#define FARM_DAY 8400 // kilos of wheat in a day with power: your people eat about an eighth, the rest is sold
#define FARM_FULL 40000 // with this much on the quay and bread for days, the farm rests
#define COST_BIGGER 6500000
#define QUAY (FLEET + 1) // and your port. With every level its crane lifts more at once
#define CRANE_LAID 99
#define COST_CRANE 4800000
#define COST_BOAT 2200000
#define COST_ROAD 6000 // for a metre
#define COST_STREET 12000 // the same for an industrial street, with its plots levelled
#define STEEL_SHARE .65 // of what the world pays for steel, when nobody has ordered it
#define ZONE_KEEPS 2000000 // cents the mills leave in the treasury when they buy ore
#define HANDS_IN 8 // one in so many people can work in what you built
#define COST_COUNTRY 206000 // a day: teachers, nurses, the harbour, your own house
#define PORT_CRANE 90     // ticks for one box with a crane
#define ROPE_BUYS 12000   // kilos of steel's worth of ore and fuel that your mills order at once while the port loads by hand
#define CRANE_BUYS 140000 // and with a crane
#define BOX_BIG 5000 // ore, fuel, steel and wheat hang in bigger boxes than cans
#define SHIP_IN 2400 // ticks for a ship to sail in, or out
#define WHEAT_LOAD 20000 // comes by ship before the bread runs out
#define LOOSE 255 // in the place of an order: this box is for nobody in particular
#define WHEAT_SELL 34 // a kilo of your own that is over
#define WHEAT_COST 35 // a kilo, paid abroad as the bread is sold
#define HOLD 8000 // what a new boat brings home. Bigger ones bring more: play_hold()
#define BOAT_A_DAY 3800 // what one boat lands in a day, there and back again
#define LOAD 8000 // what a lorry carries: one boat full
#define CLOVES 16500 // an hour: what cloves and visitors bring the people
#define PEOPLE_EAT 0.42f // kilograms a day
#define FISH_A_DAY(people) ((people) * PEOPLE_EAT * .667f * .6f) // the fish in what they buy from you, and they buy it canned: their own small boats catch a third of all they eat, and bread is the rest
#define CANS_A_DAY(people) (FISH_A_DAY(people) * CAN_FROM) // the same in cans
#define BOAT_VIEW 110 // how near the camera comes to a boat you pick
#define CAN_FROM .6f // kilos of cans out of a kilo of fish
#define KEEP_DAYS 3.4f // so many days of cans stay at the port for the people before a ship takes any by itself
#define BREAD_MOST .9f // bread alone nearly fills them: a country without a fishery gets by, but nobody lives well on it

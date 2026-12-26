// The other 47 countries: what they make, eat, sell, buy and fight over. Plain numbers only, because all of this is saved. The rules were tuned in tools/world.c.
#pragma once
#include <stdint.h>
enum { G_FISH, G_CAN, G_WHEAT, G_BREAD, G_FUEL, G_CEMENT, G_COTTON, G_CLOTHES, G_ORE, G_COPPER, G_STEEL, G_MACH, G_AMMO, G_CARS, G_ELEC, GOODS };
#define NATIONS 48        // number 0 is you: your island runs in play.c, so it is left out here
#define EARTH_DAY 360     // ticks in a day out there: 3 seconds, so a day on your island is ten of theirs
#define EARTH_YEARS 8     // how long their history is when you start
#define SEA_DAYS 20       // how long a cargo is on its way
#define SITE_WEEKS 40     // the longest anything takes to build, and one more
#define WARS 4            // most at a time
#define TALES 12          // the news from out there that is kept

typedef struct {
    double people, skill, grows, wage, homes, firms, state, income, work, cost, land, taxes, guns, slow; // homes, firms, state: whose money it is. work: the share with a job. cost: of living, 1 at first. guns: what the army has. slow: income a head over the last year, to see growth
    double p[GOODS], c[GOODS], home[GOODS], K[GOODS], max[GOODS], S[GOODS], avg[GOODS], lng[GOODS], out[GOODS], pavg[GOODS], land_p[GOODS], noise[GOODS], avgh[GOODS], buys[GOODS], want[GOODS], tight[GOODS], mine[GOODS], theirs[GOODS], most[GOODS], none[GOODS], able[GOODS], wait[GOODS], onway[GOODS], q[GOODS];
    // p: price, c: what one costs to make, home: the price it goes back to, K: what the factories can make in a day, max: the most the land or sea gives, S: on the shelves, avg, lng: used in a day, over two months and a year, out: orders over a year, land_p: price from abroad, able: workers there are for it, wait: factories not started yet, q: made today
    double pipe[GOODS][SITE_WEEKS], sea[GOODS][SEA_DAYS]; // factories being built, and cargo on its way, by when they are ready
} Nation;
enum { WHY_FUEL, WHY_ORE, WHY_COPPER, WHY_WHEAT, WHY_GRUDGE, WHY_WEAK, WHYS };
typedef struct { uint8_t on, by, at, why; int32_t since, until; float lost[2]; } War;     // by attacked at. since, until: days. lost: guns
enum { TALE_NONE, TALE_WAR, TALE_WON, TALE_TRUCE, TALE_PASSED };
typedef struct { uint8_t what, a, b, why; int32_t day; } Tale;                             // passed: a is the country you overtook, b your new place
typedef struct {
    uint32_t made, next; int32_t day; uint64_t dice; double target, money, issued; // next: ticks since yesterday. issued: money the world bank has added, ever
    Nation of[NATIONS]; War war[WARS]; Tale tale[TALES]; uint32_t ntale; uint8_t grudge[NATIONS][NATIONS]; uint32_t place, best;    // place: yours among all, 1 is the richest
    float deal[NATIONS][NATIONS][GOODS], flow[NATIONS][NATIONS][GOODS]; // what i asks from j for one, slowly followed, and what i sends j in a day, over the last month
} Nations;

#define DAYS_IN_ONE 10    // of theirs in a day of yours
#define BEFORE 40         // days of the graph from before your time
#define PAST 160
typedef struct { Nations n; float was[NATIONS][BEFORE], knew[NATIONS][BEFORE], sold[NATIONS][BEFORE], guns[NATIONS][BEFORE]; } Start;                           // what tools/bake.c writes
enum { BY_EACH, BY_ALL, BY_PEOPLE, BY_SKILL, BY_EXPORTS, BY_ARMY, MEASURES }; // the six things the ranking counts
typedef struct { uint32_t on, spare; float of[MEASURES - BY_PEOPLE][NATIONS][PAST]; } Kept; // the same points in time as Past, for people, skills, exports and army. GDP is GDP per person times people
typedef struct { uint32_t n; float every, next, day[PAST], of[NATIONS][PAST]; } Past;       // GDP per person over time, in your own days. Below 0: before you. every: days between two points
#define BOOK_GOODS 16      // the goods, and one more for the rest: cloves and visitors one way, things for the shops the other
#define BOOK_DAYS 10
#define BOOK_LINE 80
enum { EXPORTS, IMPORTS };
typedef struct { uint32_t day, first; float usd[2][BOOK_DAYS][BOOK_GOODS], kg[2][BOOK_DAYS][BOOK_GOODS], line[BOOK_LINE][2]; } Books; // your trade with the world, day by day, dollars and kilos. day, first: counted from 1, 0 is a game from before there were books
#define PRICE_DAYS 16
typedef struct { uint32_t n; uint16_t v[16][PRICE_DAYS]; } Prices; // what the best buyer paid, day by day, squeezed: market_was() reads it
typedef struct { Nations n; Past past; uint32_t buyer; float cans; uint32_t scale; Books books; Prices prices; uint8_t rounded, ahead[49], fleet, fleet_lift, quay, quay_lift, quay_ahead, spare[4037 - sizeof(Books) - sizeof(Prices)]; } Abroad; /* rounded: its track has round curves. ahead: levels you paid for that wait their turn, by building, power plant and last your boats. fleet: levels above the first of all your fishing boats, fleet_lift: hours until the next. quay: the same for your port. They sit here because there was room */ // scale: 0 in a game from before the rich countries were moved up in the graph, 1 in one from when people out there still ate raw fish, 2 now. // buyer: the country your cans go to. cans: what a can costs out there, 1 on your first day. spare: take new saved fields from here
extern const char *const GOOD_NAME[GOODS];
void nations_day(Nations *), nations_start(Nations *, uint64_t seed, int years), nations_passed(Nations *, int who, int place);
int nations_eats_war(int good); void nations_cans(Nations *); void nations_supply(Nations *, int who, int good, double kg);
double nations_price(int g), nations_pays(const Nations *, int country, int g), nations_asks(const Nations *, int country, int g), nations_far(int country); float nations_gdp(const Nation *), nations_skill(const Nation *), nations_sells(const Nations *, int country);

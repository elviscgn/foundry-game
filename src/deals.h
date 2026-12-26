// Orders from other countries: what they want, by when and what they pay. You buy what it takes abroad, or make it, and the ship at the quay carries it all. Plain numbers only, because all of this is saved.
#pragma once
#include <stdint.h>
#include "power.h"
#include "rail.h"
#define OFFERS 3        // on the table at a time
#define DEALS 4         // you can run at once
#define CARGOES 12      // on their way to you
#define ORE_FOR 2       // kilos of iron ore for one of steel
#define FUEL_FOR 1
#define MIX (ORE_FOR + FUEL_FOR)
#define MILL_ROOM 60000 // of ore and fuel in the mill's yard
#define MILL_HOUR 400   // kilos of steel it makes in an hour
#define COST_MILL 12000000
typedef struct { uint8_t on, who, good, war; int32_t kg, sent; int64_t pay, early; uint32_t until, days, asked; } Deal; // early: the part of the pay you get when you say yes. until: the tick it is due, or for an offer the tick it is gone. days: ticks you get. asked: you have asked for more already
typedef struct { uint8_t on, from, good, sunk; int32_t kg; int64_t cost; uint32_t since, at; } Cargo;            // sunk: it will not make it, and nobody knows yet
#define BIDS 4096         // your own orders on the market
#define EATEN 16        // what you traded today, so that a country can't sell the same tonne twice
#define BID_MOST 2000000000
typedef struct { uint8_t on, buy, good, who; int32_t kg, done, sent; float price, mean; uint32_t since; } Bid; // price: cents a kilo, the worst you accept. done: kilos somebody took or sold you, sent: of those, on the ship. mean: what they went for. who: the last one
typedef struct { uint8_t good, who, buy, spare; int32_t kg; uint32_t day; } Eaten;
typedef struct { Bid legacy[12]; Eaten eaten[EATEN]; uint32_t next; float push[16]; } Market; // push: how far your own trading has moved each price. It goes back by a quarter a day
typedef struct { uint8_t who; int32_t kg; float price; } Row; // one line of the market
typedef struct {
    Deal offer[OFFERS], deal[DEALS]; Cargo cargo[CARGOES]; uint32_t again[OFFERS], dice, done, missed, seen; // again: when the next offer comes in that place
    int32_t stock[16]; double worth[16], in_mill, hang;    // what lies at the harbour, by good, and what you paid for it. in_mill, hang: the same for what is in the mill or on the rope
    int64_t bought[16], used[16], sunk[16], sent[16], made, earned, profit; Deal last; // counted for ever. last: the one that ended last, for the news
    Power power; // electricity was added later: it sits here because there was room
    Rail rail; // and so did the railway
    Market market; // your orders at your own price
    uint8_t extra[WORKS + PLANTS], lift[WORKS + PLANTS]; // for every building, then every power plant: levels above the first, and hours until the next one is ready
    int32_t kept[16]; // of what lies at the harbour or is on its way, by good: what you bought at the market. It stays until you use it or sell it yourself
    uint16_t rail_link[WORKS]; // nearest track sample plus one, zero until the player connects it
    uint8_t spare[4096 - 2 * WORKS - sizeof(Power) - sizeof(Rail) - 2 * (WORKS + PLANTS) - sizeof(Market) - 2 - 64]; // the 2: the market starts on a multiple of 4
} Trade;
typedef struct { uint8_t who, risk; int32_t kg; int64_t cost; uint32_t ticks; } Seller; // risk: it is at war, and one ship in three is sunk

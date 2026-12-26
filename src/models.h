// The number of each model. A name with a count has that many variants in a row.
#pragma once
enum {
    M_PALM = 0,        // 3
    M_TREE = 3,        // 3
    M_BUSH = 6,        // 2
    M_ACACIA = 8,      // 2
    M_PINE = 10,       // 2
    M_FERN = 12,       // 2
    M_PLANTS = 13,     // up to here, and from M_CLOVE on
    M_ROCK = 14,       // 5
    M_CLOUD = 19,      // 3
    M_ISLE = 22,       // 3, far away
    M_HAND = 25,
    M_TOWN = 26,       // roads, quays and bridges of this world, already in place
    M_HOUSE = 27,      // 6: the fifth is a shack
    M_SHOP = 33,       // 4
    M_BLOCK = 37,      // 5
    M_TOWER = 42,      // 4: the first is the landmark
    M_HALL = 46, M_STALL, M_LAMP, M_CRANE, M_SHIP, M_COASTER, M_BOX,
    M_SHED = 53,       // 2
    M_TANK = 55, M_PARASOL, M_BAR, M_SAIL, M_BOAT, M_CAR, M_TRUCK, M_BUS, M_MAST, M_LIGHT, M_HEAD, M_ORE, M_PORTAL,
    // Zanzibar.
    M_STONE = 68,      // 10: tall coral houses
    M_WONDERS = 78, M_FORT, M_MOSQUE,
    M_SWAHILI = 81,    // 4: village houses
    M_DHOW = 85,
    M_CLOVE = 86,      // 2
    M_MANGROVE = 88,   // 2
    // What you build, and what lives around it.
    M_TRAWLER = 90, M_CANNERY, M_BIGGER, M_LORRY, M_GULL, M_BUOY, M_WAKE, M_MARK,
    M_PEAK = 98,       // 2: a mountain on the globe, one unit high
    M_CRYSTAL = 100,   // 2: ore on the globe, about one unit high
    M_DERRICK = 102, M_ROPE, // the old wooden hoist on the quay, and a rope one metre long
    M_FREIGHTER = 104, // a toy ship for the globe, 20 long. Its boxes have the colour of the country that sells
    M_STORE = 105,     // the warehouse
    M_MILL = 106, M_HAULER,      // the steel mill
    M_GENERATOR = 110, M_SOLAR, M_POLE, M_WIRE, // makes power, and brings it
    M_FARM = 108, M_FIELD,       // the wheat farm, and one of its fields
    M_TRACK = 114, M_CROSSING, M_STATION, M_ENGINE, M_TENDER, M_WAGON, M_HEAP, M_PUFF, M_BUFFER, M_BEND, // M_BEND: 1.5 m of track, for curves. the railway: 6 m of track, a road across it, and the train. A heap fills one wagon
    M_KILN = 124,      // the cement works
    M_SCHOOL, M_FORGE, M_YARD_GATE, // and the machine works
    M_GOOD = 128,      // 15: one for every good. Cars are M_CAR, so that number has crates: a bit of everything
    M_SECTION = M_GOOD + 17, M_END, // the last two: a piece of road and an industrial zone, for their buttons
    M_WARSHIP = 148, M_LANDER, M_FLAG, M_GUN, M_BAGS, M_FLASH, // the war: a troop ship, a boat for the beach, the flag of a group of soldiers, a field gun, sandbags, and fire
    M_BOMBER = 154, M_AIRGUN, M_BOMB, M_RUBBLE, M_CRATER, M_SMOKE, M_FLAME, M_ABOARD, M_SOLDIER = 162 /* 9: four steps of a run, then he kneels, stands, lies, has fallen, waits */, // from the air: the plane, the gun that shoots at it, what it drops, what is left, and soldiers crouching in a boat
    M_RIFLE = 171,     // yours, held in your hands
    M_SHELLS = 172,    // the ammo factory
    M_BASE = 174,      // the military base: barracks, a hall for the guns, a watchtower, and the parade ground where your soldiers stand
    M_TRAINHALL = 173,      // the train shed at the port, where they unload. The track goes in from +x
};
static inline int is_plant(int m) { return m <= M_PLANTS || (m >= M_CLOVE && m < M_TRAWLER); }

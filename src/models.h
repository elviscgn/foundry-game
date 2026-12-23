// The number of each model. A name with a count has that many variants in a row.
#pragma once
enum {
    M_PALM = 0,        // 3
    M_TREE = 3,        // 3
    M_BUSH = 6,        // 2
    M_ACACIA = 8,      // 2
    M_PINE = 10,       // 2
    M_FERN = 12,       // 2
    M_PLANTS = 13,     // up to here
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
    M_END
};

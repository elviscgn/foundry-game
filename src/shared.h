// Read by both C and the Metal shaders: only plain numbers here.
#pragma once
#define WORLD 2048.0f
#define CELL 2.0f
#define GRID 1025
#define PATCH 32   // land cells along one side of a patch
#define NPATCH 32  // patches along one side of the world
#define NLOD 4     // land detail: 2, 4, 8, 16 m cells
#define SKIRT 4096 // land vertex numbers: column + row * 64, plus this for the flap that hides cracks
#define TUFTS 84      // grass around the camera: this many tufts along a side
// Materials. LEAF: colour is brightness (128 is 1) times the copy's first colour, c[3] is sway. PAINT, TRIM: the same with the first, second colour. LAND: c is {material, how deep}.
enum { MAT_SOLID, MAT_LEAF, MAT_GLASS, MAT_PAINT, MAT_TRIM, MAT_CLOUD, MAT_FAR, MAT_LAND, MAT_HAND, MAT_GLOW, MAT_ROCK, MAT_CROWN }; // CROWN: like LEAF, but the shader breaks it up into clumps
// The colours of a world.
enum { P_LUSH, P_DRY, P_FLOOR, P_SAND, P_WET, P_SOIL, P_ROCK1, P_ROCK2, P_ROCK3, P_BAND, P_ROAD, P_SHALLOW, P_MID, P_DEEP, P_ZENITH, P_HORIZON, P_TOP, PALETTE }; // TOP: snow, its fourth number is where it starts

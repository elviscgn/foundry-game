// Read by both C and the Metal shaders: only plain numbers here.
#pragma once
#define WORLD 4096.0f
#define CELL 2.0f
#define GRID 2049
#define PATCH 32   // land cells along one side of a patch
#define NPATCH 64  // patches along one side of the world
#define NLOD 4     // land detail: 2, 4, 8, 16 m cells
#define SKIRT 4096 // land vertex numbers: column + row * 64, plus this for the flap that hides cracks
#define TUFTS 116     // grass around the camera: this many tufts along a side
#define RMAP 4096     // the road map: 1 m per dot. Red: metres right of the nearest centre line, green: dashes, blue: metres inside the paved edge, alpha: the kind of road
#define LETW 2048 // the picture of all letters. Each dot says how far it is from the letter's edge, so letters stay sharp at any size
#define LETH 2048
#define LETTER_REACH 0.16f // how far around a letter its distance is known, in letter heights
#define ORE_LIGHT {0xff8f63, 0x62ecc8, 0xcdbcff} // iron, copper and coal in a survey: rust, verdigris, and for coal a colour you can see in the dark
#define SKETCH 256 // the small map in the island picker, dots along a side
enum { Q_TEXT, Q_GLOW, Q_DIM, Q_ROUND, Q_SHADE, Q_MAP, Q_BLUR, Q_CLOUD, Q_LINE, Q_MINI, Q_FLAG, Q_STREAM, Q_AREA, Q_SOFT }; // what a menu piece is: letter, dark edge around a letter, darker ground behind text, round box or ring, fade to dark, small map, the world out of focus, a bank of cloud, a slanted line, a small picture of a model, a waving flag, a stream that bends from one height to another, what lies under a piece of a graph
#define OMAP 1024      // the ore map: iron, copper, coal, each above a half where there is ore
enum { TRACK, ROAD, STREET };
// The globe.
#define GLOBE_R 100.0f    // its size where it is drawn
#define RELIEF 0.00013f   // how high 40 metres of mountain stand, in radii: much more than in truth
enum { G_TOP, G_WALL, G_FOOT, G_OUT, G_IN }; // a corner of a country's top, of the wall around it, or of a line along its edge: outer and inner side
enum { VIEW_EARTH, VIEW_NATIONS, VIEW_ORE, VIEW_CHART, VIEWS }; // ways to look at the Earth
#define MAP_LON 0.1919862f    // the middle of the flat map: cut there, the edge runs through the Bering Strait and through no country
#define MAP_SOUTH -1.0123f    // its edges: without Antarctica
#define MAP_NORTH 1.4749f
enum { G_PROVINCE, G_BORDER, G_COAST };      // what kind of line
// Materials. LEAF: colour is brightness (128 is 1) times the copy's first colour, c[3] is sway. PAINT, TRIM: the same with the first, second colour. LAND: c is {material, how deep}.
enum { MAT_SOLID, MAT_LEAF, MAT_GLASS, MAT_PAINT, MAT_TRIM, MAT_CLOUD, MAT_FAR, MAT_LAND, MAT_HAND, MAT_GLOW, MAT_ROCK, MAT_CROWN, MAT_WALL, MAT_SLAB, MAT_ROOF, MAT_CLOTH, MAT_BARK, MAT_WIRE }; // CROWN: like LEAF, but the shader breaks it up into clumps. SLAB: the port's concrete. ROOF: a flat roof, on some copies tinted with the second colour
// The colours of a world.
enum { P_LUSH, P_DRY, P_FLOOR, P_SAND, P_WET, P_SOIL, P_ROCK1, P_ROCK2, P_ROCK3, P_BAND, P_ROAD, P_SHALLOW, P_MID, P_DEEP, P_ZENITH, P_HORIZON, P_TOP, PALETTE }; // TOP: snow, its fourth number is where it starts
// MAT_WALL: c is {brightness, across * 16, up * 16, style}. Windows and planks are drawn per pixel, so walls stay cheap.
// Add W_B to a style to use the copy's second colour.
enum { W_PLAIN, W_WINDOW, W_WIDE, W_GLASS, W_SHOP, W_SHEET, W_PLANK, W_TILE, W_STRIPE, W_SHUTTER, W_ARCH, W_LIME, W_CORAL, W_THATCH, W_BOX, W_BOXEND, W_BOXTOP, W_B = 128 }; // containers: instead of brightness, which stack and row they are in, so both sides of a corner match
enum { X_FLOAT = 1, X_FLAG = 2 }; // c[3] of the other materials: bobs on the water, waves in the wind

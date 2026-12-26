// Shared between the host (window, Metal) and the game (hot-reloaded).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "shared.h"
#include "play.h"
#include "nations.h"
#include "deals.h"
typedef struct { float x, z; } Pt;
#include "war.h"
#include "gunner.h"
#define WARWAY 200
typedef struct { Pt p[WARWAY]; float at[WARWAY], len; int n; } WarWay; // how your soldiers run from the town to a beach. at: how far along each point is

// ---- input ----
enum { K_FWD = 1, K_BACK = 2, K_LEFT = 4, K_RIGHT = 8, K_RUN = 16, K_JUMP = 32, K_DOWN = 64, K_ADMIN = 128, K_DIG = 256, K_GRAB = 512, K_TURNL = 1024, K_TURNR = 2048, K_SWAP = 4096, K_GLOBE = 8192, K_SLIDE = 1 << 14, K_NORTH = 1 << 15, K_SHOW = 1 << 16 }; // K_GRAB: pressed and held, on the land. K_SLIDE: and it should come along instead of turning
#define PRESS_SLIP .042f // a press that moves less than this is a click, not a drag. 17 pixels in a window 800 high: a finger slips that far when it pushes a touchpad down
// yaw, pitch, zoom: change this tick. cx, cy: the cursor, 0 in the middle, cy 1 at the top, cx scaled to match.
// go: fly to x, z and look from this far away, 0 for no.
typedef struct { uint32_t keys; float yaw, pitch, zoom, cx, cy, go[3]; Order order; float slide[2]; } Input; // slide: two fingers on the touchpad, how far the land should move over the screen (half its height is 1), right and up

// ---- what is saved ----
// Survives every reload, even when the rest of State changes shape. Only append to it.
typedef struct { float pos[3], prev[3], vy, yaw, pitch, axe; uint32_t fly, grounded, held, rest; uint64_t tick; // axe: 1 when the pickaxe is up, rest: ticks until it is put away
    uint32_t admin, sprint; uint64_t jump_at, fwd_at; float vel[2];
    uint32_t swing; // ticks into the current pickaxe swing
} Player;

#define TICK_HZ 120
#define STATE_VERSION 14
#define SWING_HIT 15u // ticks
#define SWING_LEN 42u

enum { LAND_RED, LAND_CHAIN, LAND_VOLCANO, LAND_CANYON, LAND_TOWERS, LAND_PINES, LAND_ZANZIBAR, LANDS };

// Generated islands fill the middle 2 km of the map; around them is deep sea.
#define ISLE 1025
static inline int land_from(uint32_t kind) { return kind == LAND_ZANZIBAR ? 0 : (GRID - ISLE) / 2; } // the first row and column that can hold land; the last is as far from the other edge
static inline float land_size(uint32_t kind) { return (GRID - 1 - 2 * land_from(kind)) * CELL; } // metres across

static inline int cell_at(float x, float *u) { // which cell of the grid, and how far into it. Counted from the corner of the middle part, so that a wider sea never changes an island by a rounding
    const int O = (GRID - ISLE) / 2; x = (x + (ISLE - 1) / 2 * CELL) / CELL; int i = (int)x - (x < 0); i = i < -O ? -O : i > GRID - 2 - O ? GRID - 2 - O : i; x -= (float)i; *u = x < 0 ? 0 : x > 1 ? 1 : x; return i + O;
}

// The camera above the island. Only floats in Pose: they are blended one by one.
#define CAM_FOV 0.76f
enum { CAM_ABOVE = 1, CAM_FOOT };
typedef struct { float at[3], yaw, tilt, dist, lift, foot; } Pose; // foot: 0 above, 1 in first person
typedef struct { Pose now, prev, goal; float held[3]; uint32_t mode, grab; float trip, takes; Pose from; } Cam; // mode 0: never used. trip: how much of a flight to somewhere is done, 0 when there is none. takes: its seconds
typedef struct { float eye[3], at[3], yaw, pitch, fov, foot, dist; int globe; float cloud, bend, away, right[3], up[3], fwd[3], sun[3]; } View3; // globe: looking at the whole Earth, with these directions. cloud: how thick the cloud is that you fly through

// The whole Earth, as a ball you can turn. See globe.c.
typedef struct { int16_t p[3]; uint8_t high, kind, col[3], green; int8_t n[3]; uint8_t country, miter, spare[3]; } GlobeVtx; // n: which way the ground looks, or for walls and lines which way is inwards
typedef struct { float lift[64]; uint32_t tint[64]; float look, was, wave, bend, hover, px, spare[2], at[4]; } GlobeLook; // sent to the shaders. look: the view, spreading from `at` over the one that was. bend: 1 a ball, 0 a flat map. lift: how high a country stands, in radii. px: the width of a dot on the screen, one radius away
typedef struct { float lon, lat, dist, turn, tilt; } GlobePose; // radians, and the eye's distance in radii
typedef struct { GlobePose now, prev, goal, from; float mix, mix_prev, pull, trip, takes, held[3], spin[2]; uint32_t on, grab, hover, view, flat; float opened, opened_prev; GlobeLook u; } Globe; // mix: 0 the island, 1 the globe. pull: how long you have kept scrolling at the edge
#define GLOBE_TIME 1.7f // seconds from one to the other

// What you have dug. Only 8 m bricks you touched take space; the rest is just the island's shape.
#define BRICK 8
#define BX 512
#define BY 24
#define BRICKS 16384
#define DIG_Y0 -24 // lowest layer, metres
#define DIG_NONE 127
#define DIG_UNIT 32.0f // stored steps per metre
enum { EARTH, STONE, IRON, COPPER, COAL, NMAT };
typedef struct {
    uint32_t kind, seed;                       // which world this is: everything else grows from these two
    Cam cam;
    uint32_t bag[8]; uint64_t dug[8];          // carried now, dug ever
    Ledger ledger; Flow flow; Siege siege; Raid raid; Arms arms; uint8_t spare[4096 - sizeof(Cam) - sizeof(Ledger) - sizeof(Flow) - sizeof(Siege) - sizeof(Raid) - sizeof(Arms)];         // take new saved fields from here, so old saves still load
    uint32_t nbricks, where[BRICKS];           // the place of each brick you touched
    Play play; // where saved games of version 6 end
    Abroad earth; // where version 7 ends: the other countries
    Food food; // where version 8 ends: fish for the villages
    Trade trade; // where version 9 ends: orders from abroad
    Kept kept; // where version 11 ends: the past of all six rankings
    Bid bid[BIDS]; // version 13. Keep the old save prefix intact.
    int nbid; // slots used, including holes reused by the next order
    Railway railway; // version 14
    int8_t dig[BRICKS][BRICK * BRICK * BRICK]; // distance to the dug surface, negative is air. Only the first nbricks are saved.
} World;

// ---- drawing ----
typedef struct { float p[3]; int8_t n[4]; uint8_t c[4]; } Vtx; // n[3]: material, c[3]: depends on the material
typedef struct { float p[3], h, c, s; uint32_t a, b; } Inst; // one copy of a model: place, height, turn times width, two colours (0xRRGGBB). The top bit of b: a plant, folded away in a survey
typedef struct { uint32_t first, count; } Span;
#define MLOD 5
typedef struct { Span lod[MLOD]; float far[MLOD], r, top; int cast; } Model; // cast: the level that throws shadows far away; near you it is at least two better. far: where each level of detail ends, in metres

#define MODELS 175
#define MAX_INST 170000u
#define BUILT 21000u  // of those, for what you built
#define MOVERS 2600u // and for what moves, once for each of the three pictures in the works
#define BUILT_0 (MAX_INST - BUILT - 3 * MOVERS)
#define MOVER_0(slot) (MAX_INST - (3 - (uint32_t)(slot)) * MOVERS)
#define VCAP 1900000u
#define ICAP 1400000u
#define DYN_HALF 640000u // dug land is rebuilt into one half while the other may still be on screen
#define FX_SLOT 576u     // stone chips, one slot per frame in flight
#define NOISE 256

#define GLOBE_VCAP 520000u
#define GLOBE_ICAP 760000u
typedef struct { GlobeVtx *v; uint32_t *ix, nv, nix; Span part[3][2]; const uint8_t *shore; } GlobeMesh; // part: tops, walls and lines. The second half of each is what a flat map leaves out. shore: a picture of the sea, see earth.h

#define GLOBE_TOYS 24000u
typedef struct { float p[3], size, tall, turn; uint32_t a, b, country; } GlobeToy; // a little model that stands on the globe. p and size in radii
typedef struct { Span mesh; uint32_t first, count; int shade; } GlobeDraw;
typedef struct { float col[3], high, shore; int country; } Ground; // high: in 40 metres, shore: how far the sea is, in 4 km. The colour is the pale one of the map

typedef struct { uint32_t model, lod, first, count; } Draw;
typedef struct { Draw draw[MODELS * MLOD]; uint32_t ndraw, used; Span patch[NLOD]; Span dug; } Scene; // what one camera sees; copies and patches are listed by number
typedef struct { float plane[5][4]; int planes; float eye[3], zoom, clear; int shadow, folded; } Eye;    // zoom: 1 is normal, higher shows more detail. clear: hide plants this close. shadow: 1 near, 2 far. folded: a survey has put all plants away

typedef struct {
    Vtx *v; uint32_t *ix; uint32_t nv, nix;                     // models
    Model model[MODELS]; uint32_t nmodel, hand, rifle;          // hand: the pickaxe
    uint32_t fx_count, half, used, ndug; uint32_t dug[BX * BX]; Span col[BX * BX]; // dug land, by 8 m column
    uint8_t noise[NOISE][NOISE][4], detail[NOISE][NOISE][4]; float pal[PALETTE][4];
    uint32_t mover_0, movers;                                   // what moves in this picture
} Mesh;

static const uint32_t FLAG[3] = {0x1b8ad6, 0x15181c, 0x22a04c}; // blue, black and green, top to bottom: what Zanzibar flew while it was independent in 1964

// ---- what is rebuilt from code ----
typedef struct { float harbour[2], inland[2], plain[2], crater[3], bay[2], port; } Site; // crater: middle and radius, bay: middle of the harbour's water, port: 1 when the port is on the right looking inland, -1 on the left
typedef struct { float x, z, hw, hd, c, s, top; } Block;        // a building you can't walk through
enum { DECK_QUAY, DECK_PIER, DECK_BRIDGE };
typedef struct { float x0, z0, x1, z1, hw, y0, y1; int kind; } Deck; // something flat you can walk on
#define WAYS 80
#define WAYP 260
typedef struct { float x[WAYP], y[WAYP], z[WAYP], hw; uint8_t air[WAYP]; int n, kind; } Way; // the middle of a road, a point every few metres. air: a bridge starts here
typedef struct { float x, z, r; } Cross;                                                    // where roads meet: no lines are painted within r
typedef struct { float x, z, ax, az, ox, oz, y, half, deep; } Yard; // a levelled rectangle: middle of its front edge, the way along it, the way out of it, height, half its length, how far it goes back
#define ROWS_HOME 8 // streets of the home town along the shore, and those across
#define STREETS (ROWS_HOME + 8)
typedef struct { Way all; int root, lo, hi, from, to, at[ROWS_HOME], by[ROWS_HOME]; } Street; // a street of the home town, in the same slot as its way. all: its whole length, once the town has grown. lo up to hi: the points that are open now, from up to to: those that always are. root: where the avenue crosses it, or -1. at, by: of a street across, the point where it meets each row, and that row's own point there, or -1
typedef struct { float x, y, z, turn, far; uint32_t born, a, b; int16_t street, point; uint8_t is, kind, was; } Home; // room for one house, beside a point of its street. far: how late its turn comes. is: it stands, since born. kind, was: what stands there, and what stood there before it was built bigger
typedef struct { int street, a, b; } Reach; // a piece of a street, between two of its points
#define LAMPS 160 // poles along the streets of a town with power
typedef struct { float x, y, z, turn, far; int to; } Lamp; // to: the pole its wire goes to, or -1. far: how far from where the line comes in
typedef struct { Way way[WAYS]; int nway, nbare; Cross cross[96]; int ncross; Yard port, mine; Pt top, hall, light, heart, post; int homes, jobs; Street street[STREETS]; int nstreet, nrow, avenue; Home home[HOMES]; int nhome, stood, full; } Town; // heart: the middle of the home town. stood: how many of its houses stand. // half is 0 when there is no such yard. top: the best lookout, where the mast stands. Places at 0, 0 were not built. nbare: the first so many ways are only dirt
typedef struct { float x, z, y, r, k, c, s, thick, dip, top, tons; uint32_t salt; uint8_t mat; } Vein; // a deposit: middle, size, k times narrower than long, turned by c and s. top: metres down to it
#define VEINS 16
typedef struct { float p[3], v[3]; uint32_t col, life; } Chip;
enum { NOTE_NONE, NOTE_WET, NOTE_BLOCKED, NOTE_DEEP, NOTE_FULL, NOTE_SEA };
#define MAX_BLOCKS 1800
#define MAX_DECKS 24

// ---- letters and menus ----
enum { F_BIG, F_TEXT, F_BOLD, FONTS }; // Clash Display 600, Switzer 500 and 600
enum { I_NONE = -1, I_SURVEY, I_WALK, I_WORLDS, I_BACK, I_NEXT, I_CLOSE, I_PORT, I_HOUSE, I_LIGHT, I_MINE, I_PEOPLE, I_JOBS, I_DRAG, I_SWIPE, I_PINCH, I_TWIST, I_BUILD, I_CANNERY, I_ROAD, I_LORRY, I_BOAT, I_WHEAT, I_BIGGER, I_FISH, I_PAUSE, I_PLAY, I_FASTER, I_EARTH, I_FLAG, I_GEM, I_GRID, I_MAP, I_MENU, I_FULL, I_QUIT, I_CRANE, I_RANK, I_WAR, I_STORE, I_ORDERS, I_STEEL, I_ORE, I_FUEL, I_COTTON, I_CEMENT, I_COPPER, I_MILL, I_FARM, I_POWER, I_GENERATOR, I_SOLAR, I_LINE, I_TRADE, I_TRAIN, I_KILN, I_SCHOOL, I_FORGE, I_LESS, I_MORE, I_EXPORT, I_IMPORT, I_SHELLS, I_BASE, ICONS, LAYERS = 5 };
enum { STYLE_BRIGHT, STYLE_TOYS, STYLE_SOLID, STYLE_PAINTED }; // how the icons look, see icon() in pen.h
#define GLYPHS 97 // from the space to the ~, then a curly apostrophe and a middle dot
typedef struct { float u0, v0, u1, v1, x0, y0, x1, y1, adv; } Glyph; // its place in the picture, its box around the start of the writing line, how far to the next letter. In letter heights, y down
typedef struct { Glyph g[FONTS][GLYPHS], icon[ICONS * LAYERS]; float kern[FONTS][GLYPHS][GLYPHS]; char ink[ICONS * LAYERS]; uint8_t layers[ICONS]; } Type; // layers: how many an icon has, ink: the colour of each
typedef struct { float box[4], tex[4]; uint32_t col, kind; float p, q; } Quad; // one thing on the screen, in points from the top left. col: 0xAARRGGBB, kind: Q_...
#define QUADS 6000
typedef struct { float w, h, x, y, dt; int click, key, away, held, drop; float roll; /* roll: how far you scrolled a page, in points, down is more than 0. held, drop: while something is painted on the land, the button is down, and it was let go after a drag */ const char *debug; int front, logo, icons; float since, fade; } Face; // front: the start screen shows. since: for how many seconds. fade: how much of it is left after it was closed, below 0 when it is all gone. logo: which one. the window, the mouse, seconds since the last frame, what was pressed. away: the mouse is not held for looking around
enum { KEY_NONE, KEY_SURVEY, KEY_WALK, KEY_WORLDS, KEY_ESC, KEY_ENTER, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_HIDE, KEY_BUILD, KEY_PAUSE, KEY_FASTER, KEY_GLOBE, KEY_4, KEY_5, KEY_RANK, KEY_ORDERS, KEY_OTHER, KEY_TRADE, KEY_GOODS };
enum { HOT_HAND = 1, HOT_COVER = 2, HOT_AIM = 4, HOT_STILL = 8, HOT_POINT = 16, HOT_SIGN = 32, HOT_PAINT = 64, HOT_GRIP = 128 /* a press on the land paints instead of moving it */ }; // the mouse is on something to click, a page covers the world, you are pointing at the ground, the world behind the page can stand still, and what you can click is a sign on the land: a press there can still become a drag
typedef struct { Order order; uint32_t n; int hot, drop, globe, north, start, map, show, go_on, fresh, full, quit; uint32_t kind, seed; float go[3], scan[4], mark[4], war[3][4]; } Did; // drop: land where it points. show: 1 + a view of the Earth, or VIEWS + 1 to unroll it. start: go to another world. map: the small map changed. scan: middle, radius and strength of the survey. mark: a ring on the ground
enum { TOOL_NONE, TOOL_SURVEY, TOOL_WALK, TOOL_WORLDS, TOOL_BUILD, TOOL_RANK, TOOL_ORDERS, TOOL_TRADE, TOOL_GOODS, TOOL_PURSE, TOOL_WAR, TOOL_MENU, TOOL_SURE }; // menu: the Esc menu, and its question before a new game. The game stands still
enum { PLAN_NONE, PLAN_CANNERY, PLAN_ROAD, PLAN_BIGGER, PLAN_STORE, PLAN_MILL, PLAN_FARM, PLAN_GENERATOR, PLAN_SOLAR, PLAN_LINE, PLAN_ZONE, PLAN_RAIL, PLAN_KILN, PLAN_SCHOOL, PLAN_FORGE, PLAN_SHELLS, PLAN_BASE, PLAN_MOVE };
enum { INDUSTRY, ENERGY, LOGISTICS, YOUR_TOWN, DRAWERS }; // the parts of the Build menu // what you are about to put down, once the building tool is open. ghost: where, and which way it looks
enum { LET_GO, PRESSED, TURNING, GLIDING, NORTHWARD }; // what a press on the land has become
enum { KNOW_MOVE, KNOW_ZOOM, KNOW_TURN, KNOW_WALK, KNOW_LOOK, KNOW_DIG, KNOWS };
typedef struct { float lid[2][20][4]; int lids[2]; uint32_t list; float listed; /* lid: where the cards lay in the last picture, and in this one. list: is the whole list of things to do open */ float open, calm, survey, worlds, reach, from[2], leave, map, fronted, warm[950], cash_age, shown_gdp; uint32_t gdp_day; float known[KNOWS], clock; uint32_t deal, fresh, skip, skip_n, tool, kind, seed, drawn, hidden, plan, works, nation, last_nation, trade; uint32_t front, dared; /* the order you were warned about, from 1 */ float nation_in, legend; float build, shown_cash, ghost[3]; int ghost_why, way_why; float way_long; Road way; float news_age, sought[2], rest; Pt spot[8]; float spot_road[8]; int spots; uint32_t drawer, tray, tied; float asked[2], asked_m; int asked_n; // the last place you pointed at for a building, and metres of road or power line from there. asked_m under 0: nothing gets out
    int tie[2]; float cards; float start[4]; uint32_t start_for, start_size, spots_for, news_n, link, show; float most; uint8_t pick[NATIONS]; uint32_t rank, look, page, goods, buying; float lot, bid; float press[4], spin; uint32_t drag; Zone paint; uint32_t own, chips, all, side; Road hand; uint8_t bad[ROADP], ends[2], span; uint32_t drew, sending, stuck, rail_send, remove_track, steps, steps_for; float roll[2], rolled[2], quiet[2]; uint32_t rolls; } Ui; // roll: the first row that shows of the buyers and of the sellers, rolled: the same on its way there, quiet: seconds since you scrolled it, rolls: for which good. steps: how many levels at once you are about to buy, steps_for: for which building. hand: the line you are drawing for a road, a point every 8 m. bad: where the road along it can't be built, and why. drew: you are at it. sending: 1 + the road it becomes, while the line goes over to the world. // pick: the countries you keep in the graph of the ranking; pick[0]: it shows the others too, not only you. all: the country you compare yourself with in the ranking, 0: whoever is next to pass. side: the trade page shows its other half. own: you set your own price. chips: the first of your orders that shows.  // rank: what the ranking shows, packed by rank.c. look: the building whose panel is open, plus 1. page: 1 for the market, 0 for the big orders. goods, buying, lot, bid: the order you are putting together there, kilos and cents, bid 0: the best price of the moment. paint: the industrial zone you are drawing.
    // drag: PRESSED and so on. press: where that began, and where it was a moment ago. spin: how fast it turns.  drawer: the open part of the Build menu. cards: 0 to 1 while its cards come in. tied: 1 + where a new power line starts. tie: the two ends of the line you could build. shown_cash, shown_gdp: the numbers along the top, which must not flicker. most: the top of the graph. pick: countries you keep in it. link: which fishery's road was looked up last. show: 1 the outline of a building, 2 the dashes of a road, 3 those of a power line. open: seconds since this island appeared. warm: eased from 0 to 1 for everything that lights up. known: how much you used a control, so its hint can go

#define PLOTS 5
typedef struct { float x, y, z; int on; } Field; // the farm's wheat, where the land beside it is free
typedef struct {
    Player player; World world;                // saved
    Ui ui; Globe globe;                        // kept over a reload, not saved
    uint32_t version, size;                    // from here on everything is rebuilt
    uint32_t remade;                           // the whole island was made anew in this tick: the host draws all of it again
    float h[GRID][GRID];
    uint8_t hole[GRID][GRID];                  // land cells replaced by dug land
    uint8_t land[GRID][GRID][4];               // slope x, slope z, light from the sky, jungle
    uint8_t soil[GRID][GRID][4];               // sand, bare soil, dryness, distance to a road (8 m)
    Inst inst[MAX_INST]; uint16_t what[MAX_INST]; uint32_t ninst, cell[NPATCH * NPATCH + 2]; // sorted by patch; the last range is far scenery
    float low[NPATCH][NPATCH], high[NPATCH][NPATCH], peak[NPATCH][NPATCH], // peak: of the land alone
         err[NPATCH][NPATCH][NLOD]; uint8_t opened[NPATCH][NPATCH];
    Block blocks[MAX_BLOCKS]; int nblocks; Deck decks[MAX_DECKS]; int ndecks;
    Site site; Town town; uint8_t roads[RMAP][RMAP][4];
    Vein veins[VEINS]; int nveins; uint8_t ore[OMAP][OMAP][4]; float sketch[SKETCH][SKETCH], sketch_at[2];
    uint16_t brick[BY][BX][BX];                // 0: untouched
    uint8_t dirty[BX][BX];                     // 8 m columns to redraw
    Chip chips[48]; uint32_t nextchip, note, note_at;
    RailMap rails; Pt stand[STANDS]; /* where the anti-air guns are */ float cut[WORKS]; // cut: how far along its way every train meets broken track. Below zero: nowhere
    Track track; Loop loop[WORKS]; Field field[PLOTS]; Cable cable[WIRES]; Lamp lamp[LAMPS]; int nlamp, rising; uint32_t follow; /* the boat the camera goes along with, from 1. 0: none */ Pop pops[8]; uint32_t npop, nbuilt; float fresh[4]; Pt lane[2], beach[2], camp[SQUADS]; WarWay warway[2]; // the lorries' ways, money to show, things you built, the piece of land that changed since it was last drawn, and where the ship comes from and goes to
    Gunner gunner;
} State;
#define SAVED offsetof(State, world.dig) // plus the bricks in use

typedef struct { int lazy, spots, fish, sun, farm; uint32_t next; Pt spot[8]; float road[8]; } Pilot; // a pretend player, for tests and pictures. lazy: seconds to think between orders. fish: it never trades. sun: it builds solar fields, not generators. farm: it starts with wheat
typedef struct {
    size_t layout;
    void (*start)(State *, uint32_t kind, uint32_t seed); // a new world
    void (*wake)(State *);                                // same world, after a reload or a load: rebuild what isn't saved
    int (*build)(State *, Mesh *);                        // 0 on success
    void (*tick)(State *, const Input *);
    int (*update)(State *, Mesh *, int slot, float ahead);           // redraw what was dug, 1 if land changed
    void (*place)(State *, float x, float z, float yaw, float pitch); // on foot
    void (*view)(State *, float alpha, float look_x, float look_y, View3 *);
    void (*see)(const State *, const Mesh *, const Eye *, uint32_t *list, uint32_t first, Scene *);
    void (*letters)(Type *, uint8_t *picture);            // LETW by LETH
    void (*ui)(State *, const Type *, const Face *, const View3 *, Quad *, Did *);
    Order (*pilot)(Pilot *, const State *);               // what a sensible player would do now
    void (*globe)(GlobeMesh *, const Mesh *);             // the Earth's shape, made once
    uint32_t (*globe_see)(const State *, const Mesh *, const View3 *, float time, GlobeToy *, GlobeDraw *, uint32_t *draws); // what stands on it
} GameApi;
#define PICTURES 44 // of things on buttons, see portrait.h: the host has made exactly these
#define LAYOUT (29 * PICTURES + sizeof(State) + 3 * sizeof(Mesh) + 5 * sizeof(Type) + 7 * sizeof(Input) + 11 * sizeof(Did) + 13 * sizeof(Face) + 17 * sizeof(Quad) + 19 * sizeof(View3) + 23 * sizeof(GameApi)) // changes when memory shared by the host and the game does: then a reload is not enough
const GameApi *game_api(void);

// shape.c, world.c, models.c, scene.c
void shape_land(State *);
void shape_sketch(uint32_t kind, uint32_t seed, float out[SKETCH][SKETCH], float town[2]); // the same land, small and quick
void ore_make(State *);
float vein_at(const Vein *, float x, float z);
int ore_at(const State *, float x, float y, float z);
extern const char *const MAT_NAME[NMAT];
extern const uint8_t RICH[LANDS][3];
void world_make(State *);
void models_build(Mesh *);
void works_build(Mesh *, const State *); // built.c: the parts that differ in every world
void palette(uint32_t kind, float out[PALETTE][4]);
void scene_ready(State *);
void scene_patch(State *, int a, int b);
Order pilot(Pilot *, const State *);
void play_ready(State *), play_tick(State *, const Order *), live(State *, Mesh *, int slot, float ahead), live_ready(State *); int live_plan(const State *, float half[2]); // play.c, live.c
void abroad_wake(State *), abroad_tick(State *, const Order *), play_news(Play *, int what, int64_t much); void world_measure(const State *, int by, float has[NATIONS]); float world_past(const State *, int by, int country, int point), world_gdp(const State *, int country), play_gdp_first(const State *); // abroad.c
int town_open(State *), lay_free(const State *, int home), grow_wants(const State *), grow_why(const State *), grow_model(const Home *, float *tall, uint32_t tick); void town_path(const Town *, const Home *, Reach out[3]), grow_wake(State *), grow_hour(State *), lay_taller(State *, int home), lay_house(State *, int home), lay_street(State *, int street, int from, int to);
void grow_again(State *, int built); void lay_wake(State *), lay_works(State *, int k), lay_road(State *, int k), lay_loops(State *), lay_crane(State *), roads_paint(State *, int j0, int j1);
enum { SITE_OK, SITE_WET, SITE_STEEP, SITE_TAKEN, SITE_ROAD, SITE_FAR };
uint32_t play_opens(const State *); double deals_price(const State *, int good);
int zone_plot(const Zone *, int plot, float *x, float *z, float *turn), zone_taken(const Play *, float x, float z), zone_at(const Play *, float x, float z, int *plot), zone_free(const Play *, int zone, int *first), lay_street_of(const State *, const Order *, Zone *, Road *, float *metres); void lay_zone(State *, int road);
int lay_farmland(const State *, Pt spot[8], float road[8]);
int lay_spots(const State *, Pt spot[8], float road[8]);
int lay_reach(const State *, float x, float z, float turn, float *metres);
int lay_plot(const State *, int kind, float x, float z, float *turn); void lay_plant(State *, int plant, int new_), lay_cables(State *), lay_lamps(State *);
int track_grab(const State *, float, float, float *, float *, int *);
int track_which(const State *, float, float);
void lay_bed(State *, int j); int track_draw(const State *, const Road *, Road *, float *, uint8_t *, uint8_t *);
void track_routes(State *);
void track_import(State *);
void lay_branch(State *, int k);
int rail_nearest(const State *, int k);
void rail_home(State *), war_wake(State *); int64_t play_move_cost(const State *, int k); int play_move_why(const State *, int k, float x, float z, float *turn);
double deals_fish(const State *); int deals_dear(const State *);
int rail_cars(const State *, int k, float more, float d[CARS]); // how far along its way each car of a train is
int rail_spot(const State *, int k, float d, float *x, float *z); // that place in the world. 0: inside the factory
void rail_apart(State *);
int rail_lane(const State *, int k, float d, int out, float *x, float *z); // the same on the lane for trains that leave the port, or that come back
int rail_customers(const State *, float x, float z);
int lay_station(const State *, float x, float z, float *turn), lay_track(const State *, float x, float z, float turn, Rail *, float *metres), lay_stations(const State *, Pt *spot, float *metres, int most); int32_t play_keeps(const State *); void play_harvest(State *, int32_t kg), lay_rail(State *, int new_), rail_tick(State *), rail_point(const Track *, float at, float *x, float *y, float *z), rail_ends(const Rail *, float *x, float *z); int rail_serves(const State *, int k); int32_t rail_load(const Rail *, int raw); // rail.c and lay.c
int lay_site(const State *, float x, float z, float *turn), lay_find(const State *, const Order *, Road *, float *metres);
enum { END_OPEN, END_ROAD, END_PORT, END_GATE, END_OVER }; // what an end of a road holds on to
int lay_tail(const Play *, int road), lay_grab(const State *, float x, float z, float *px, float *pz, int *who), lay_which(const State *, float x, float z), lay_draw(const State *, const Road *hand, Road *, float *metres, uint8_t bad[ROADP], uint8_t ends[2]); float lay_long(const Road *); void lay_gate(const Works *, float back, float *x, float *z);
void play_unroad(State *, uint32_t road), game_wake(State *), grow_follow(State *, const float port[WORKS], const float len[WORKS]);
void books_day(State *), book(State *, int way, int good, double kg, double cents); float books_a_day(const State *, int country, int way, float usd[BOOK_GOODS], float kg[BOOK_GOODS]); // books.c
int64_t play_earn(Play *, int64_t), play_tax(Play *, int64_t), play_spend(Play *, int64_t); int play_afford(Play *, int64_t); void play_makes(Play *, double);
void play_pay(Play *, int64_t); // half to the builders here, half abroad
void power_supply(const State *, Supply *), power_hour(State *, const Supply *), power_tick(State *), power_ready(State *); int power_order(State *, const Order *), power_lack(const State *, const Supply *, int k), power_first(const State *, const Supply *, int *lack), power_spots(const State *, int kind, Pt *spot, float *line, int most), power_plants(const State *), power_end(const State *, int end, float *x, float *z); // power.c
float power_town(const State *), power_used(const State *, const Supply *, int net), power_light(const State *, const Supply *, int *from), power_wants(int size), power_need(const State *, int k), power_link(const State *, const Supply *, int k, int *a, int *b); double power_bill(const State *, const Supply *);
int play_has(const Play *, int size), play_first(const Play *, int size), play_loose(const Play *, int size), lay_schools(const State *, Pt spot[8], float road[8]); float play_skill_for(int size), play_seats(const State *, int ready), play_faster(const State *); int32_t deals_parts(const State *, int size), deals_fit(State *, int size, int32_t kg); void deals_forge(State *, Works *, float share), deals_shop(State *, int size, int32_t kg);
int play_kiln(const Play *), deals_use(State *, int good, int32_t kg), grow_taller(const State *); void deals_cement(State *, int32_t kg);
void desk_move(void *pen, int k); int army_card(void *pen), army_box(void *pen), war_units(const State *, float more, Unit out[UNITS]); void army_map(void *pen), army_signs(void *pen); Front war_front(const State *, float more), war_shape(const State *, int edge, float ground); float war_ground(const State *, float more); const char *desk_kind(int size); int war_land(const State *, float x, float z), war_taken(const State *, float x, float z), war_men_most(const State *), war_obey(State *, const Order *); void war_ready(State *), war_hour(State *); Pt war_beach(const State *); float war_strong(float men, float guns), war_strength(const Siege *, int side), war_ours(const Siege *), war_threat(const State *); void war_coming(const Siege *, float *men, float *guns), war_ways(State *); int war_men(const State *), war_enemy(const State *), war_small(const State *), war_room(const State *, float x, float z, const Pt *taken, int n, float apart); float war_wants(const State *); const char *desk_clock(const State *, double ticks, char out[24]); int war_parts_for(const State *); int desk_greedy(const State *, int64_t *kg); int64_t war_ready_cost(const State *, int *men, int *guns), war_gun_cost(const State *, int n), play_wages(Play *, int64_t); int32_t deals_free(const State *, int g); // war.c
void market_deeper(State *); float war_hours(const State *), war_burns(const State *), war_fires(const State *), war_lasts(const State *); int32_t war_ammo_need(const State *), war_ammo_short(const State *, int men, int guns); int64_t war_ammo_cost(const State *, int32_t kg); void war_loads(State *), arms_ready(State *); // ammunition: for how many hours a fight needs it, kilos in an hour of it, how well your army fights with what lies at the port, how many hours that lasts, and what is missing for a whole fight
int64_t war_parts(const State *, const int32_t need[WAR_PARTS]), war_air_cost(const State *, int n), raid_bill(const State *, int k); void war_take(State *, const int32_t need[WAR_PARTS], int64_t cost), raid_hour(State *), rail_cuts(State *), raid_ready(State *); // need: machines, steel, cement, ammunition
int gunner_may(const State *), war_foes(const State *, Foe out[FOES]); void gunner_join(State *), gunner_tick(State *, const Input *), gunner_hud(void *pen), cam_up(State *); float gunner_worth(const State *); // gunner.c: you, on foot at the front
int lay_clear(const State *, float x, float z, float within); // no road and no track so near. lay.c
int raid_place(const State *, int k, float *x, float *z), raid_target(const State *, int k), raid_mends(const State *), raid_guns(const State *), raid_obey(State *, const Order *), raid_units(const State *, float more, Unit out[FLYERS]); float raid_wait(const State *, int k); const char *desk_place(const State *, int k); // raid.c
int deals_foe(const State *, int who), deals_hunts(const State *, int who); int64_t deals_thanks(const State *, int who); void deals_war(State *, const War was[WARS]); // wars that reach you
int deals_order(State *, const Order *), deals_most(const Trade *), deals_train(const State *), deals_running(const Trade *), deals_sellers(const State *, int good, int32_t kg, Seller out[3]), deals_due(const State *, uint32_t in), deals_wait(const State *), deals_lift(State *), deals_out(State *), deals_step(const State *, int deal), deals_aim(const State *, int *deal), play_mill(const Play *);
int32_t play_cans(const State *), deals_missing(const State *, int good), deals_cans(const State *, const Deal *offer), deals_mix(const State *), deals_load(State *, int32_t kg); int64_t deals_land(State *); uint32_t deals_sea(int who); void deals_tick(State *), deals_steel(State *, int32_t kg), deals_smelt(State *, Works *, float share);
enum { AT_THE_PORT, AT_HOME, ON_BOATS, IN_YARDS, ON_TRUCKS, AT_SEA, PLACES }; // where goods lie. At home: what your people eat from
double goods_have(const State *, int good, double at[PLACES]);
#define MARKET_MANY 12
void tally(State *, int what, int64_t cents), tally_as(State *, int was, int is, int64_t cents), tally_hour(State *); double tally_of(const State *, int what, int days); // the treasury's book. days 0: since it began
void army(void *pen, float in), purse_page(void *pen, float in); float flow_day(const State *, int works), flow_full(const State *, int works), flow_one(int size); int flow_makes(int size), flow_uses(int size, int good[2], float each[2]); double flow_worth(const State *, int good, double kg); int market_war(const State *, int who); // is it at war
int32_t *deals_pile(State *, int good); // where that good lies at the harbour
void deals_keep(State *);
int32_t deals_lies(const State *, int good), deals_kept(const State *, int good); // how much of it. kept: of that, what you bought yourself and no ship may take unasked
extern const uint8_t MARKET_GOODS[MARKET_MANY]; // what is traded there
int market_rows(const State *, int g, int buy, Row *out, int most), market_order(State *, const Order *); int32_t market_free(const State *, int g), market_rests(const State *, int g), market_sold(const State *, int g); int64_t market_paid(State *, int g, int32_t kg, double other); void market_hour(State *); float market_was(const State *, int g, int ago); double deals_price(const State *, int g);
int play_level(const State *, int e), play_booked(const State *, int e), play_lift(const State *, int e), play_level_why(const State *, int e), play_levels_can(const State *, int e, int most), play_boats(const Play *);  int32_t play_hold(const State *); int64_t play_boat_cost(const State *), play_levels_cost(const State *, int e, int n); int play_staff(const State *, int k), play_room(const Play *, int k); float play_boat_size(const State *), play_times(const State *, int e), play_gives(int level), play_lifts(const State *), play_wants(int level), play_level_skill(int level); int64_t play_level_cost(const State *, int e);
int play_hands(const Play *), play_missing(const State *), deals_sell(State *, int32_t least); int32_t play_waits(const State *), deals_loose(const State *); int play_farm(const Play *), deals_call(const State *), deals_open(const State *), lay_fields(const State *, float x, float z); int play_aim(const State *), play_box_time(const Play *), play_ship_wants(const Play *); float play_wheat_days(const State *), play_gdp(const State *);
void quay_at(const State *, float along, float back, float *x, float *z);
void scene_see(const State *, const Mesh *, const Eye *, uint32_t *list, uint32_t first, Scene *);
extern const char *const LAND_NAME[LANDS], *const LAND_SAYS[LANDS];
void land_name(uint32_t kind, uint32_t seed, char out[40]); // what this very island is called
// letters.c, ui.c
void letters_make(Type *, uint8_t *picture);
void desk(void *pen, int part, float y), atlas(void *pen), front(void *pen, float in), rank(void *pen, float in), books(void *pen, float in), goods(void *pen, float in), orders(void *pen, float in), bar(void *pen, float in), desk_plan(void *pen, uint32_t what), desk_step(void *pen, int deal); void orders_open(Ui *, int deal); int desk_serves(int aim), desk_has(uint32_t what, int drawer), orders_rows(void *pen, float x0, float x1, float y, float step, int draw, int *act); const char *dollars(char out[32], double cents); int good_art(int good); const char *nth(char out[16], int n); // 48th
const char *desk_port(const State *, char out[80]); uint32_t desk_port_look(void), desk_boat_look(void); int desk_road_look(int road); void desk_town(void *pen);
void ui_draw(State *, const Type *, const Face *, const View3 *, Quad *, Did *);
// game.c, dig.c, camera.c
float ground_at(const State *, float x, float z);
float solid_at(const State *, float x, float y, float z); // above 0 is solid ground
int dig_strike(State *, const float eye[3], const float dir[3], float r); // returns units dug
int dig_update(State *, Mesh *);
void dig_wake(State *);
int material_at(const State *, int x, int y, int z);
void player_place(State *, float x, float z, float yaw, float pitch);
void cam_ready(State *);
int cam_tick(State *, const Input *, uint32_t hit);
int cam_pick(const State *, float cx, float cy, float hit[3]); int lay_touch(const State *, const float eye[3], const float dir[3]); // which building a ray meets
void cam_view(State *, float alpha, float look_x, float look_y, View3 *);
int cam_point(const View3 *, float x, float y, float z, float at[2]); // where a place appears on the screen, like Input.cx and cy. 0: behind you
float cam_farthest(const State *);
const float (*route(int a, int b, int *n, int *budget))[3]; void routes_ready(void); // by sea, see routes.c
struct Earth_; const struct Earth_ *globe_map(void); int globe_ground(const float p[3], Ground *); void globe_plant(const Mesh *);
uint32_t globe_see(const State *, const Mesh *, const View3 *, float time, GlobeToy *, GlobeDraw *, uint32_t *draws);
void globe_build(GlobeMesh *, const Mesh *), globe_ready(State *), globe_view(State *, float alpha, View3 *);
int globe_tick(State *, const Input *, uint32_t hit), globe_point(const View3 *, const float p[3], float at[2]);
void globe_bent(float lon, float lat, float bend, float p[3], float east[3], float north[3], float up[3]), globe_show(State *, int view), globe_flat(State *, int flat);
extern const uint32_t MAT_COL[NMAT];
static inline uint32_t fx_first(int slot) { return VCAP - FX_SLOT * (3 - slot); }
static inline uint32_t dyn_first(int half) { return VCAP - FX_SLOT * 3 - DYN_HALF * (2 - half); }

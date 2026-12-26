// Window, Metal, input, hot reload, recording and picture mode. The game itself is in game.dylib.
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <AVFoundation/AVFoundation.h>
#include <dirent.h>
#include <dlfcn.h>
#include <simd/simd.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <pthread/qos.h>
#include "game.h"
#include "portrait.h"
#include "earth.h"
#include "old.h"
static int lone; // the showroom: one model at a time, never hidden for being close

#define SCALE 1.5 // the 3D picture, in pixels per point. The screen has 2, and text is drawn at 2. Lower is cooler.
#define NEAR_R 58.0f
#define FAR_R (st->world.kind == LAND_ZANZIBAR ? 2060.0f : 1330.0f) // the shadows of the whole island
typedef struct { simd_float4x4 vp, shadow[2], inv; simd_float4 eye, sun, fog, scan, mark, war[3]; simd_float4x4 hand; float pal[PALETTE][4]; } Frame;
typedef struct { uint32_t magic, version; uint64_t size; } FileHeader; // then everything in State that is saved, then the dug bricks
#define REC_MAGIC 0x36524446u
#define SAVE_MAGIC 0x31534446u

static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) * 1e-9; }
static struct timespec mtime(const char *p) { struct stat s; return stat(p, &s) ? (struct timespec){0} : s.st_mtimespec; }
static int newer(struct timespec a, struct timespec b) { return a.tv_sec != b.tv_sec ? a.tv_sec > b.tv_sec : a.tv_nsec > b.tv_nsec; }

@interface View : NSView @end
@interface App : NSObject <NSApplicationDelegate, NSWindowDelegate> @end

enum { PP_MODELS, PP_LAND, PP_CELLS, PP_DUG, PP_GRASS, PP_WATER, PP_SKY, PP_BALL, PP_DEEP, PP_TOY, PP_MINI, PP_S_BALL, PP_S_TOY, PP_S_MODELS, PP_S_LAND, PP_S_CELLS, PP_S_DUG, PP_POST, PP_SOFT, PP_UI, NPIPE };
static const char *const PIPE[NPIPE][2] = {{"scene_v", "scene_f"}, {"land_v", "land_f"}, {"cells_v", "land_f"}, {"dug_v", "land_f"}, {"grass_v", "grass_f"}, {"water_v", "water_f"}, {"sky_v", "sky_f"}, {"ball_v", "ball_f"}, {"sky_v", "deep_f"}, {"toy_v", "toy_f"}, {"mini_v", "mini_f"}, {"ball_s", 0}, {"toy_s", 0}, {"scene_s", 0}, {"land_s", 0}, {"cells_s", 0}, {"dug_s", 0}, {"post_v", "post_f"}, {"post_v", "soft_f"}, {"ui_v", "ui_f"}};
#define LIST (MAX_INST * 2u + 4096u) // numbers of the copies and patches seen by the camera and by both shadows

static App *app; static View *view; static NSWindow *win; static CAMetalLayer *layer;
static id<MTLDevice> dev; static id<MTLCommandQueue> queue; static id<MTLBuffer> verts, ixs, ballv, balli, statebuf, lists[3], quads[3], toybuf[3], landix; static Span land_lod[NLOD];
static id<MTLRenderPipelineState> stages[2][NPIPE], __strong *stage = stages[0]; static id<MTLDepthStencilState> ds_on, ds_sky, ds_shadow, ds_all;
static id<MTLTexture> msaa, depth, pic, sm_near, sm_far, t_land, t_soil, t_height, t_noise, t_detail, t_roads, t_ore, t_letters, t_minis, t_sketch, t_shore, soft, fog; static dispatch_semaphore_t inflight;
static void *lib; static const GameApi *game; static State *st; static size_t st_cap = sizeof(State); static Mesh mesh; static GlobeMesh ball;
static struct timespec t_dylib, t_shader, t_src; static _Atomic int building;
static uint32_t keys; static float look_x, look_y, zoom_in, slide[2], cur_x, cur_y; static View3 eye3; static int captured; static FILE *rec; static char status[160];
static simd_float3 near_c = {1e9f, 0, 0}; static int far_ready; static uint32_t tris; static int far_old, saving; static double saved_t;
static Type *type; static Face face = {.w = 1280, .h = 800}; static Did did; static uint32_t tap; static Order order; static float fly_to[3], down_x, down_y; static int pressed, numbers, bare; static char debug[400]; // tap: keys held for one tick by the menus. numbers: show the speed. bare: leave out the letters
static double acc, last_t, stat_t, worst, cpu_sum; static int frames, late; static _Atomic(double) gpu_ms; static double run_for, bench_t0; static int driving, step, failed; static double step_at;
static float *samples; static int nsamples;

static struct timespec shader_time(void) { const struct timespec a = mtime("shaders/scene.metal"), b = mtime("shaders/globe.metal"); return newer(a, b) ? a : b; }
static int load_shaders(void) {
    NSError *err = nil; NSString *shared = [NSString stringWithContentsOfFile:@"src/shared.h" encoding:NSUTF8StringEncoding error:&err], *src = [NSString stringWithContentsOfFile:@"shaders/scene.metal" encoding:NSUTF8StringEncoding error:&err], *ballsrc = [NSString stringWithContentsOfFile:@"shaders/globe.metal" encoding:NSUTF8StringEncoding error:&err];
    if (!src || !shared) return 0;
    t_shader = shader_time(); src = [[shared stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""] stringByAppendingFormat:@"\n#line 1\n%@\n#line 1 \"globe.metal\"\n%@", src, ballsrc];
    id<MTLLibrary> l = [dev newLibraryWithSource:src options:nil error:&err];
    if (!l) { fprintf(stderr, "shader: %s\n", err.localizedDescription.UTF8String); return 0; }
    static id<MTLRenderPipelineState> out[2][NPIPE]; static _Atomic int bad; bad = 0;
    dispatch_apply(2 * NPIPE, DISPATCH_APPLY_AUTO, ^(size_t n) { // once plain, once for surveys, all cores together
        const int i = (int)(n % NPIPE), shadow = !PIPE[i][1], last = i >= PP_POST; const bool chart = n >= NPIPE; if (chart && (shadow || last)) return;
        NSError *err = nil; MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new]; MTLFunctionConstantValues *c = [MTLFunctionConstantValues new]; [c setConstantValue:&chart type:MTLDataTypeBool atIndex:0];
        d.vertexFunction = [l newFunctionWithName:@(PIPE[i][0]) constantValues:c error:&err];
        if (!shadow) { d.fragmentFunction = [l newFunctionWithName:@(PIPE[i][1]) constantValues:c error:&err]; d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB; d.rasterSampleCount = last ? 1 : 4; }
        if (!last) d.depthAttachmentPixelFormat = shadow ? MTLPixelFormatDepth16Unorm : MTLPixelFormatDepth32Float;
        if (!(out[chart][i] = [dev newRenderPipelineStateWithDescriptor:d error:&err])) { fprintf(stderr, "pipeline %s: %s\n", PIPE[i][0], err.localizedDescription.UTF8String); bad = 1; }
    });
    if (bad) return 0;
    for (int k = 0; k < 2; k++) for (int i = 0; i < NPIPE; i++) stages[k][i] = out[k && out[1][i]][i];
    return 1;
}

static void wait_idle(void) { id<MTLCommandBuffer> c = [queue commandBuffer]; [c commit]; [c waitUntilCompleted]; }

// ---- files ----
static void save_path(char out[96], const char *end) { snprintf(out, 96, "saves/world-%u-%u.%s", st->world.kind, st->world.seed, end); }
static int put_state(FILE *f, uint32_t magic) { FileHeader h = {magic, STATE_VERSION, SAVED}; size_t n = st->world.nbricks; return fwrite(&h, sizeof h, 1, f) == 1 && fwrite(st, SAVED, 1, f) == 1 && fwrite(st->world.dig, sizeof st->world.dig[0], n, f) == n; }
static int get_state(FILE *f, uint32_t magic) { // all or nothing: a bad file leaves the game as it was
    FileHeader h; if (fread(&h, sizeof h, 1, f) != 1 || h.magic != magic || h.version < 5 || h.version > STATE_VERSION) return 0;
    const size_t before = offsetof(State, world.play), size = h.version == STATE_VERSION ? SAVED : h.version == 13 ? offsetof(State, world.nbid) + sizeof(int) : h.version == 12 ? offsetof(State, world.bid) : h.version == 11 ? offsetof(State, world.kept) : h.version >= 7 ? old_size(h.version) : h.size; if (h.size != size || (h.version < 7 && (size > before || size + 8 <= before))) return 0; // versions 5 and 6 had no country yet, only land. 7 was alone on the Earth, 8 had no warehouse, 9 no orders, 10 room for six buildings, 11 only remembered GDP per person
    State *in = calloc(1, SAVED + sizeof in->world.dig); size_t n = 0; int ok = 0;
    if (h.version < 11) { Old *o = calloc(1, sizeof *o); ok = fread(in, before < size ? before : size, 1, f) == 1 && (size <= before || fread(o, size - before, 1, f) == 1); if (size > before) old_open(in, o); free(o); } else ok = fread(in, size, 1, f) == 1;
    if (ok && h.version < 13) {
        memcpy(in->world.bid, in->world.trade.market.legacy, sizeof in->world.trade.market.legacy);
        for (int i = 0; i < 12; i++) if (in->world.bid[i].on) in->world.nbid = i + 1;
    }
    if (in->world.railway.count > SECTIONS) ok = 0;
    for (uint32_t j = 0; ok && j < in->world.railway.count; j++) {
        const Road *q = &in->world.railway.line[j];
        if (q->n < 2 || q->n > ROADP || q->works > FREE_END || q->joined > FREE_END) ok = 0;
    }
    if (in->world.nbid < 0 || in->world.nbid > BIDS) ok = 0;
    ok = ok && (n = in->world.nbricks) <= BRICKS && in->world.kind < LANDS && fread(in->world.dig, sizeof in->world.dig[0], n, f) == n;
    if (ok && h.version == 5) for (size_t i = 0; i < n; i++) { uint32_t q = in->world.where[i], off = (BX - 256) / 2; in->world.where[i] = (q / 65536 * BX + q / 256 % 256 + off) * BX + q % 256 + off; } // the world was 256 bricks wide then
    if (ok) { float known[KNOWS]; memcpy(known, st->ui.known, sizeof known); wait_idle(); memset(st, 0, offsetof(State, version)); memcpy(st->ui.known, known, sizeof known); memcpy(st, in, SAVED + n * sizeof in->world.dig[0]); game->wake(st); }
    free(in); return ok;
}
static int save_game(void) { // written beside the old one first, so a crash never ruins it
    if (!saving) return 1; char to[96], tmp[96]; save_path(to, "sav"); save_path(tmp, "tmp"); mkdir("saves", 0755); FILE *f = fopen(tmp, "wb"); if (!f) return 0;
    int ok = put_state(f, SAVE_MAGIC); ok &= fclose(f) == 0; if (ok) rename(tmp, to); else snprintf(status, sizeof status, "COULD NOT SAVE"); saved_t = now(); return ok;
}
static int load_save(const char *path) { // a save that can't be read is set aside, never deleted
    FILE *f = fopen(path, "rb"); if (!f) return 0; int ok = get_state(f, SAVE_MAGIC); fclose(f);
    if (!ok) { char aside[160]; snprintf(aside, sizeof aside, "%s.unreadable", path); rename(path, aside); printf("%s could not be read: kept as %s\n", path, aside); }
    return ok;
}
static struct timespec newest(const char *dir, const char *const *ends, char *name, size_t cap) { // the file changed last
    struct timespec best = {0}; DIR *d = opendir(dir); struct dirent *e;
    while (d && (e = readdir(d))) for (const char *const *q = ends; *q; q++) { size_t a = strlen(e->d_name), b = strlen(*q); if (a <= b || strcmp(e->d_name + a - b, *q)) continue;
        char p[512]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name); struct timespec t = mtime(p); if (newer(t, best)) { best = t; if (name) snprintf(name, cap, "%s", p); } }
    if (d) closedir(d); return best;
}

// ---- pictures the shaders read ----
static id<MTLTexture> picture2(MTLPixelFormat f, NSUInteger w, NSUInteger h, const void *bytes, NSUInteger px, BOOL mips) {
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:mips]; d.usage = MTLTextureUsageShaderRead; d.storageMode = MTLStorageModePrivate;
    id<MTLTexture> t = [dev newTextureWithDescriptor:d]; id<MTLBuffer> b = [dev newBufferWithBytes:bytes length:w * h * px options:MTLResourceStorageModeShared]; id<MTLCommandBuffer> cb = [queue commandBuffer]; id<MTLBlitCommandEncoder> e = [cb blitCommandEncoder];
    [e copyFromBuffer:b sourceOffset:0 sourceBytesPerRow:w * px sourceBytesPerImage:w * h * px sourceSize:MTLSizeMake(w, h, 1) toTexture:t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
    if (mips) [e generateMipmapsForTexture:t]; [e optimizeContentsForGPUAccess:t]; [e endEncoding]; [cb commit]; return t;
}
static id<MTLTexture> picture(MTLPixelFormat f, NSUInteger size, const void *bytes, NSUInteger px, BOOL mips) { return picture2(f, size, size, bytes, px, mips); }
static void write_globe(void) { game->globe(&ball, &mesh); t_shore = picture2(MTLPixelFormatRG8Unorm, SHORE_W, SHORE_H, ball.shore, 2, NO); }
static void take_portraits(void) { // the models on the buttons
    const NSUInteger w = MINIS * MINI, h = (NSUInteger)((PORTRAITS + MINIS - 1) / MINIS) * MINI; MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm_sRGB width:w height:h mipmapped:NO]; t.storageMode = MTLStorageModePrivate; t.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead; t_minis = [dev newTextureWithDescriptor:t];
    t.textureType = MTLTextureType2DMultisample; t.sampleCount = 4; t.storageMode = MTLStorageModeMemoryless; t.usage = MTLTextureUsageRenderTarget; id<MTLTexture> many = [dev newTextureWithDescriptor:t]; t.pixelFormat = MTLPixelFormatDepth32Float; id<MTLTexture> deep = [dev newTextureWithDescriptor:t];
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new]; d.colorAttachments[0].texture = many; d.colorAttachments[0].resolveTexture = t_minis; d.colorAttachments[0].loadAction = MTLLoadActionClear; d.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0); d.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve; d.depthAttachment.texture = deep; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.clearDepth = 0; d.depthAttachment.storeAction = MTLStoreActionDontCare;
    id<MTLCommandBuffer> cb = [queue commandBuffer]; id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setRenderPipelineState:stages[0][PP_MINI]]; [e setDepthStencilState:ds_on]; [e setVertexBuffer:verts offset:0 atIndex:0];
    for (int i = 0; i < PORTRAITS; i++) { const Portrait *q = &PORTRAIT[i]; const Span *o = &mesh.model[q->model].lod[0]; const float c = cosf(q->turn), s = sinf(q->turn), C = cosf(q->tilt), S = sinf(q->tilt); const simd_float3 ax[3] = {{c, 0, -s}, {-s * S, C, -c * S}, {s * C, S, c * C}}; simd_float3 lo = 1e9f, hi = -1e9f; if (!o->count) continue; // right, up and towards you
        for (uint32_t k = 0; k < o->count; k++) { const Vtx *v = &mesh.v[mesh.ix[o->first + k]]; const simd_float3 p = {v->p[0], v->p[1], v->p[2]}, x = {simd_dot(ax[0], p), simd_dot(ax[1], p), simd_dot(ax[2], p)}; lo = simd_min(lo, x); hi = simd_max(hi, x); }
        const simd_float3 mid = (lo + hi) / 2; const float zoom = 1.94f / fmaxf(hi.x - lo.x, hi.y - lo.y), z = .96f / (hi.z - lo.z); const Mini m = {{ax[0].x * zoom, ax[0].y * zoom, ax[0].z * zoom, -mid.x * zoom}, {ax[1].x * zoom, ax[1].y * zoom, ax[1].z * zoom, -mid.y * zoom}, {ax[2].x * z, ax[2].y * z, ax[2].z * z, .5f - mid.z * z}, q->a, q->b, {0}};
        [e setViewport:(MTLViewport){i % MINIS * MINI, i / MINIS * MINI, MINI, MINI, 0, 1}]; [e setVertexBytes:&m length:sizeof m atIndex:1]; [e setFragmentBytes:&m length:sizeof m atIndex:1]; [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:o->count indexType:MTLIndexTypeUInt32 indexBuffer:ixs indexBufferOffset:o->first * 4]; }
    [e endEncoding]; [cb commit];
}
static void upload(void) { // after the world was rebuilt
    static _Float16 half[GRID * GRID]; for (int i = 0; i < GRID * GRID; i++) half[i] = (_Float16)st->h[0][i];
    if (game->build(st, &mesh)) fprintf(stderr, "game: ran out of vertices, scene is incomplete\n"); write_globe();
    t_land = picture(MTLPixelFormatRGBA8Unorm, GRID, st->land, 4, YES); t_soil = picture(MTLPixelFormatRGBA8Unorm, GRID, st->soil, 4, YES); t_height = picture(MTLPixelFormatR16Float, GRID, half, 2, NO); t_noise = picture(MTLPixelFormatRGBA8Unorm, NOISE, mesh.noise, 4, YES); t_detail = picture(MTLPixelFormatRGBA8Unorm, NOISE, mesh.detail, 4, YES); t_roads = picture(MTLPixelFormatRGBA8Unorm, RMAP, st->roads, 4, YES); t_ore = picture(MTLPixelFormatRGBA8Unorm, OMAP, st->ore, 4, NO);
    far_ready = 0; near_c.x = 1e9f; take_portraits();
}
static void new_world(uint32_t kind, uint32_t seed) { double t = now(); wait_idle(); game->start(st, kind, seed); upload(); snprintf(status, sizeof status, "world %u-%u in %.0f ms, %u things", kind, seed, (now() - t) * 1e3, st->ninst); printf("%s\n", status); }

static void write_letters(void) { // the letters are drawn once, at every start
    uint8_t *p = malloc(LETW * LETH); game->letters(type, p); MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm width:LETW height:LETH mipmapped:NO]; d.usage = MTLTextureUsageShaderRead; d.storageMode = MTLStorageModeShared;
    t_letters = [dev newTextureWithDescriptor:d]; [t_letters replaceRegion:MTLRegionMake2D(0, 0, LETW, LETH) mipmapLevel:0 withBytes:p bytesPerRow:LETW]; free(p);
}
static int load_game(void) {
    NSError *err = nil; static int gen; struct timespec stamp = mtime("build/game.dylib");
    NSString *copy = [NSString stringWithFormat:@"build/live-%d-%d.dylib", getpid(), gen++]; // a fresh name, or macOS keeps the old code
    [NSFileManager.defaultManager removeItemAtPath:copy error:nil];
    if (![NSFileManager.defaultManager copyItemAtPath:@"build/game.dylib" toPath:copy error:&err]) { fprintf(stderr, "game: %s\n", err.localizedDescription.UTF8String); return 0; }
    void *h = dlopen([NSURL fileURLWithPath:copy].path.UTF8String, RTLD_NOW | RTLD_LOCAL); unlink(copy.fileSystemRepresentation);
    const GameApi *(*get)(void) = h ? (const GameApi *(*)(void))dlsym(h, "game_api") : NULL;
    if (!get) { fprintf(stderr, "game: %s\n", dlerror()); if (h) dlclose(h); return 0; }
    const GameApi *g = get(); if (g->layout != LAYOUT) { t_dylib = stamp; snprintf(status, sizeof status, "RESTART NEEDED: the game's memory layout changed"); printf("%s\n", status); dlclose(h); return 0; }
    double t = now(); int first = !game; wait_idle(); void *old = lib; lib = h; game = g; t_dylib = stamp; write_letters();
    if (!first) { game->wake(st); upload(); snprintf(status, sizeof status, "reloaded in %.0f ms", (now() - t) * 1e3); printf("%s\n", status); } // the world is rebuilt from code; you stay put
    if (old) dlclose(old);
    return 1;
}
static void last_save(char *name, size_t cap) { // your country, always. The islands you only looked at keep saves of their own, and older games kept theirs in island.sav
    snprintf(name, cap, "saves/world-%u-1.sav", LAND_ZANZIBAR); if (access(name, F_OK)) *name = 0;
}
static struct timespec newest_src(void) { static const char *const E[] = {".c", ".h", 0}; return newest("src", E, NULL, 0); }
static void hot_reload(void) { // called twice a second
    if (newer(shader_time(), t_shader)) { double t = now(); t_shader = shader_time(); snprintf(status, sizeof status, load_shaders() ? "shaders reloaded in %.0f ms" : "SHADER ERROR, see terminal", (now() - t) * 1e3); printf("%s\n", status); }
    struct timespec s = newest_src();
    if (newer(s, t_src) && !building) { t_src = s; building = 1; double t = now();
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ int r = system("make -s -j8 build/game.dylib"); double ms = (now() - t) * 1e3;
            dispatch_async(dispatch_get_main_queue(), ^{ building = 0; printf(r ? "compile failed\n" : "compiled in %.0f ms\n", ms); if (r) snprintf(status, sizeof status, "COMPILE ERROR, see terminal"); }); }); }
    if (!building && newer(mtime("build/game.dylib"), t_dylib)) load_game();
}

static id<MTLTexture> target(MTLPixelFormat f, int w, int h, int samples_, MTLStorageMode mode, MTLTextureUsage use) {
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:NO];
    d.sampleCount = samples_; d.textureType = samples_ > 1 ? MTLTextureType2DMultisample : MTLTextureType2D; d.storageMode = mode; d.usage = use; return [dev newTextureWithDescriptor:d];
}

// ---- drawing ----
static simd_float4x4 light(simd_float3 sun, simd_float3 c, float r, float depth_r) {
    simd_float3 x = simd_normalize(simd_cross((simd_float3){0, 1, 0}, sun)), y = simd_cross(sun, x);
    return (simd_float4x4){{{x.x / r, y.x / r, -sun.x / (2 * depth_r), 0}, {x.y / r, y.y / r, -sun.y / (2 * depth_r), 0}, {x.z / r, y.z / r, -sun.z / (2 * depth_r), 0},
        {-simd_dot(x, c) / r, -simd_dot(y, c) / r, .5f + simd_dot(sun, c) / (2 * depth_r), 1}}};
}
static Eye look_from(simd_float4x4 m, simd_float3 eye, float zoom, int shadow) {
    simd_float4x4 t = simd_transpose(m); simd_float4 pl[5] = {t.columns[3] + t.columns[0], t.columns[3] - t.columns[0], t.columns[3] + t.columns[1], t.columns[3] - t.columns[1], t.columns[3]};
    Eye e = {.planes = shadow ? 4 : 5, .eye = {eye.x, eye.y, eye.z}, .zoom = zoom, .shadow = shadow}; for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) e.plane[i][k] = pl[i][k]; return e;
}
static int column_seen(const Eye *e, uint32_t q) { // an 8 m column of dug land
    float lo[3] = {q % BX * 8.f - WORLD / 2, DIG_Y0, q / BX * 8.f - WORLD / 2}, hi[3] = {lo[0] + 8, DIG_Y0 + BY * 8, lo[2] + 8};
    for (int i = 0; i < e->planes; i++) { const float *p = e->plane[i]; if (p[0] * (p[0] > 0 ? hi[0] : lo[0]) + p[1] * (p[1] > 0 ? hi[1] : lo[1]) + p[2] * (p[2] > 0 ? hi[2] : lo[2]) + p[3] < 0) return 0; }
    return 1;
}
static int slot; static uint32_t listed;
static void draw_world(id<MTLRenderCommandEncoder> e, const Eye *eye, uint32_t *count) { // the same for the picture and both shadows
    static Scene s; uint32_t n = 0; const int P = eye->shadow ? PP_S_MODELS : PP_MODELS; game->see(st, &mesh, eye, lists[slot].contents, listed, &s); listed += s.used;
    [e setVertexBuffer:verts offset:0 atIndex:0]; [e setVertexBuffer:lists[slot] offset:0 atIndex:3]; [e setVertexBuffer:statebuf offset:offsetof(State, h) atIndex:4]; [e setVertexBuffer:statebuf offset:offsetof(State, inst) atIndex:5]; [e setVertexBuffer:statebuf offset:offsetof(State, hole) atIndex:6];
    [e setRenderPipelineState:stage[P]];
    for (uint32_t i = 0; i < s.ndraw; i++) { const Draw *d = &s.draw[i]; const Span *o = &mesh.model[d->model].lod[d->lod]; [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:o->count indexType:MTLIndexTypeUInt32 indexBuffer:ixs indexBufferOffset:o->first * 4 instanceCount:d->count baseVertex:0 baseInstance:d->first]; n += o->count / 3 * d->count; }
    [e setRenderPipelineState:stage[P + PP_LAND - PP_MODELS]];
    for (int l = 0; l < NLOD; l++) if (s.patch[l].count) { [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:land_lod[l].count indexType:MTLIndexTypeUInt16 indexBuffer:landix indexBufferOffset:land_lod[l].first * 2 instanceCount:s.patch[l].count baseVertex:0 baseInstance:s.patch[l].first]; n += land_lod[l].count / 3 * s.patch[l].count; }
    if (s.dug.count) { [e setRenderPipelineState:stage[P + PP_CELLS - PP_MODELS]]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:PATCH * PATCH * 6 instanceCount:s.dug.count baseInstance:s.dug.first]; n += PATCH * PATCH * 2 * s.dug.count; }
    if (mesh.ndug) { [e setRenderPipelineState:stage[P + PP_DUG - PP_MODELS]]; for (uint32_t i = 0; i < mesh.ndug; i++) { const Span *c = &mesh.col[mesh.dug[i]]; if (c->count && column_seen(eye, mesh.dug[i])) { [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:c->first vertexCount:c->count]; n += c->count / 3; } } }
    if (count) *count = n;
}
static void draw_shadow(id<MTLCommandBuffer> cb, id<MTLTexture> t, simd_float4x4 m, simd_float3 eye, float zoom, int which) {
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new]; d.depthAttachment.texture = t; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.storeAction = MTLStoreActionStore; d.depthAttachment.clearDepth = 1;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setDepthStencilState:ds_shadow]; [e setDepthClipMode:MTLDepthClipModeClamp]; [e setVertexBytes:&m length:sizeof m atIndex:1];
    Eye k = look_from(m, eye, zoom, which); draw_world(e, &k, NULL); [e endEncoding];
}

static void soften(id<MTLCommandBuffer> cb) {
    for (int i = 0; i < 2; i++) { // twice smaller and softer: for the menus
        MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new]; d.colorAttachments[0].texture = i ? fog : soft; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionStore;
        id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setRenderPipelineState:stage[PP_SOFT]]; [e setFragmentTexture:i ? soft : pic atIndex:0]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; [e endEncoding]; }
}
static void draw_toys(id<MTLRenderCommandEncoder> e, int pipe, const GlobeDraw *q, uint32_t n) {
    [e setRenderPipelineState:stage[pipe]]; [e setVertexBuffer:verts offset:0 atIndex:0]; [e setVertexBuffer:toybuf[slot] offset:0 atIndex:3];
    for (uint32_t i = 0; i < n; i++) if (pipe == PP_TOY || q[i].shade) { [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:q[i].mesh.count indexType:MTLIndexTypeUInt32 indexBuffer:ixs indexBufferOffset:q[i].mesh.first * 4 instanceCount:q[i].count baseVertex:0 baseInstance:q[i].first]; if (pipe == PP_TOY) tris += q[i].mesh.count / 3 * q[i].count; }
}
static void draw_globe(id<MTLCommandBuffer> cb, Frame *F, simd_float3 sun, float px) { // the whole Earth instead of the island
    GlobeLook u = st->globe.u; u.px = px; u.hover = st->globe.hover; u.bend = eye3.bend > .9999f ? 1 : eye3.bend; const simd_float3 at = {eye3.at[0], eye3.at[1], eye3.at[2]}; const float r = eye3.bend < 1 ? eye3.dist * GLOBE_R * .85f : fminf(eye3.dist * GLOBE_R * .85f, GLOBE_R * 1.06f), in = eye3.bend < 1 ? 1 : r / (GLOBE_R * 1.06f); F->shadow[0] = light(sun, at * (1 - in), r, GLOBE_R * 1.3f); F->fog.x = r / NEAR_R; tris = 0; static GlobeDraw toys[MODELS + 1]; uint32_t ntoys = 0; game->globe_see(st, &mesh, &eye3, F->eye.w, toybuf[slot].contents, toys, &ntoys); // the shadows cover what you look at
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new]; d.depthAttachment.texture = sm_near; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.storeAction = MTLStoreActionStore; d.depthAttachment.clearDepth = 1;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setDepthStencilState:ds_shadow]; [e setDepthClipMode:MTLDepthClipModeClamp]; [e setRenderPipelineState:stage[PP_S_BALL]]; [e setVertexBuffer:ballv offset:0 atIndex:0]; [e setVertexBytes:&F->shadow[0] length:sizeof F->shadow[0] atIndex:1]; [e setVertexBytes:&u length:sizeof u atIndex:2];
    const int halves = eye3.bend < 1 ? 1 : 2; for (int i = 0; i < 2 * halves; i++) { const Span *q = &ball.part[i / halves][i % halves]; [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:q->count indexType:MTLIndexTypeUInt32 indexBuffer:balli indexBufferOffset:q->first * 4]; } draw_toys(e, PP_S_TOY, toys, ntoys); [e endEncoding];
    d = [MTLRenderPassDescriptor new]; d.colorAttachments[0].texture = msaa; d.colorAttachments[0].resolveTexture = pic; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve; d.depthAttachment.texture = depth; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.clearDepth = 0; d.depthAttachment.storeAction = MTLStoreActionDontCare;
    e = [cb renderCommandEncoderWithDescriptor:d]; id<MTLTexture> tex[6] = {sm_near, sm_far, t_shore, t_soil, t_height, t_noise}; [e setFragmentTextures:tex withRange:NSMakeRange(0, 6)]; [e setVertexBytes:F length:sizeof *F atIndex:1]; [e setFragmentBytes:F length:sizeof *F atIndex:1]; [e setVertexBytes:&u length:sizeof u atIndex:2]; [e setFragmentBytes:&u length:sizeof u atIndex:2];
    [e setDepthStencilState:ds_all]; [e setRenderPipelineState:stage[PP_DEEP]]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e setDepthStencilState:ds_on]; [e setRenderPipelineState:stage[PP_BALL]]; [e setVertexBuffer:ballv offset:0 atIndex:0]; for (int i = 0; i < 3 * halves; i++) { const Span *q = &ball.part[i / halves][i % halves]; [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:q->count indexType:MTLIndexTypeUInt32 indexBuffer:balli indexBufferOffset:q->first * 4]; tris += q->count / 3; }
    draw_toys(e, PP_TOY, toys, ntoys); [e endEncoding]; soften(cb);
}

static void refresh(void) { // you built something: send the changed piece of land to the graphics card
    float *f = st->fresh; if (f[2] <= f[0] || f[3] <= f[1]) return;
    static _Float16 half[GRID * GRID]; const int gx0 = (int)fmaxf((f[0] + WORLD / 2) / CELL - 2, 0), gz0 = (int)fmaxf((f[1] + WORLD / 2) / CELL - 2, 0), gx1 = (int)fminf((f[2] + WORLD / 2) / CELL + 3, GRID), gz1 = (int)fminf((f[3] + WORLD / 2) / CELL + 3, GRID), S = RMAP / WORLD, rx0 = gx0 * CELL * S, rz0 = gz0 * CELL * S, rx1 = (int)fminf(gx1 * CELL * S, RMAP), rz1 = (int)fminf(gz1 * CELL * S, RMAP);
    for (int j = gz0; j < gz1; j++) for (int i = gx0; i < gx1; i++) half[j * GRID + i] = (_Float16)st->h[j][i];
    struct { __strong id<MTLTexture> t; const uint8_t *from; int side, px, x0, z0, x1, z1; } P[4] = {{t_land, (uint8_t *)st->land, GRID, 4, gx0, gz0, gx1, gz1}, {t_soil, (uint8_t *)st->soil, GRID, 4, gx0, gz0, gx1, gz1}, {t_height, (uint8_t *)half, GRID, 2, gx0, gz0, gx1, gz1}, {t_roads, (uint8_t *)st->roads, RMAP, 4, rx0, rz0, rx1, rz1}};
    id<MTLCommandBuffer> cb = [queue commandBuffer]; id<MTLBlitCommandEncoder> e = [cb blitCommandEncoder];
    for (int k = 0; k < 4; k++) { const int w = P[k].x1 - P[k].x0, h = P[k].z1 - P[k].z0; if (w <= 0 || h <= 0) continue; const NSUInteger row = (NSUInteger)(w * P[k].px); id<MTLBuffer> b = [dev newBufferWithLength:row * (NSUInteger)h options:MTLResourceStorageModeShared]; for (int j = 0; j < h; j++) memcpy((uint8_t *)b.contents + (NSUInteger)j * row, P[k].from + ((size_t)(P[k].z0 + j) * (size_t)P[k].side + (size_t)P[k].x0) * (size_t)P[k].px, row);
        [e copyFromBuffer:b sourceOffset:0 sourceBytesPerRow:row sourceBytesPerImage:row * (NSUInteger)h sourceSize:MTLSizeMake((NSUInteger)w, (NSUInteger)h, 1) toTexture:P[k].t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake((NSUInteger)P[k].x0, (NSUInteger)P[k].z0, 0)]; if (P[k].t.mipmapLevelCount > 1) [e generateMipmapsForTexture:P[k].t]; }
    [e endEncoding]; [cb commit]; memset(f, 0, sizeof st->fresh); near_c.x = 1e9f; far_old = 1;
}
static void sync_world(float ahead) { slot = (slot + 1) % 3; if (game->update(st, &mesh, slot, ahead)) { near_c.x = 1e9f; far_old = 1; } refresh(); }
// Drawing the island is nearly all of the heat. The menus and the pointer keep 60 pictures a second, but while the camera stands still above the island, the island itself makes do with 30, with 15 behind a page, and with 4 while the game is paused.
static int may_rest, worlds, pictures; // may_rest: set by the window, never for --shots. worlds: how often the island was drawn, out of so many pictures
static int paused(void) { return st->world.play.made && !st->world.play.speed && !face.front && face.fade <= 0; }
static int rests(const View3 *v) { // may the last picture of the island stay for this one?
    static View3 was; static Did at; static float x, y; static int age; const float far = fmaxf(v->dist, 10) * 2e-4f; pictures++;
    int same = may_rest && v->foot < .01f && was.foot < .01f && !v->globe && !st->gunner.on && ++age < (paused() ? 15 : did.hot & HOT_COVER ? 4 : 2) && !(paused() && near_c.x > 1e8f);
    for (int i = 0; i < 3; i++) same &= fabsf(v->eye[i] - was.eye[i]) < far && fabsf(v->at[i] - was.at[i]) < far; same &= fabsf(v->yaw - was.yaw) < 2e-4f && fabsf(v->pitch - was.pitch) < 2e-4f && fabsf(v->fov - was.fov) < 2e-4f;
    same &= !memcmp(at.scan, did.scan, sizeof at.scan) && !memcmp(at.mark, did.mark, sizeof at.mark) && !memcmp(at.war, did.war, sizeof at.war) && !(st->ui.tool && !(did.hot & HOT_COVER) && (x != face.x || y != face.y)); // what you are about to build follows your hand
    if (!same) was = *v, at = did, x = face.x, y = face.y, age = 0, worlds++;
    return same;
}
static id<MTLCommandBuffer> render(id<MTLTexture> dst, float alpha, float time, id<CAMetalDrawable> present) {
    static int drawn; int w = (int)lrint(dst.width * SCALE / 2), h = (int)lrint(dst.height * SCALE / 2);
    if (!pic || (int)pic.width != w || (int)pic.height != h) { drawn = 0; msaa = target(MTLPixelFormatBGRA8Unorm_sRGB, w, h, 4, MTLStorageModeMemoryless, MTLTextureUsageRenderTarget); depth = target(MTLPixelFormatDepth32Float, w, h, 4, MTLStorageModeMemoryless, MTLTextureUsageRenderTarget); pic = target(MTLPixelFormatBGRA8Unorm_sRGB, w, h, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); soft = target(MTLPixelFormatBGRA8Unorm_sRGB, (w + 7) / 8, (h + 7) / 8, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); fog = target(MTLPixelFormatBGRA8Unorm_sRGB, (w + 31) / 32, (h + 31) / 32, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); }
    const float open = face.front ? 1 : face.fade > 0 ? face.fade * face.fade * (3 - 2 * face.fade) : 0; const Cam mine = st->world.cam; if (open > 0) { // the start screen looks at the island from its own place, then flies to where you were
        const Yard *q = &st->town.port; Pose a = mine.mode == CAM_FOOT || !mine.mode ? st->world.cam.goal : mine.now, b = {.at = {q->x - q->ox * 130 + q->ax * 90, 0, q->z - q->oz * 130 + q->az * 90}, .yaw = a.yaw, .tilt = .17f, .dist = 330}; b.yaw = atan2f(-q->ox, q->oz) + .5f + .10f * sinf(face.since * .05f);
        float d = remainderf(b.yaw - a.yaw, 6.2831853f); Pose o; for (int i = 0; i < 3; i++) o.at[i] = a.at[i] + (b.at[i] - a.at[i]) * open; o.yaw = a.yaw + d * open; o.tilt = a.tilt + (b.tilt - a.tilt) * open; o.dist = a.dist + (b.dist - a.dist) * open; o.lift = a.lift * (1 - open); o.foot = a.foot * (1 - open); st->world.cam.now = st->world.cam.prev = o; }
    const Player *p = &st->player; game->view(st, alpha, look_x, look_y, &eye3); st->world.cam = mine; simd_float3 eye = {eye3.eye[0], eye3.eye[1], eye3.eye[2]};
    float yaw = eye3.yaw, pitch = eye3.pitch, cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    simd_float3 r = {cy, 0, sy}, fwd = {sy * cp, sp, -cy * cp}, u = simd_cross(r, fwd);
    static float fov; if (!fov || eye3.foot < 1) fov = eye3.fov; fov += (eye3.fov - fov) * .12f; // view widens a little at speed
    float f = 1 / tanf(.5f * fov), a = (float)w / h, zn = .12f, zoom = f / 2.5f * h / 1200;
    simd_float4x4 V = {{{r.x, u.x, -fwd.x, 0}, {r.y, u.y, -fwd.y, 0}, {r.z, u.z, -fwd.z, 0}, {-simd_dot(r, eye), -simd_dot(u, eye), simd_dot(fwd, eye), 1}}};
    simd_float4x4 P = {{{f / a, 0, 0, 0}, {0, f, 0, 0}, {0, 0, 0, -1}, {0, 0, zn, 0}}}; // reversed depth, no far limit
    static Frame F; simd_float3 sun = simd_normalize((simd_float3){st->world.kind == LAND_ZANZIBAR ? -.62f : .62f, .66f, .42f}); memcpy(F.pal, mesh.pal, sizeof F.pal);
    if (eye3.globe) { const simd_float3 R = {eye3.right[0], eye3.right[1], eye3.right[2]}, U = {eye3.up[0], eye3.up[1], eye3.up[2]}, W = {eye3.fwd[0], eye3.fwd[1], eye3.fwd[2]}; V = (simd_float4x4){{{R.x, U.x, -W.x, 0}, {R.y, U.y, -W.y, 0}, {R.z, U.z, -W.z, 0}, {-simd_dot(R, eye), -simd_dot(U, eye), simd_dot(W, eye), 1}}}; sun = (simd_float3){eye3.sun[0], eye3.sun[1], eye3.sun[2]}; }
    F.vp = simd_mul(P, V); F.inv = simd_inverse(F.vp); F.eye = simd_make_float4(eye, time); F.sun = simd_make_float4(sun, st->town.port.ax); F.fog.y = st->town.port.az; F.fog.z = eye3.foot; F.fog.w = .00019f - .00014f * fminf(fmaxf(eye.y - 60, 0) / 900, 1); // thinner air when you look down
    game->ui(st, type, &face, &eye3, quads[slot].contents, &did); memcpy(&F.scan, did.scan, sizeof did.scan); memcpy(&F.mark, did.mark, sizeof did.mark); memcpy(&F.war, did.war, sizeof did.war); stage = stages[did.scan[3] > 0 || did.mark[3] > 0 || did.war[1][3] > 0];
    if (did.map || !t_sketch) { static _Float16 half[SKETCH * SKETCH]; for (int i = 0; i < SKETCH * SKETCH; i++) half[i] = (_Float16)st->sketch[0][i]; t_sketch = picture(MTLPixelFormatR16Float, SKETCH, half, 2, NO); }
    id<MTLCommandBuffer> cb = [queue commandBuffer]; uint32_t *list = lists[slot].contents; list[0] = st->cell[NPATCH * NPATCH]; listed = 1; // number 0: a copy that is not moved or turned
    if (eye3.globe) { draw_globe(cb, &F, sun, 2 * tanf(.5f * fov) / h); drawn = 0; near_c.x = 1e9f; far_old = 1; }
    else if (!drawn || !((did.hot & HOT_STILL) || rests(&eye3))) { drawn = 1; // behind a page that covers everything, the last picture will do
    // Shadows are only redrawn when you walk far enough or dig. Digging is always close, so the far one can wait.
    // On foot the sharp shadows sit around you; from above, around what you look at, wider as you climb.
    static float near_r = NEAR_R; float dist = eye3.dist * (1 - eye3.foot), want = dist < 45 ? NEAR_R : dist < 95 ? 100 : dist < 200 ? 190 : 330;
    simd_float3 mid = eye + ((simd_float3){eye3.at[0], eye3.at[1], eye3.at[2]} - eye) * (1 - eye3.foot); if (want != near_r) { near_r = want; near_c.x = 1e9f; }
    int moved = simd_distance(near_c, mid) > near_r * .12f;
    if (moved && far_old) far_ready = far_old = 0;
    if (!far_ready) { F.shadow[1] = light(sun, (simd_float3){0, 0, 0}, FAR_R, FAR_R * 1.2f); draw_shadow(cb, sm_far, F.shadow[1], eye, 1, 2); far_ready = 1; }
    if (moved) { near_c = mid; F.fog.x = near_r / NEAR_R; F.shadow[0] = light(sun, mid, near_r, 260 + near_r); draw_shadow(cb, sm_near, F.shadow[0], eye, zoom, 1); }
    float sw = p->swing ? (p->swing + alpha) : 0, q = sw < SWING_HIT ? sw / SWING_HIT : 1 - (sw - SWING_HIT) / (SWING_LEN - SWING_HIT); q = fmaxf(q, 0);
    float tilt = .18f + (sw && sw < SWING_HIT ? .75f * sinf(q * 3.1416f) * (1 - q) : 0) - 1.15f * q * q, ct = cosf(tilt), stt = sinf(tilt), cz = cosf(.22f), sz = sinf(.22f);
    simd_float3 hx = r * cz + u * sz, hy0 = u * cz - r * sz, hy = hy0 * ct - fwd * stt, hz = -fwd * ct - hy0 * stt, ho = eye + r * .46f + u * (-.44f - .02f * q - .75f * (1 - p->axe) * (1 - p->axe)) + fwd * (.72f + .10f * q);
    if (st->gunner.on) { // your rifle: it kicks when you shoot, dips while you walk or load, and drops with you behind the sandbags
        const Gunner *g = &st->gunner; const float load = g->load ? sinf(3.1416f * fmaxf(1 - (float)g->load / GUN_LOADS, 0)) : 0, go = hypotf(p->vel[0], p->vel[1]), step = (float)(p->tick % 12000) / 120, away = fmaxf(load, .55f * g->duck), a = .05f * g->kick - .5f * away, b = .35f * away;
        const simd_float3 y0 = u * cosf(b) + r * sinf(b), x0 = r * cosf(b) - u * sinf(b), z0 = -fwd * cosf(a) - y0 * sinf(a); hx = x0; hy = y0 * cosf(a) - fwd * sinf(a); hz = z0;
        ho = eye + r * (.15f + .006f * sinf(step * 7) * fminf(go / 4, 1)) + u * (-.135f - .13f * away + .007f * fabsf(cosf(step * 7)) * fminf(go / 4, 1) + .002f * sinf(step * 1.7f)) + fwd * (.47f - .055f * g->kick); }
    F.hand = (simd_float4x4){{simd_make_float4(hx, 0), simd_make_float4(hy, 0), simd_make_float4(hz, 0), simd_make_float4(ho, 1)}};
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new];
    d.colorAttachments[0].texture = msaa; d.colorAttachments[0].resolveTexture = pic; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
    d.depthAttachment.texture = depth; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.clearDepth = 0; d.depthAttachment.storeAction = MTLStoreActionDontCare;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setVertexBytes:&F length:sizeof F atIndex:1]; [e setFragmentBytes:&F length:sizeof F atIndex:1];
    id<MTLTexture> tex[9] = {sm_near, sm_far, t_land, t_soil, t_height, t_noise, t_detail, t_roads, t_ore}; [e setFragmentTextures:tex withRange:NSMakeRange(0, 9)]; [e setVertexTextures:tex withRange:NSMakeRange(0, 9)]; [e setDepthStencilState:ds_on];
    Eye k = look_from(F.vp, eye, zoom, 0); k.clear = lone ? 0 : 9 * (1 - eye3.foot); k.folded = did.scan[3] > .999f && did.scan[2] >= 3600; draw_world(e, &k, &tris);
    [e setRenderPipelineState:stage[PP_MODELS]];
    if (mesh.fx_count) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:fx_first(slot) vertexCount:mesh.fx_count instanceCount:1 baseInstance:0];
    if (!p->fly && eye3.foot > .98f && (p->axe > 0 || st->gunner.on)) { const Span *o = &mesh.model[st->gunner.on ? mesh.rifle : mesh.hand].lod[0]; [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:o->count indexType:MTLIndexTypeUInt32 indexBuffer:ixs indexBufferOffset:o->first * 4 instanceCount:1 baseVertex:0 baseInstance:0]; }
    if (eye3.foot > .5f || dist < 70) { [e setRenderPipelineState:stage[PP_GRASS]]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:45 instanceCount:TUFTS * TUFTS]; tris += TUFTS * TUFTS * 15; }
    [e setRenderPipelineState:stage[PP_WATER]]; [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    [e setRenderPipelineState:stage[PP_SKY]]; [e setDepthStencilState:ds_sky]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; [e endEncoding]; soften(cb); }
    // Up to the screen's own resolution, and the menus on top.
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new]; d.colorAttachments[0].texture = dst; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setRenderPipelineState:stage[PP_POST]]; [e setFragmentTexture:pic atIndex:0]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    if (did.n) { simd_float4 screen = {face.w, face.h, dst.width / face.w, bare}; id<MTLTexture> t[7] = {pic, soft, t_letters, t_sketch, fog, t_noise, t_minis}; [e setRenderPipelineState:stage[PP_UI]]; [e setFragmentTextures:t withRange:NSMakeRange(0, 7)]; [e setVertexBuffer:quads[slot] offset:0 atIndex:0]; [e setVertexBytes:&screen length:sizeof screen atIndex:1]; [e setFragmentBytes:&screen length:sizeof screen atIndex:1]; [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:did.n]; }
    [e endEncoding];
    if (present) [cb presentDrawable:present]; return cb;
}

static void record(void) { // every second of play can be replayed exactly
    if (rec) fclose(rec);
    rename("build/last.rec", "build/previous.rec"); if ((rec = fopen("build/last.rec", "wb"))) put_state(rec, REC_MAGIC);
}
static void go_to(uint32_t kind, uint32_t seed) { // another island: pick up where you left it, or start there
    save_game(); char path[96]; snprintf(path, sizeof path, "saves/world-%u-%u.sav", kind, seed); if (load_save(path)) upload(); else new_world(kind, seed);
    if (rec) record(); face.fade = 0;
}
static void fresh(void) { // a new game: the old island is put away, never deleted
    if (!save_game()) return; char from[96], to[128]; snprintf(from, sizeof from, "saves/world-%u-1.sav", LAND_ZANZIBAR); mkdir("saves/old", 0755);
    if (saving && !access(from, F_OK)) { int n = 1; do snprintf(to, sizeof to, "saves/old/zanzibar-%d.sav", n); while (!access(to, F_OK) && ++n < 10000); if (!access(to, F_OK) || rename(from, to)) { snprintf(status, sizeof status, "COULD NOT PUT THE OLD GAME AWAY"); return; } }
    new_world(LAND_ZANZIBAR, 1); if (rec) record();
}

static int cmpf(const void *a, const void *b) { float x = *(float *)a, y = *(float *)b; return (x > y) - (x < y); }

static int still(void) { return face.front || st->ui.tool >= TOOL_MENU; } // the start screen or the Esc menu: time stops
static int above(void) { return st->world.cam.mode == CAM_ABOVE; }

static int click_point(const View3 *v, float x, float y, float z, float at[2]) { // the inverse of ray()
    float t = tanf(v->fov / 2), sy = sinf(v->yaw), cz = cosf(v->yaw), sp = sinf(v->pitch), cp = cosf(v->pitch), dx = x - v->eye[0], dy = y - v->eye[1], dz = z - v->eye[2], f = dx * sy * cp + dy * sp - dz * cz * cp;
    if (f < 1) return 0;
    at[0] = (dx * cz + dz * sy) / (f * t); at[1] = (-dx * sy * sp + dy * cp + dz * cz * sp) / (f * t); return 1;
}
@implementation View
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (CALayer *)makeBackingLayer { return layer; }
- (void)setFrameSize:(NSSize)s { [super setFrameSize:s]; layer.contentsScale = 2; layer.drawableSize = CGSizeMake(fmax(16, s.width * 2), fmax(16, s.height * 2)); }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return driving; } // the test's clicks count even while you work in another window
- (void)capture:(int)on { if (captured == on) return; captured = on; keys = 0; if (driving) return; CGAssociateMouseAndMouseCursorPosition(!on); if (on) [NSCursor hide]; else [NSCursor unhide]; }
static int dragged; // this press has moved: it is no click any more, also when it ends where it began
static void slipped(void) { dragged |= hypotf(cur_x - down_x, cur_y - down_y) >= PRESS_SLIP; }
- (void)mouseDown:(NSEvent *)e { [self at:e]; dragged = 0; if (did.hot & HOT_GRIP) { down_x = cur_x; down_y = cur_y; pressed = 1; face.held = 1; return; } if (did.hot & HOT_PAINT && !(did.hot & (HOT_HAND | HOT_COVER)) && !(e.modifierFlags & NSEventModifierFlagControl)) { down_x = cur_x; down_y = cur_y; pressed = 1; face.held = 1; return; } if (still()) { down_x = cur_x; down_y = cur_y; pressed = 1; return; } down_x = cur_x; down_y = cur_y; pressed = 1; if (above()) { if (!(did.hot & HOT_COVER) && (!(did.hot & HOT_HAND) || did.hot & HOT_SIGN) && !(st->globe.on && e.modifierFlags & NSEventModifierFlagControl)) keys |= e.modifierFlags & NSEventModifierFlagControl ? K_GRAB : K_GRAB | K_SLIDE; } else if (captured) keys |= K_DIG; else [self capture:1]; }
- (void)mouseUp:(NSEvent *)e { [self at:e]; slipped(); if ((above() || still()) && pressed && !dragged) face.click = 1; else if (face.held) face.drop = 1; face.held = pressed = 0; keys &= ~(K_DIG | K_GRAB | K_SLIDE); } // a click is a press that did not become a drag
- (void)rightMouseDown:(NSEvent *)e { [self at:e]; down_x = cur_x; down_y = cur_y; dragged = 0; if (above() && !still() && !st->globe.on && !(did.hot & HOT_COVER)) keys |= K_GRAB; } // with a mouse the other button turns the island. macOS may also send Control and a press this way
- (void)rightMouseUp:(NSEvent *)e { keys &= ~(K_GRAB | K_SLIDE); }
- (void)rightMouseDragged:(NSEvent *)e { [self at:e]; slipped(); if (above() && st->globe.on) { look_x += e.deltaX * .0030f; look_y -= e.deltaY * .0030f; } }
- (void)otherMouseDragged:(NSEvent *)e { [self at:e]; if (above()) { look_x += e.deltaX * .0030f; look_y -= e.deltaY * .0030f; } }
- (void)scrollWheel:(NSEvent *)e { // two fingers move the land, with Option they tilt and turn. A mouse wheel zooms
    if (did.hot & HOT_COVER) { face.roll -= e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 1 : 41); return; } // on a page it moves the list under the mouse
    if (!above()) return; if (!e.hasPreciseScrollingDeltas) { zoom_in += e.scrollingDeltaY * .12f; return; }
    static int tilting; const int gliding = e.momentumPhase != NSEventPhaseNone; if (!gliding && (e.phase == NSEventPhaseBegan || e.phase == NSEventPhaseMayBegin || e.phase == NSEventPhaseNone)) tilting = (e.modifierFlags & NSEventModifierFlagOption) != 0;
    const float way = e.directionInvertedFromDevice || driving ? 1 : -1, x = e.scrollingDeltaX * way, y = e.scrollingDeltaY * way, unit = 2 / view.bounds.size.height;
    if (tilting) { if (!gliding) look_x += x * .0030f, look_y -= y * .0030f; }
    else if (!gliding || (st->world.cam.trip <= 0 && st->globe.trip <= 0)) slide[0] += x * unit, slide[1] -= y * unit; // what still glides doesn't stop a flight you asked for
}
- (void)magnifyWithEvent:(NSEvent *)e { if (above()) zoom_in += log1pf(fmaxf(e.magnification, -.6f)) * 1.5f; }
- (void)rotateWithEvent:(NSEvent *)e { static float sum; if (e.phase == NSEventPhaseBegan) sum = 0; const float was = sum; sum += e.rotation; if (above() && fabsf(was) > 6) look_x -= e.rotation * .0109f; } // the first few degrees don't count: fingers twist a little in every pinch
- (void)smartMagnifyWithEvent:(NSEvent *)e { if (above()) { [self at:e]; const float d = st->globe.on ? st->globe.goal.dist * 130 : st->world.cam.goal.dist; zoom_in += d > 90 ? fminf(fmaxf(logf(d / 60), .7f), 1.6f) : -1.6f; } } // a double tap with two fingers: closer, or back out
- (void)at:(NSEvent *)e { NSPoint p = [self convertPoint:e.locationInWindow fromView:nil]; NSSize z = self.bounds.size; cur_y = p.y / z.height * 2 - 1; cur_x = (p.x / z.width * 2 - 1) * z.width / z.height; }
- (void)mouseMoved:(NSEvent *)e { if (above() || still()) [self at:e]; else if (captured) { look_x += e.deltaX * .0022f; look_y -= e.deltaY * .0022f; } }
- (void)mouseDragged:(NSEvent *)e { if (pressed && above() && st->globe.on && e.modifierFlags & NSEventModifierFlagControl) [self rightMouseDragged:e]; else [self mouseMoved:e], slipped(); } // Control turns the Earth, a plain press spins it
static uint32_t bit(unsigned short c) { switch (c) { case 13: case 126: return K_FWD; case 1: case 125: return K_BACK; case 0: case 123: return K_LEFT; case 2: case 124: return K_RIGHT; case 49: return K_JUMP; case 5: return K_ADMIN; case 12: return K_TURNL; case 14: return K_TURNR; case 48: return K_SWAP; } return 0; }
- (void)keyDown:(NSEvent *)e {
    const int page = did.hot & HOT_COVER; int k = 0;
    switch (e.keyCode) { case 53: if (captured) [self capture:0]; k = KEY_ESC; break; case 31: k = KEY_ORDERS; break; case 34: k = KEY_GOODS; break; case 18: k = KEY_SURVEY; break; case 19: k = KEY_WALK; break; case 20: k = KEY_WORLDS; break; case 36: case 76: k = KEY_ENTER; break; case 4: k = KEY_HIDE; break; case 11: k = KEY_BUILD; break; case 35: k = KEY_PAUSE; break; case 3: k = KEY_FASTER; break; case 46: k = KEY_GLOBE; break; case 21: k = KEY_4; break; case 23: k = KEY_5; break; case 15: k = KEY_RANK; break; case 17: k = KEY_TRADE; break;
        case 50: case 10: if (!e.ARepeat) numbers ^= 1; return; case 126: case 13: k = page ? KEY_UP : 0; break; case 125: case 1: k = page ? KEY_DOWN : 0; break; case 123: case 0: k = page ? KEY_LEFT : 0; break; case 124: case 2: k = page ? KEY_RIGHT : 0; break; }
    if ((k >= KEY_UP && k <= KEY_RIGHT) || !e.ARepeat) face.key = k ? k : KEY_OTHER;
    if (!page && !k) { keys |= bit(e.keyCode); if (!e.ARepeat) tap |= bit(e.keyCode); } // tap: a quick one still counts when it is over before the next frame
}
- (void)keyUp:(NSEvent *)e { keys &= ~bit(e.keyCode); }
- (void)flagsChanged:(NSEvent *)e { keys &= ~(K_RUN | K_DOWN); if (e.modifierFlags & NSEventModifierFlagShift) keys |= K_DOWN; if (e.modifierFlags & NSEventModifierFlagControl) keys |= K_RUN; }
@end

static id awake; // keeps macOS from slowing down the hidden test
// Sound: only real recordings, from assets/sounds, and only while you are at the front yourself. A file that is not there is simply not heard.
#define VOICES 5
enum { SND_SHOT, SND_LOAD, SND_FAR, SND_FAR2, SND_FAR3, SNDS };
static AVAudioPlayer *voice[SNDS][VOICES]; static int voice_n[SNDS], sounds_in; static dispatch_queue_t ears; // starting a sound can take 30 ms, so it has a thread of its own and no picture waits for it
static void sounds_load(void) { static const char *FILE_[SNDS] = {"shot", "load", "far1", "far2", "far3"}; sounds_in = 1; ears = dispatch_queue_create("sound", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0)); dispatch_async(ears, ^{ for (int i = 0; i < SNDS; i++) { NSData *d = [NSData dataWithContentsOfFile:[NSString stringWithFormat:@"assets/sounds/%s.wav", FILE_[i]]]; if (!d) continue; for (int k = 0; k < (i == SND_LOAD ? 1 : VOICES); k++) { AVAudioPlayer *a = [[AVAudioPlayer alloc] initWithData:d error:nil]; a.enableRate = YES; [a prepareToPlay]; voice[i][k] = a; } } }); }
static void hear(int i, float loud, float pan, float rate) { dispatch_async(ears, ^{ AVAudioPlayer *a = voice[i][voice_n[i]]; if (!a) return; voice_n[i] = (voice_n[i] + 1) % (i == SND_LOAD ? 1 : VOICES); a.currentTime = 0; a.volume = loud; a.pan = pan; a.rate = rate; [a play]; }); }
static void sounds(float dt) {
    static uint32_t shots, load; static float wait; static uint32_t dice = 7; const Gunner *g = &st->gunner; if (!g->on) { shots = load = 0; return; } if (!sounds_in) sounds_load();
    #define DICE() ((float)((dice = dice * 1664525 + 1013904223) >> 8) / 16777216.f)
    if (g->shots > shots) hear(SND_SHOT, .3f, 0, .97f + .06f * DICE()); shots = g->shots; if (g->load > load) hear(SND_LOAD, .22f, .1f, 1); load = g->load;
    if (!st->world.play.speed || g->over) return; if ((wait -= dt) < 0) { wait = .18f + .7f * DICE(); const float l = .03f + .06f * DICE(), pan = 1.4f * (DICE() - .5f), rate = .88f + .2f * DICE(); hear(SND_FAR + (int)(3 * DICE()), l, pan, rate); } // the others, far quieter than you
}
@implementation App
- (void)applicationDidFinishLaunching:(NSNotification *)n {
    NSRect f = NSMakeRect(0, 0, 1280, 800);
    win = [[NSWindow alloc] initWithContentRect:f styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    win.title = @"Foundry"; win.delegate = self; win.releasedWhenClosed = NO; win.acceptsMouseMovedEvents = YES; win.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    layer = [CAMetalLayer layer]; layer.device = dev; layer.pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB; layer.framebufferOnly = YES; layer.maximumDrawableCount = 3;
    view = [[View alloc] initWithFrame:f]; view.wantsLayer = YES; win.contentView = view; [view setFrameSize:f.size];
    if (driving) { // the test never shows its window: you may be working, and your own pointer must not reach it
        [win makeFirstResponder:view]; last_t = stat_t = bench_t0 = now(); awake = [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical reason:@"test"];
        [NSTimer scheduledTimerWithTimeInterval:1 / 60. repeats:YES block:^(NSTimer *x) { [self frame:nil]; if (now() - bench_t0 > run_for) [self finish]; }]; return;
    }
    if (run_for > 0) { win.level = NSFloatingWindowLevel; win.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary; } // measuring: stay on top, a covered window draws nothing
    [win center]; [win makeKeyAndOrderFront:nil]; if (run_for > 0) [win orderFrontRegardless]; [win makeFirstResponder:view]; [NSApp activateIgnoringOtherApps:YES];
    CADisplayLink *dl = [view displayLinkWithTarget:self selector:@selector(frame:)]; dl.preferredFrameRateRange = CAFrameRateRangeMake(60, 60, 60); [dl addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    last_t = stat_t = bench_t0 = now();
    [NSTimer scheduledTimerWithTimeInterval:.5 repeats:YES block:^(NSTimer *x) { // works even when the window is covered
        hot_reload(); if (run_for > 0 && now() - bench_t0 > run_for) [self finish]; }];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return YES; }
- (void)windowDidResignKey:(NSNotification *)n { if (driving) return; [view capture:0]; keys = 0; }
- (void)applicationWillTerminate:(NSNotification *)n { if (driving) { const int ok = step == 23; printf("%s Quit closes the game\ndrive: %d failed\n", ok ? "ok  " : "FAIL", failed + !ok); fflush(stdout); _exit(failed || !ok); } if (rec) fclose(rec); save_game(); }
- (void)frame:(CADisplayLink *)dl {
    double t = now(), dt = t - last_t; if (!win.isKeyWindow && !driving && run_for <= 0 && dt < .045) return; last_t = t; // you are in another app: 20 pictures a second will do
    static double sea; if (!paused()) sea += fmin(dt, .1); // water and leaves stop with the clock
    const int seen = (win.occlusionState & NSWindowOcclusionStateVisible) != 0; if (!seen && !driving) { stat_t = t; frames = late = 0; worst = cpu_sum = 0; return; } // hidden: do nothing at all
    const int stopped = still(); if (stopped) tap = keys = 0, look_x = look_y = zoom_in = slide[0] = slide[1] = 0; else acc += fmin(dt, .1);
    if (face.front) face.since += fmin(dt, .1); else if (face.fade > 0) face.fade = face.fade > dt * 1.6 ? face.fade - dt * 1.6 : -1;
    const NSSize z = view.bounds.size;
    if (driving) [self drive:t];
    if (!captured && win.isKeyWindow && !driving) { NSPoint p = [view convertPoint:win.mouseLocationOutsideOfEventStream fromView:nil]; cur_y = p.y / z.height * 2 - 1; cur_x = (p.x / z.width * 2 - 1) * z.width / z.height; }
    if (run_for > 0 && !driving) keys = ((int)((t - bench_t0) / 6) & 1) ? K_FWD | K_RUN : K_FWD, look_x += .004f, zoom_in = .02f * sinf((t - bench_t0) * 1.5f), cur_x = cur_y = 0; // hands-free tour
    int was = above(); const int page = did.hot & HOT_COVER; if (page) look_x = look_y = zoom_in = slide[0] = slide[1] = 0;
    while (acc >= 1.0 / TICK_HZ) { Input in = {(page ? 0 : keys) | tap, look_x, look_y, zoom_in, cur_x, cur_y, {fly_to[0], fly_to[1], fly_to[2]}, order, {slide[0] * .35f, slide[1] * .35f}}; if (order.what == DO_UNROAD || order.what == DO_UNTRACK || (order.what == DO_TRACK && st->world.trade.rail.on)) wait_idle(); /* the island is made anew */ order = (Order){0}; for (int q = 0; q < 2; q++) slide[q] = fabsf(slide[q]) < 1e-4f ? 0 : slide[q] * .65f; /* spread over a few ticks, as fingers and frames don't keep the same time */ look_x = look_y = zoom_in = fly_to[2] = 0; tap = 0; game->tick(st, &in); if (st->remade) st->remade = 0, upload(); if (rec) fwrite(&in, sizeof in, 1, rec); acc -= 1.0 / TICK_HZ; }
    if (!driving) sounds((float)fmin(dt, .1)); if (above() != was) { [view capture:was]; look_x = look_y = zoom_in = slide[0] = slide[1] = 0; }
    face.w = z.width; face.h = z.height; face.x = (cur_x * z.height / z.width + 1) / 2 * z.width; face.y = (1 - cur_y) / 2 * z.height; if (keys & K_GRAB && dragged && !st->ui.plan) face.x = face.y = -99; /* nothing lights up under a hand that turns the land */ face.dt = fmin(dt, .1); face.away = !captured;
    const int bad = building || strstr(status, "ERROR") || strstr(status, "NEEDED") || strstr(status, "COULD NOT"); face.debug = numbers ? debug : bad ? status : "";
    may_rest = 1; dispatch_semaphore_wait(inflight, DISPATCH_TIME_FOREVER); sync_world((float)(acc * TICK_HZ));
    @autoreleasepool {
        static id<MTLTexture> spare; id<CAMetalDrawable> d = seen ? [layer nextDrawable] : nil; // the test goes on behind other windows
        if (!seen && !spare) spare = target(layer.pixelFormat, (int)layer.drawableSize.width, (int)layer.drawableSize.height, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
        if (!d && seen) { dispatch_semaphore_signal(inflight); return; }
        double c0 = now(); id<MTLCommandBuffer> cb = render(d ? d.texture : spare, acc * TICK_HZ, fmod(sea, 3600), d);
        [cb addCompletedHandler:^(id<MTLCommandBuffer> b) { gpu_ms = gpu_ms * .9 + (b.GPUEndTime - b.GPUStartTime) * 1e2; dispatch_semaphore_signal(inflight); }]; [cb commit]; cpu_sum += now() - c0;
    }
    face.click = face.key = face.drop = 0; face.roll = 0; if (did.order.what) order = did.order; if (did.drop) tap |= K_SWAP; if (did.globe) tap |= K_GLOBE; if (did.north) tap |= K_NORTH; if (did.show) tap |= K_SHOW << (did.show - 1); if (did.go[2] > 0) memcpy(fly_to, did.go, sizeof fly_to);
    if (!captured) { static int shape = -1; int s = did.hot & (HOT_HAND | HOT_POINT) && !(keys & K_GRAB) ? 1 : did.hot & HOT_AIM ? 2 : keys & K_GRAB ? 3 : 0; if (s != shape) { shape = s; [s == 1 ? NSCursor.pointingHandCursor : s == 2 ? NSCursor.crosshairCursor : s == 3 ? NSCursor.closedHandCursor : NSCursor.arrowCursor set]; } }
    if (did.quit) { [NSApp terminate:nil]; return; } if (did.full && !driving) [win toggleFullScreen:nil];
    if (did.fresh) { fresh(); face.front = 0; face.fade = 1; last_t = stat_t = now(); acc = 0; return; }
    if (did.go_on) { if (face.front) face.front = 0, face.fade = 1; if (!above()) [view capture:1]; }
    if (did.start) { go_to(did.kind, did.seed); last_t = stat_t = now(); acc = 0; return; }
    frames++; worst = fmax(worst, dt); late += dt > .025; if (samples && nsamples < 1 << 20) samples[nsamples++] = dt * 1e3;
    if (t - stat_t >= .5) {
        if (t - saved_t > 20) save_game();
        if (rec) fflush(rec); // so a crash can still be replayed
        static const char *th[] = {"cool", "warm", "HOT", "CRITICAL"};
        snprintf(debug, sizeof debug, "%.0f fps, worst frame %.1f ms, graphics %.1f ms, processor %.2f ms, %.0fk triangles, Mac %s. %s", frames / (t - stat_t), worst * 1e3, (double)gpu_ms, cpu_sum / frames * 1e3, tris / 1e3, th[NSProcessInfo.processInfo.thermalState & 3], status);
        stat_t = t; frames = late = 0; worst = cpu_sum = 0;
    }
}
// --drive: the game plays itself with real clicks and keys in a window that never shows, and checks what they did.
- (void)mouse:(NSEventType)what x:(float)x y:(float)y {
    NSEvent *e = [NSEvent mouseEventWithType:what location:NSMakePoint(x, view.bounds.size.height - y) modifierFlags:0 timestamp:now() windowNumber:win.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1]; // straight to the view: a hidden window passes nothing on
    if (what == NSEventTypeLeftMouseDown) [view mouseDown:e]; else if (what == NSEventTypeLeftMouseUp) [view mouseUp:e]; else if (what == NSEventTypeLeftMouseDragged) [view mouseDragged:e]; else [view mouseMoved:e];
}
- (void)click:(float)x y:(float)y { [self mouse:NSEventTypeMouseMoved x:x y:y]; [self mouse:NSEventTypeLeftMouseDown x:x y:y]; [self mouse:NSEventTypeLeftMouseUp x:x y:y]; }
- (void)key:(unsigned short)code down:(BOOL)d { NSEvent *e = [NSEvent keyEventWithType:d ? NSEventTypeKeyDown : NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0 timestamp:now() windowNumber:win.windowNumber context:nil characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:code]; if (d) [view keyDown:e]; else [view keyUp:e]; }
- (void)press:(unsigned short)code { [self key:code down:YES]; [self key:code down:NO]; }
- (void)drive:(double)t {
    static Pose a; static float x, y, tool_x, tool_y; static int tries, part, lead; static uint32_t kind; static uint64_t dug; Ui *u = &st->ui; const Pose *c = &st->world.cam.now; const float W = view.bounds.size.width, H = view.bounds.size.height, k = fminf(H / 800, W / 1180);
    #define SURVEY_BUTTON if (st->world.play.made) [self press:18]; else [self click:W - 131 * k y:tool_y] // a new country has no Survey button yet
    #define EXPECT(ok, what) do { int o_ = (ok); printf("%s %s\n", o_ ? "ok  " : "FAIL", what); failed += !o_; } while (0)
    #define DUG (st->world.dug[0] + st->world.dug[1] + st->world.dug[2] + st->world.dug[3] + st->world.dug[4])
    if (!step_at) step_at = t + 4; if (t < step_at) return; step_at = t + .9; tool_x = W / 2 + 54 * k; tool_y = H - 45 * k; // Islands right of Go home, the small buttons at the right
    if (step == 11 && st->world.play.made && part < 20) { // the country: your first round, with real clicks
        const Play *p = &st->world.play; const Power *o = &st->world.trade.power; const float tray = H - 250 * k; const int hand = (did.hot & HOT_HAND) != 0;
        #define GOAL do { [self click:W - 215 * k y:184 * k]; step_at = t + 2.2; tries = 0; } while (0)
        #define SEEK(ready, done, what, x_, y_, wide_, high_) do { if (done) { EXPECT(1, what); step_at = t + .3; break; } if (tries >= 160) { EXPECT(0, what); step = 99; break; } if (tries && (ready)) { [self click:x y:y]; step_at = t + .9; tries += 8; part--; break; } \
            x = (x_) + (wide_) * (float)(tries % 6 - 2.5f); y = (y_) + (high_) * (float)(tries / 6 % 12); tries++; [self mouse:NSEventTypeMouseMoved x:x y:y]; step_at = t + .1; part--; } while (0) // moves the pointer about until it is over the right thing, then clicks
        switch (part++) {
            case 0: EXPECT(u->hidden == 0, "H brings them back"); EXPECT(p->boat[0].doing != IDLE, "your boat is out by itself"); GOAL; break;
            case 1: SEEK(hand, p->works[0].on, "the goal shows a place, a click builds the factory", W * .5f, H * .47f, 60 * k, 16 * k); break;
            case 2: [self press:3]; break;
            case 3: EXPECT(p->speed == 2, "F makes the days go faster"); [self press:3]; break;
            case 4: EXPECT(p->speed == 4, "F again: faster still"); [self press:11]; break;
            case 5: printf("ok   started with %s\n", p->works[0].size == FARM ? "wheat" : "fish"); EXPECT(u->tool == TOOL_BUILD && u->drawer == (p->works[0].size == FARM ? LOGISTICS : ENERGY), "B opens Build at what you need next"); tries = 0; break;
            case 6: SEEK(hand, u->drawer == INDUSTRY, "a click opens another part of Build", W / 2 - 110 * k, tray - 66 * k, 40 * k, 2 * k); if (u->drawer == INDUSTRY) tries = 0; break;
            case 7: SEEK(hand, u->drawer == ENERGY, "and back", W / 2 - 50 * k, tray - 66 * k, 12 * k, 2 * k); if (u->drawer == ENERGY) tries = 0; break;
            case 8: SEEK(hand, u->plan == PLAN_GENERATOR && u->spots > 0, "Generator shows good places", W / 2 - 132 * k, tray, 24 * k, 2 * k); if (u->plan == PLAN_GENERATOR) tries = 0, step_at = t + 1.5; break;
            case 9: SEEK(u->reach && !u->ghost_why, o->plant[0].on, "a click places the generator", W / 2, H * .25f, W * .12f, H * .045f); break;
            case 10: GOAL; break;
            case 11: SEEK(hand, o->wire[0].on, "one click connects the power", W / 2, H * .3f, 24 * k, 22 * k); break;
            case 12: GOAL; break;
            case 13: SEEK(hand, p->works[0].linked, "one click draws the road", W / 2, H * .3f, 24 * k, 22 * k); break;
            case 14: if (p->sold > 0) { EXPECT(1, "the first cans sell by themselves"); tries = 0; break; } if (tries++ > 120) { EXPECT(0, "the first cans sell by themselves"); step = 99; break; } part--; step_at = t + .5; break;
            case 15: if (u->tool == TOOL_ORDERS) { EXPECT(1, "orders come by themselves when you do nothing"); tries = 0; [self press:53]; break; } if (tries++ > 60) { EXPECT(0, "orders come by themselves when you do nothing"); step = 99; break; } part--; step_at = t + .5; break;
            case 16: EXPECT(u->tool == TOOL_NONE, "Esc closes them"); if (p->speed != 1) [self press:3]; break;
            case 17: fly_to[0] = p->works[0].x; fly_to[1] = p->works[0].z; fly_to[2] = 150; step_at = t + 3; break;
            case 18: { View3 v; float at[2]; game->view(st, 1, 0, 0, &v); click_point(&v, p->works[0].x + 9, p->works[0].y + 2, p->works[0].z + 6, at); x = W / 2 + at[0] * H / 2; y = H / 2 - at[1] * H / 2; [self mouse:NSEventTypeMouseMoved x:x y:y]; [self mouse:NSEventTypeLeftMouseDown x:x y:y]; [self mouse:NSEventTypeLeftMouseDragged x:x + 7 * k y:y + 7 * k]; [self mouse:NSEventTypeLeftMouseUp x:x + 7 * k y:y + 7 * k]; break; }
            case 19: EXPECT(u->look == 1, "a press on the factory opens its box, also with a finger that slips"); [self press:53]; break;
        }
        return;
    }
    if (lead < 8) { static uint32_t tick; const float row = H * .30f + 100 * k; switch (lead++) { // the start screen and the Esc menu
        case 0: EXPECT(face.front && st->player.tick == 0, "the start screen waits for you"); [self click:150 * k y:row]; step_at = t + 1.5; break;
        case 1: EXPECT(!face.front && st->player.tick > 0, "Continue starts the game"); step_at = t + 2; break;
        case 2: [self press:53]; break;
        case 3: EXPECT(u->tool == TOOL_MENU, "Esc opens the menu"); tick = st->player.tick; break;
        case 4: EXPECT(st->player.tick == tick, "time stands still behind it"); [self press:53]; break;
        case 5: EXPECT(u->tool == TOOL_NONE && st->player.tick > tick, "Esc goes back to the game"); [self click:W - 47 * k y:tool_y]; break;
        case 6: EXPECT(u->tool == TOOL_MENU, "the Menu button opens it"); [self click:W / 2 y:H / 2 - 76 * k]; break;
        case 7: [self mouse:NSEventTypeMouseMoved x:W * .5 y:H * .6]; break; // off the button, so the next press isn't on a name
        } return; }
    switch (step++) {
        case 0: EXPECT(u->tool == TOOL_NONE, "Resume closes it"); a = *c; [self mouse:NSEventTypeMouseMoved x:W * .5 y:H * .6]; [self mouse:NSEventTypeLeftMouseDown x:W * .5 y:H * .6]; step_at = t + .1; break;
        case 1: [self mouse:NSEventTypeLeftMouseDragged x:W * .6 y:H * .7]; step_at = t + .5; break;
        case 2: [self mouse:NSEventTypeLeftMouseUp x:W * .6 y:H * .7]; EXPECT(hypotf(c->at[0] - a.at[0], c->at[2] - a.at[2]) > 5 && fabsf(c->yaw - a.yaw) < 1e-3f, "pressing and dragging moves the island"); a = *c; { CGEventRef e = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, 3); [view scrollWheel:[NSEvent eventWithCGEvent:e]]; CFRelease(e); } break;
        case 3: EXPECT(c->dist < a.dist * .97f, "scrolling zooms in"); [self click:W - 47 * k y:H - 104 * k]; step_at = t + 2; break;
        case 4: EXPECT(fabsf(remainderf(c->yaw, 6.2831853f)) < .01f, "the compass faces north again"); a = *c; [self key:13 down:YES]; break;
        case 5: [self key:13 down:NO]; EXPECT(hypotf(c->at[0] - a.at[0], c->at[2] - a.at[2]) > 5, "W moves over the island"); [self press:18]; break;
        case 6: EXPECT(u->tool == TOOL_SURVEY, "1 opens the survey"); [self press:53]; break;
        case 7: EXPECT(u->tool == TOOL_NONE, "Esc closes it"); a = *c; { CGEventRef e = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 2, 40, 90); [view scrollWheel:[NSEvent eventWithCGEvent:e]]; CFRelease(e); } SURVEY_BUTTON; break;
        case 8: EXPECT(u->tool == TOOL_SURVEY, "clicking Survey opens it"); EXPECT(hypotf(c->at[0] - a.at[0], c->at[2] - a.at[2]) > 5, "two fingers move the island"); SURVEY_BUTTON; break;
        case 9: EXPECT(u->tool == TOOL_NONE, "clicking it again closes it"); [self press:4]; break;
        case 10: EXPECT(u->hidden == 1, "H hides the menus"); [self press:4]; break;
        case 11: EXPECT(u->hidden == 0 && (!st->world.play.made || st->world.play.speed == 1), "back at normal speed"); if (st->world.play.made) [self press:20]; else [self click:tool_x y:H - 64 * k]; step_at = t + 1.5; break;
        case 12: EXPECT(u->tool == TOOL_WORLDS, "clicking Islands opens the islands"); kind = st->world.kind; [self press:125]; step_at = t + 1.8; break;
        case 13: EXPECT(u->kind == (kind + 1) % LANDS, "Down picks the next kind"); [self press:36]; step_at = t + 4.5; break;
        case 14: EXPECT(st->world.kind == (kind + 1) % LANDS && u->tool == TOOL_NONE, "Enter goes there"); [self press:19]; tries = 0; break;
        case 15: if (tries && did.mark[3] > 0) { EXPECT(1, "Walk shows where you would land"); [self click:x y:y]; step_at = t + 3.5; break; } // look for land under the pointer
            if (tries >= 40) { EXPECT(0, "Walk shows where you would land"); step = 99; break; } x = W * (.2f + .15f * (tries % 5)); y = H * (.38f + .05f * (tries / 5)); tries++; [self mouse:NSEventTypeMouseMoved x:x y:y]; step--; step_at = t + .1; break;
        case 16: EXPECT(!above() && c->foot > .95f && captured, "clicking lands you on foot"); a.at[0] = st->player.pos[0]; a.at[2] = st->player.pos[2]; [self key:13 down:YES]; break;
        case 17: [self key:13 down:NO]; EXPECT(hypotf(st->player.pos[0] - a.at[0], st->player.pos[2] - a.at[2]) > 1.5f, "W walks"); dug = DUG; { CGEventRef e = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, CGPointZero, kCGMouseButtonLeft); CGEventSetIntegerValueField(e, kCGMouseEventDeltaY, 420); [view mouseMoved:[NSEvent eventWithCGEvent:e]]; CFRelease(e); } step_at = t + .3; break;
        case 18: EXPECT(st->player.pitch < -.5f, "the mouse looks down"); [self mouse:NSEventTypeLeftMouseDown x:W / 2 y:H / 2]; step_at = t + 3; break;
        case 19: [self mouse:NSEventTypeLeftMouseUp x:W / 2 y:H / 2]; EXPECT(DUG > dug || st->note, "holding click digs, or says why not"); [self press:48]; step_at = t + 3; break;
        case 20: EXPECT(above() && c->foot < .05f && !captured, "Tab goes back up"); [self press:50]; break;
        case 21: EXPECT(numbers == 1, "the key above Tab shows the speed"); break;
        case 22: printf("the island was drawn for %d of %d pictures\n", worlds, pictures); EXPECT(worlds < pictures * .8f, "the island rests while nothing moves"); EXPECT(!win.isVisible && !NSApp.isActive, "the test stayed off your screen"); fflush(stdout); if (failed) { step = 99; break; } [self press:53]; break;
        case 23: EXPECT(u->tool == TOOL_MENU, "Esc opens the menu"); step = 23; { static int low; [self click:W / 2 y:H / 2 + (152 - 28 * (float)(low++ % 3)) * k]; } break; // Quit is the last one, however many there are: from the bottom up
        default: printf("drive: %d failed\n", failed); if (rec) fclose(rec); rec = NULL; exit(failed != 0);
    }
}
- (void)finish {
    if (driving) { printf("drive: out of time at step %d\n", step); exit(1); }
    int skip = nsamples > 60 ? 60 : 0, m = nsamples - skip, over = 0; float *s = samples + skip; run_for = 0;
    if (m < 60) printf("window: only %d frames, it was covered or the screen was off. No result.\n", nsamples);
    else { for (int i = 0; i < m; i++) over += s[i] > 25; qsort(s, m, 4, cmpf);
        printf("window: %d frames, median %.2f ms, p99 %.2f ms, worst %.2f ms, missed %d, GPU %.2f ms, thermal %ld\n", m, s[m / 2], s[(int)(m * .99)], s[m - 1], over, (double)gpu_ms, (long)NSProcessInfo.processInfo.thermalState); }
    [NSApp terminate:nil];
}
@end

static void save_png(id<MTLTexture> t, NSString *path) {
    int w = (int)t.width, h = (int)t.height; NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32];
    [t getBytes:r.bitmapData bytesPerRow:w * 4 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0]; uint8_t *b = r.bitmapData; for (int i = 0; i < w * h; i++) { uint8_t x = b[i * 4]; b[i * 4] = b[i * 4 + 2]; b[i * 4 + 2] = x; }
    [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
}
// Pictures for checking the look. Places are metres forward and to the right of something every world has.
enum { SHOW_TITLE = TOOL_WAR + 1, SHOW_SONAR, SHOW_PLACE, SHOW_DRAW, SHOW_START, SHOW_SURE, SHOW_MENU, SHOW_LEAVE, SHOW_PAINT, SHOW_PLOTS, SHOW_RAIL, SHOW_GLOBE = 32 }; // SHOW_GLOBE: the Earth. Then side and in are where, dist is how far, tilt which look
enum { BY_HARBOUR, BY_PORT, BY_MINE, BY_FRONT, BY_AVENUE, BY_MIDDLE, BY_BEACH, BY_TOP, BY_ORE, BY_HALL, BY_WORKS, BY_BOAT, BY_FARM, BY_PLANT, BY_LINE, BY_TOWN, BY_TRAIN, BY_STATION, BY_SCHOOL, BY_FORGE, BY_SHELLS, BY_BASE, BY_BED, BY_DOOR, BY_BATTLE = 900, BY_RAID };
static const struct { const char *name; int foot, by; float in, side, yaw, tilt, dist; int show, dig; } SHOTS[] = {
    {"above", 0, BY_HARBOUR, 0, 0, 0, 0, 0}, {"town", 0, BY_HARBOUR, 130, 0, -.5f, .62f, 150}, {"bay", 0, BY_HARBOUR, 40, 0, .5f, .20f, 420}, {"port", 0, BY_PORT, 10, 0, -.6f, .42f, 190}, {"plan", 0, BY_PORT, 40, 0, 0, 1.5f, 210}, {"quay", 1, BY_PORT, 4.5f, -60, 1.35f, .06f, 0}, {"mine", 0, BY_MINE, 18, 0, .5f, .48f, 120},
    {"street", 1, BY_FRONT, 0, 5.8f, -.05f, .06f, 0}, {"avenue", 1, BY_AVENUE, 6, 1.6f, 0, .08f, 0}, {"beach", 1, BY_BEACH, 0, 0, 1.75f, .03f, 0}, {"pier", 1, BY_HARBOUR, -2, 0, 2.6f, .04f, 0}, {"walk", 1, BY_MINE, -120, 40, 2.6f, .02f, 0},
    {"cliff", 0, BY_MINE, 30, 0, 0, .12f, 110}, {"hill", 1, BY_TOP, 0, 0, 3.1416f, -.16f, 0}, {"wide", 0, BY_HARBOUR, 260, 0, -.6f, .50f, 900}, {"whole", 0, BY_MIDDLE, 0, 0, .2f, .9f, 2000}, {"over", 0, BY_HALL, 60, 0, 0, 1.5f, 640},
    {"country", 0, BY_MIDDLE, -100, 0, -1.5708f, 1.15f, 3600}, {"cloves", 0, BY_MIDDLE, -470, -350, .5f, .42f, 260}, {"mangrove", 0, BY_MIDDLE, 330, 500, 0, .45f, 330}, {"ocean", 0, BY_MIDDLE, 790, 880, -2.6f, .32f, 380}, {"north", 0, BY_MIDDLE, -430, -1720, -1.2f, .40f, 380}, // these five are places on Zanzibar
    {"roofs", 0, BY_HALL, 70, -30, -.5f, .55f, 62}, {"palace", 0, BY_HALL, 0, 0, .35f, .16f, 70}, {"fort", 0, BY_HALL, 2, 48, -.35f, .28f, 85}, {"door0", 1, BY_DOOR + 0, 0, 0, .12f, -.12f, 0}, {"door1", 1, BY_DOOR + 1, 0, 0, .12f, -.12f, 0}, {"door2", 1, BY_DOOR + 2, 0, 0, .12f, -.12f, 0}, {"door3", 1, BY_DOOR + 3, 0, 0, .12f, -.12f, 0}, {"door4", 1, BY_DOOR + 4, 0, 0, .12f, -.12f, 0}, {"door5", 1, BY_DOOR + 5, 0, 0, .12f, -.12f, 0}, {"door6", 1, BY_DOOR + 6, 0, 0, .12f, -.12f, 0}, {"door7", 1, BY_DOOR + 7, 0, 0, .12f, -.12f, 0}, {"door8", 1, BY_DOOR + 8, 0, 0, .12f, -.12f, 0}, {"door9", 1, BY_DOOR + 9, 0, 0, .12f, -.12f, 0},
    {"alley", 0, BY_HALL, 62, 6, .4f, .22f, 26}, {"house", 0, BY_HALL, 45, -40, 2.4f, .25f, 30}, {"mosque", 0, BY_HALL, 120, -40, 1.0f, .35f, 45},
    {"purse", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_PURSE}, {"army", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_WAR}, {"front", 0, BY_BATTLE, -20, 0, .5f, .42f, 230}, {"warmap", 0, BY_BATTLE, -90, 110, .69f, .95f, 800}, {"gunner", 1, BY_BATTLE, 0, 0, 0, 0, 0, 0, 0}, {"frontnear", 0, BY_BATTLE, 6, 0, -.5f, .5f, 62}, {"fleet", 0, BY_BATTLE, 120, 0, .8f, .34f, 330}, {"raid", 0, BY_RAID, 30, 0, .6f, .42f, 230}, {"raidlow", 0, BY_RAID, 0, 0, -.8f, .16f, 130}, {"bombed", 0, BY_RAID, 0, 0, .5f, .42f, 110}, {"farm", 0, BY_FARM, -14, 0, .5f, .42f, 120}, {"farmyard", 0, BY_FARM, -4, 0, -.5f, .26f, 55}, {"plant", 0, BY_PLANT, 0, 0, .6f, .42f, 75}, {"plantyard", 0, BY_PLANT, 0, 0, 2.5f, .34f, 42}, {"line", 0, BY_LINE, 0, 0, 4.6f, .36f, 120}, {"pole", 0, BY_LINE, 0, 0, 1.9f, .20f, 46}, {"works", 0, BY_WORKS, 0, 0, .5f, .42f, 85}, {"zone", 0, BY_WORKS, -20, 40, .9f, .62f, 270}, {"plots", 0, BY_WORKS, -110, 0, .9f, .8f, 420, SHOW_PLOTS}, {"paint", 0, BY_WORKS, 0, 0, .9f, .75f, 330, SHOW_PAINT}, {"yard", 0, BY_WORKS, -8, 0, -.4f, .24f, 48}, {"boat", 0, BY_BOAT, 0, 0, 2.3f, .45f, BOAT_VIEW}, {"berth", 0, BY_PORT, 14, 26, -.5f, .34f, 80}, {"dock", 0, BY_PORT, 10, 6, .7f, .40f, 95}, {"trade", 0, BY_PORT, 150, 60, .35f, .62f, 460}, {"goods", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_GOODS},
    {"home", 0, BY_PORT, 20, 0, .5f, .46f, 260}, {"school", 0, BY_SCHOOL, 0, 0, .5f, .42f, 85}, {"class", 0, BY_SCHOOL, 0, 0, -.5f, .26f, 55}, {"forge", 0, BY_FORGE, 0, 0, .5f, .42f, 85}, {"forgeyard", 0, BY_FORGE, 0, 0, -.5f, .26f, 55}, {"base", 0, BY_BASE, 0, 0, .5f, .42f, 95}, {"basecamp", 0, BY_BASE, 0, 0, .35f, .9f, 190}, {"shells", 0, BY_SHELLS, 0, 0, .5f, .42f, 85}, {"shellyard", 0, BY_SHELLS, 0, 0, -.5f, .26f, 55}, {"people", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_BUILD}, {"rails", 0, BY_WORKS, -60, 0, .9f, .75f, 420, SHOW_RAIL}, {"quayrail", 0, BY_PORT, 34, 40, .8f, .40f, 95}, {"station", 0, BY_STATION, 0, 0, .7f, .34f, 85}, {"train", 0, BY_TRAIN, 0, 0, 3.8f, .30f, 62}, {"railway", 0, BY_STATION, 0, 0, .9f, .62f, 480}, {"bed", 1, BY_BED, 0, 2.6f, 0, .10f, 0}, {"curves", 0, BY_BED, -40, 0, .9f, 1.0f, 230}, {"bend", 0, BY_BED, -50, 0, .6f, .35f, 60}, {"lit", 0, BY_TOWN, 0, 0, .5f, .5f, 230}, {"litnear", 0, BY_TOWN, 0, 0, -.6f, .22f, 75}, {"build", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_BUILD}, {"energy", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_BUILD}, {"logistics", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_BUILD}, {"solar", 0, BY_PORT, 188, -199, .5f, .72f, 230, SHOW_PLACE}, {"tie", 0, BY_PORT, 80, -95, .5f, .46f, 130}, {"rank", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_RANK}, {"orders", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_ORDERS}, {"trade", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_TRADE}, {"trade2", 0, BY_PORT, 9, 0, .5f, .46f, 260, TOOL_TRADE}, {"sellers", 0, BY_PORT, 20, 1, .5f, .46f, 260, TOOL_ORDERS}, {"place", 0, BY_PORT, 188, -199, .5f, .72f, 230, SHOW_PLACE}, {"draw", 0, BY_WORKS, -20, 0, .5f, .80f, 230, SHOW_DRAW}, {"pave", 0, BY_PORT, 60, 0, .5f, .80f, 230, SHOW_DRAW},
    {"first", 0, 0, 0, 0, 0, 0, 0}, {"start", 0, 0, 0, 0, 0, 0, 0, SHOW_START}, {"start1", 0, 0, 0, 1, 0, 0, 0, SHOW_START}, {"start2", 0, 0, 0, 2, 0, 0, 0, SHOW_START}, {"start3", 0, 0, 0, 3, 0, 0, 0, SHOW_START}, {"sure", 0, 0, 0, 0, 0, 0, 0, SHOW_SURE}, {"industry", 0, BY_PORT, 20, 0, .5f, .46f, 260, TOOL_BUILD}, {"menu", 0, BY_PORT, 20, 0, .5f, .46f, 260, SHOW_MENU}, {"leave", 0, BY_PORT, 20, 0, .5f, .46f, 260, SHOW_LEAVE},
    {"title", 0, 0, 0, 0, 0, 0, 0, SHOW_TITLE}, {"sonar", 0, 0, 0, 0, 0, 0, 0, SHOW_SONAR}, {"survey", 0, 0, 0, 0, 0, 0, 0, TOOL_SURVEY}, {"chart", 0, BY_MIDDLE, 0, 0, .2f, .9f, 1500, TOOL_SURVEY}, {"land", 0, BY_HARBOUR, 130, 0, -.5f, .62f, 220, TOOL_WALK}, {"islands", 0, 0, 0, 0, 0, 0, 0, TOOL_WORLDS}, {"globe", 0, 0, -4, 38, 0, 0, 2.2f, SHOW_GLOBE}, {"gcountries", 0, 0, -4, 38, 0, 1, 2.2f, SHOW_GLOBE}, {"gores", 0, 0, 8, 38, 0, 2, 2.2f, SHOW_GLOBE}, {"gchart", 0, 0, -4, 38, 0, 3, 2.2f, SHOW_GLOBE}, {"gflat", 0, 0, 11.5f, 11, 0, 0, 4.35f, SHOW_GLOBE + 1}, {"gflat1", 0, 0, 11.5f, 11, 0, 1, 4.35f, SHOW_GLOBE + 1}, {"gflat2", 0, 0, 11.5f, 11, 0, 2, 4.35f, SHOW_GLOBE + 1}, {"gflat3", 0, 0, 11.5f, 11, 0, 3, 4.35f, SHOW_GLOBE + 1}, {"gopening", 0, 0, 5, 24, 0, 0, 3.0f, SHOW_GLOBE + 2}, {"gnear", 0, 0, -5, 42, 0, 0, .8f, SHOW_GLOBE}, {"ghome", 0, 0, -6, 42.3f, 0, 0, .2f, SHOW_GLOBE}, {"gpage", 0, 0, 30, 22, 0, 1, 1.5f, SHOW_GLOBE}, {"gown", 0, 0, 10, 60, 0, 0, 1.5f, SHOW_GLOBE}, {"geurope", 0, 0, 47, 12, 0, 0, .55f, SHOW_GLOBE}, {"gasia", 0, 0, 25, 100, 0, 0, 1.3f, SHOW_GLOBE}, {"tunnel", 1, BY_ORE, 0, 0, 0, -.42f, 0, 0, 24}};
static void by(int what, float *x, float *z, float *fx, float *fz) { // the place, and which way is forward
    if (what == BY_RAID) { const Raid *r = &st->world.raid; int k = (int)r->target; for (int i = 0; !r->at && i < HURTS; i++) if (r->hurt[i] > 0) k = i; if (k < WORKS) *x = st->world.play.works[k].x, *z = st->world.play.works[k].z; else if (k < PLACE_PORT) *x = st->world.trade.power.plant[k - WORKS].x, *z = st->world.trade.power.plant[k - WORKS].z; else if (k == PLACE_PORT) *x = st->town.port.x, *z = st->town.port.z; else *x = r->x, *z = r->z; *fx = st->town.port.ox; *fz = st->town.port.oz; return; }
    if (what == BY_BATTLE) { const Pt b = st->beach[st->world.siege.area == AREA_SOUTH]; *x = b.x; *z = b.z; *fx = st->town.port.ox; *fz = st->town.port.oz; return; }
    const Site *q = &st->site; const Town *t = &st->town; const Yard *y = what == BY_PORT ? &t->port : &t->mine; *x = q->harbour[0]; *z = q->harbour[1]; *fx = q->inland[0]; *fz = q->inland[1];
    #define UP(x, z) st->h[(int)(((z) + WORLD / 2) / CELL)][(int)(((x) + WORLD / 2) / CELL)]
    if (what == BY_BEACH && t->nway) { const Way *a = &t->way[0]; int e = a->n / 2; float most = 0; for (int i = 4; i < a->n - 4; i++) { float d = hypotf(a->x[i] - t->port.x, a->z[i] - t->port.z); if (d < 190 && d > most) { most = d; e = i; } } *x = a->x[e]; *z = a->z[e]; for (int k = 0; k < 60 && UP(*x, *z) > 1.3f; k++) { *x -= *fx; *z -= *fz; } return; }
    if (what == BY_TOP) { float a = q->harbour[0] - t->top.x, b = q->harbour[1] - t->top.z, l = hypotf(a, b) + 1e-6f, y0 = UP(t->top.x, t->top.z); *x = t->top.x; *z = t->top.z; *fx = -a / l; *fz = -b / l; for (int k = 0; k < 160 && UP(*x - *fx * 3, *z - *fz * 3) > y0 - 7; k++) { float gap = 99; for (int i = 0; i < st->nblocks && k > 24; i++) gap = fminf(gap, hypotf(*x - st->blocks[i].x, *z - st->blocks[i].z) - fmaxf(st->blocks[i].hw, st->blocks[i].hd)); if (gap < 14 && k > 24) break; *x -= *fx; *z -= *fz; } return; } // the edge of the hill, facing the town
    if (what == BY_ORE) { const Vein *best = NULL; for (int i = 0; i < st->nveins; i++) { const Vein *v = &st->veins[i]; int free = UP(v->x, v->z) > 6; for (int b = 0; b < st->nblocks; b++) free &= hypotf(st->blocks[b].x - v->x, st->blocks[b].z - v->z) > 25; if (free && (!best || v->top < best->top)) best = v; } if (best) { *x = best->x; *z = best->z; } }
    if (what >= BY_DOOR) { // in front of the first of the ten Stone Town houses with room to stand, looking at its door
        static const float SIZES[10][2] = {{5.3f, 6.0f}, {6.3f, 6.0f}, {4.8f, 6.3f}, {6.3f, 7.0f}, {5.3f, 5.55f}, {7.3f, 6.55f}, {6.8f, 6.55f}, {4.3f, 7.0f}, {8.3f, 6.15f}, {5.8f, 5.8f}}; const float *w = SIZES[what - BY_DOOR]; float most = 0;
        for (int i = 0; i < st->nblocks; i++) { const Block *b = &st->blocks[i]; if (fabsf(b->hw - w[0]) > .04f || fabsf(b->hd - w[1]) > .04f) continue; float gap = 99; const float px = b->x - b->s * (b->hd + 13), pz = b->z + b->c * (b->hd + 13); for (int k = 0; k < st->nblocks; k++) if (k != i) { const Block *o = &st->blocks[k]; const float dx = px - o->x, dz = pz - o->z; gap = fminf(gap, fmaxf(fabsf(dx * o->c + dz * o->s) - o->hw, fabsf(-dx * o->s + dz * o->c) - o->hd)); } if (gap > most) { most = gap; *x = px; *z = pz; *fx = b->s; *fz = -b->c; } if (most > 5) break; } return; }
    if (what == BY_HALL) { *x = t->hall.x; *z = t->hall.z; }
    if (what == BY_PLANT) for (int k = 0; k < PLANTS; k++) { const Plant *w = &st->world.trade.power.plant[k]; if (w->on) { *x = w->x; *z = w->z; *fx = sinf(w->turn); *fz = -cosf(w->turn); break; } }
    if (what == BY_BED) { const Railway *net = &st->world.railway; if (net->count) { const Road *r = &net->line[net->count - 1]; const int i = r->n / 2; *x = r->x[i]; *z = r->z[i]; const float u = r->x[i + 1] - r->x[i], v = r->z[i + 1] - r->z[i], l = hypotf(u, v) + 1e-6f; *fx = u / l; *fz = v / l; } return; }
    if (what == BY_STATION) { *x = st->world.trade.rail.x; *z = st->world.trade.rail.z; return; } if (what == BY_TRAIN) { if (st->track.n) { const int i = (int)fmaxf((st->world.trade.rail.at - 24) / 2, 0); *x = st->track.x[i]; *z = st->track.z[i]; } return; }
    if (what == BY_TOWN) { *x = st->town.post.x; *z = st->town.post.z; return; }
    if (what == BY_LINE) for (int k = 0; k < WIRES; k++) { const Cable *c = &st->cable[k]; if (st->world.trade.power.wire[k].on && c->n > 2) { const int m = c->n / 2; *x = c->x[m]; *z = c->z[m]; const float a = c->x[m + 1] - c->x[m - 1], b = c->z[m + 1] - c->z[m - 1], l = hypotf(a, b) + 1e-6f; *fx = a / l; *fz = b / l; break; } }
    const char *paint = getenv("PAINT"); if (paint && what == BY_WORKS) { float q[4]; if (sscanf(paint, "%f,%f,%f,%f", q, q + 1, q + 2, q + 3) == 4) { *x = q[2]; *z = q[3]; const float l = hypotf(q[2] - q[0], q[3] - q[1]); *fx = (q[2] - q[0]) / l; *fz = (q[3] - q[1]) / l; return; } }
    int at_ = 0; if (what == BY_FARM) for (int k = 0; k < WORKS; k++) if (st->world.play.works[k].size == FARM) at_ = k; if (what == BY_SCHOOL || what == BY_FORGE || what == BY_SHELLS || what == BY_BASE) for (int k = WORKS; k-- > 0;) if (st->world.play.works[k].size == (what == BY_SCHOOL ? SCHOOL : what == BY_SHELLS ? SHELLS : what == BY_BASE ? BASE : FORGE)) at_ = k; if ((what == BY_WORKS || what == BY_FARM || what == BY_SCHOOL || what == BY_FORGE || what == BY_SHELLS || what == BY_BASE) && st->world.play.works[at_].on) { const Works *w = &st->world.play.works[at_]; *x = w->x; *z = w->z; *fx = sinf(w->turn); *fz = -cosf(w->turn); } if (what == BY_BOAT) { const Boat *b = &st->world.play.boat[0]; *x = b->x; *z = b->z; *fx = cosf(b->turn); *fz = sinf(b->turn); }
    if (what == BY_MIDDLE) *x = *z = 0; else if ((what == BY_PORT || what == BY_MINE) && y->half > 0) { *x = y->x; *z = y->z; *fx = -y->ox; *fz = -y->oz; }
    else if (what == BY_FRONT || what == BY_AVENUE) for (int k = 0; k < t->nway; k++) { const Way *a = &t->way[k]; if (what == BY_FRONT ? k == 0 : a->hw > 5) { int e = what == BY_FRONT ? a->n * 3 / 5 : 1; if (e > a->n - 2) return; float u = a->x[e + 1] - a->x[e], v = a->z[e + 1] - a->z[e], l = hypotf(u, v) + 1e-6f; *x = a->x[e]; *z = a->z[e]; *fx = u / l; *fz = v / l; return; } }
}
static double shoot(id<MTLTexture> t, int n, double *best) { // GPU time of the middle one of n frames, and of the best: other programs draw too
    float ms[64]; for (int k = 0; k < n + 8; k++) { @autoreleasepool { sync_world(0); id<MTLCommandBuffer> cb = render(t, 1, 12 + k / 60.f, nil); [cb commit]; [cb waitUntilCompleted]; if (cb.error) { fprintf(stderr, "GPU: %s\n", cb.error.localizedDescription.UTF8String); exit(1); }
        if (k >= 8) ms[k - 8] = (float)((cb.GPUEndTime - cb.GPUStartTime) * 1e3); usleep(6000); } }
    qsort(ms, n, sizeof *ms, cmpf); *best = ms[0]; return ms[n / 2];
}
static float shine_of(const uint8_t *c) { static float l[256]; if (!l[255]) for (int i = 0; i < 256; i++) { float x = i / 255.f; l[i] = x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); } return .0722f * l[c[0]] + .7152f * l[c[1]] + .2126f * l[c[2]]; }
static void readable(id<MTLTexture> t, float low[2], float at[2][2]) { // the lowest contrast between a letter and what is right around it, for small and big letters. 4.5 and 3 are the usual limits
    const int W = (int)t.width, H = (int)t.height; uint8_t *px[2]; const float dt = face.dt; face.dt = 0; low[0] = low[1] = 99;
    for (int i = 0; i < 2; i++) { @autoreleasepool { bare = i; sync_world(0); id<MTLCommandBuffer> cb = render(t, 1, 12.5f, nil); [cb commit]; [cb waitUntilCompleted]; px[i] = malloc((size_t)W * H * 4); [t getBytes:px[i] bytesPerRow:W * 4 fromRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0]; } }
    bare = 0; face.dt = dt; const Quad *q = quads[slot].contents; uint32_t from = 0; const float S = W / face.w; for (uint32_t n = 0; n < did.n; n++) if (q[n].kind == Q_BLUR && q[n].col >> 24 > 200) from = n; // what a page covers can't be read anyway
    for (uint32_t n = from; n < did.n; n++) { if (q[n].kind != Q_TEXT || q[n].col >> 24 < 150) continue;
        const int x0 = (int)fmaxf(q[n].box[0] * S, 2), y0 = (int)fmaxf(q[n].box[1] * S, 2), x1 = (int)fminf(q[n].box[2] * S, W - 3), y1 = (int)fminf(q[n].box[3] * S, H - 3); float most = 0, on = 0, off = 0; int non = 0, noff = 0;
        #define L(i, x, y) shine_of(px[i] + ((y) * W + (x)) * 4)
        #define CHANGE(x, y) fabsf(L(0, x, y) - L(1, x, y))
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) most = fmaxf(most, CHANGE(x, y));
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { float c = CHANGE(x, y); if (c > .8f * most) { on += L(0, x, y); non++; } else if (c < .1f * most && fmaxf(fmaxf(CHANGE(x - 2, y), CHANGE(x + 2, y)), fmaxf(CHANGE(x, y - 2), CHANGE(x, y + 2))) > .5f * most) { off += L(1, x, y); noff++; } }
        if (non < 20 || noff < 20 || x0 >= x1) continue;
        on /= non; off /= noff; const float c = (fmaxf(on, off) + .05f) / (fminf(on, off) + .05f); const int big = q[n].p >= 18; if (c < low[big]) { low[big] = c; at[big][0] = q[n].box[0]; at[big][1] = q[n].box[1]; } }
    free(px[0]); free(px[1]);
}
static void shots(NSString *dir, const char *only, id<MTLTexture> t, const char *prefix) {
    for (unsigned i = 0; i < sizeof SHOTS / sizeof *SHOTS; i++) { if (*only) { char all[512], one[32]; snprintf(all, sizeof all, ",%s,", only); snprintf(one, sizeof one, ",%s,", SHOTS[i].name); if (!strstr(all, one)) continue; }
        float x, z, fx, fz; by(SHOTS[i].by, &x, &z, &fx, &fz); x += fx * SHOTS[i].in - fz * SHOTS[i].side; z += fz * SHOTS[i].in + fx * SHOTS[i].side; const float yaw = atan2f(fx, -fz) + SHOTS[i].yaw;
        const int show = SHOTS[i].show; st->follow = SHOTS[i].by == BY_BOAT; if (!SHOTS[i].foot && !SHOTS[i].dist) { st->world.cam = (Cam){0}; Input none = {0}; game->tick(st, &none); } // what you see when a new game opens
        else if (!strcmp(SHOTS[i].name, "gunner")) { // you behind the sandbags. FIRE: how many ticks you shoot, YAW and PITCH: how you turn first, KEYS: what else you hold
            Input in = {0}; game->tick(st, &in); in.order.what = DO_JOIN; game->tick(st, &in); in.order.what = 0; for (int k = 0; k < 200; k++) game->tick(st, &in); in.yaw = getenv("YAW") ? strtof(getenv("YAW"), NULL) : 0; in.pitch = getenv("PITCH") ? strtof(getenv("PITCH"), NULL) : 0; game->tick(st, &in); in.yaw = in.pitch = 0;
            in.keys = getenv("KEYS") ? (uint32_t)atoi(getenv("KEYS")) : K_DIG; for (int k = getenv("FIRE") ? atoi(getenv("FIRE")) : 25; k > 0; k--) game->tick(st, &in); }
        else if (SHOTS[i].foot) { game->place(st, x, z, yaw, SHOTS[i].tilt); Input in = {K_DIG | K_FWD, 0, 0}, rest = {0}; for (int k = 0; k < SHOTS[i].dig * TICK_HZ; k++) game->tick(st, k % 8 < 5 ? &in : &(Input){K_DIG, 0, 0}); in.keys = K_BACK; for (int k = 0; k < SHOTS[i].dig * 5; k++) game->tick(st, k < SHOTS[i].dig * 2 ? &in : &rest); }
        else { Cam *c = &st->world.cam; c->mode = CAM_ABOVE; c->goal = (Pose){.at = {x, 0, z}, .yaw = yaw, .tilt = SHOTS[i].tilt, .dist = SHOTS[i].dist}; c->now = c->prev = c->goal; Input none = {0}; for (int k = 0; k < 240; k++) game->tick(st, &none); }
        st->ui = (Ui){.open = show == SHOW_TITLE ? 1.4f : 99, .survey = show == TOOL_SURVEY, .drawer = !strcmp(SHOTS[i].name, "people") ? YOUR_TOWN : !strcmp(SHOTS[i].name, "industry") ? INDUSTRY : !strcmp(SHOTS[i].name, "logistics") ? LOGISTICS : ENERGY, .list = getenv("LIST") != NULL, .listed = getenv("LIST") != NULL, .cards = 1, .tool = show == SHOW_SONAR ? TOOL_SURVEY : show == SHOW_PLACE || show == SHOW_DRAW || show == SHOW_PAINT || show == SHOW_PLOTS || show == SHOW_RAIL ? TOOL_BUILD : show <= TOOL_WAR ? show : 0, .plan = show == SHOW_RAIL ? PLAN_RAIL : show == SHOW_PLOTS ? PLAN_MILL : show == SHOW_PAINT ? PLAN_ZONE : show == SHOW_PLACE ? PLAN_CANNERY : show == SHOW_DRAW ? PLAN_ROAD : 0, .works = WORKS + 1, .build = show == TOOL_BUILD || show == SHOW_PLACE || show == SHOW_DRAW, .shown_cash = st->world.play.cash / 100.f, .kind = (st->world.kind + 2) % LANDS, .seed = 7, .trade = show == TOOL_TRADE && SHOTS[i].in < 20 ? (uint32_t)SHOTS[i].in : 0, .rank = getenv("RANK") ? (uint32_t)atoi(getenv("RANK")) : 0, .front = getenv("FRONT") != NULL, .fronted = getenv("FRONT") != NULL, .hidden = getenv("BARE") != NULL}; if (getenv("PAGE")) st->ui.page = 1, st->ui.own = getenv("OWN") != NULL, st->ui.goods = (uint32_t)atoi(getenv("PAGE")), st->ui.buying = getenv("BUYING") != NULL, st->ui.lot = 12000; if (getenv("PAGE") && getenv("ROLL")) { st->ui.rolls = st->ui.goods; for (int q = 0; q < 2; q++) st->ui.roll[q] = st->ui.rolled[q] = (float)atof(getenv("ROLL")); } if (getenv("LOOK")) st->ui.look = st->ui.steps_for = (uint32_t)atoi(getenv("LOOK")), st->ui.steps = getenv("STEPS") ? (uint32_t)atoi(getenv("STEPS")) : 1; memcpy(st->ui.from, (float[2]){st->world.cam.now.at[0], st->world.cam.now.at[2]}, sizeof st->ui.from); st->ui.reach = show == TOOL_SURVEY ? 4000 : show == SHOW_SONAR ? 60 : 0;
        if (show == SHOW_RAIL) st->ui.drawer = LOGISTICS;
        if (getenv("MOVE")) st->ui.tool = TOOL_BUILD, st->ui.plan = PLAN_MOVE + (uint32_t)atoi(getenv("MOVE")), st->ui.reach = 2;
        if (show == SHOW_PAINT && getenv("PAINT")) sscanf(getenv("PAINT"), "%f,%f", &st->ui.ghost[0], &st->ui.ghost[1]);
        if (show == SHOW_DRAW) { const Works *w_ = &st->world.play.works[0]; st->ui.ghost[0] = w_->x + sinf(w_->turn) * 42; st->ui.ghost[1] = w_->z - cosf(w_->turn) * 42; }
        if (show >= SHOW_GLOBE) { Globe *g = &st->globe; g->now = g->prev = g->goal = (GlobePose){SHOTS[i].side * .0174533f, SHOTS[i].in * .0174533f, SHOTS[i].dist}; g->mix = g->mix_prev = 1; g->on = 1; g->hover = 255; g->u.look = g->u.was = SHOTS[i].tilt; g->view = (uint32_t)SHOTS[i].tilt; g->u.wave = 4; g->flat = show > SHOW_GLOBE; g->opened = g->opened_prev = show == SHOW_GLOBE ? 0 : show == SHOW_GLOBE + 1 ? 1 : .5f; } else st->globe.mix = st->globe.mix_prev = st->globe.on = 0;
        face = (Face){.w = t.width / 2.f, .h = t.height / 2.f, .x = show == TOOL_WALK ? t.width * .3f : show == SHOW_PLACE ? t.width * .25f : show == SHOW_DRAW ? t.width * .46f : show == SHOW_PAINT ? t.width * .25f : -99, .y = t.height * (show == SHOW_DRAW ? .40f : show == SHOW_PAINT ? .25f : .24f), .dt = show == TOOL_WORLDS || show == SHOW_MENU ? .1f : 1 / 60.f, .front = show == SHOW_START || show == SHOW_SURE, .since = 9, .icons = getenv("ICONS") ? atoi(getenv("ICONS")) : 0, .logo = show == SHOW_START ? (int)SHOTS[i].side : 0}; { float mx, my; if (getenv("MOUSE") && sscanf(getenv("MOUSE"), "%f,%f", &mx, &my) == 2) face.x = mx * face.w, face.y = my * face.h; } if (show == SHOW_DRAW && getenv("HAND")) { Road *h = &st->ui.hand; const char *q = getenv("HAND"); int used; for (h->n = 0; h->n < ROADP / 2 && sscanf(q, "%f,%f%n", &h->x[h->n], &h->z[h->n], &used) == 2; h->n++) q += used; st->ui.drew = 1; face.held = 1; } /* a line half drawn */ if (show == SHOW_SURE) st->ui.tool = TOOL_SURE; if (show == SHOW_LEAVE) face.fade = .5f, st->ui.open = 0; if (show == SHOW_MENU) st->ui.tool = TOOL_MENU; const Trade kept = st->world.trade; if (!strcmp(SHOTS[i].name, "sellers")) { Trade *q = &st->world.trade; memset(q->deal, 0, sizeof q->deal); memset(q->cargo, 0, sizeof q->cargo); memset(q->stock, 0, sizeof q->stock); q->deal[0] = q->offer[2]; q->deal[0].until = st->world.play.tick + q->deal[0].days; st->ui.deal = 1; } if (!strcmp(SHOTS[i].name, "gpage")) st->ui.nation = 35; if (!strcmp(SHOTS[i].name, "energy")) st->ui.drawer = ENERGY; if (!strcmp(SHOTS[i].name, "logistics")) st->ui.drawer = LOGISTICS; if (!strcmp(SHOTS[i].name, "solar")) st->ui.plan = PLAN_SOLAR, st->ui.drawer = ENERGY; if (!strcmp(SHOTS[i].name, "tie")) st->world.trade.power.wire[1].on = 0; static int sailed; double w; for (int n = 0; show >= SHOW_GLOBE && n < 20 && !sailed; n++) shoot(t, 20, &w); if (show >= SHOW_GLOBE) sailed = 1; if (show == SHOW_RAIL) { shoot(t, 2, &w); if (st->ui.spots > 0) { Cam *v = &st->world.cam; v->goal.at[0] = st->ui.spot[0].x; v->goal.at[2] = st->ui.spot[0].z; v->goal.dist = 330; v->now = v->prev = v->goal; } shoot(t, 40, &w); } double g = shoot(t, 20, &w); save_png(t, [dir stringByAppendingFormat:@"/%s%s.png", prefix, SHOTS[i].name]); printf("%s%-8s GPU %.2f ms (best %.2f), %uk triangles", prefix, SHOTS[i].name, g, w, tris / 1000); st->world.trade = kept; float low[2], where[2][2]; readable(t, low, where); for (int b = 0; b < 2; b++) if (low[b] < 99) printf(", %s letters %.1f:1 at %.0f,%.0f", b ? "big" : "small", low[b], where[b][0], where[b][1]); putchar(10); }
}

// A moving picture, 20 frames for each second of play, without opening a window. "earth": from the port out to the whole Earth. "trade": around the port while it works.
static void film(NSString *dir, const char *what, id<MTLTexture> t) {
    const int earth = !strcmp(what, "earth"), n = earth ? 190 : 160; float x, z, fx, fz; by(BY_PORT, &x, &z, &fx, &fz); x += fx * 45; z += fz * 45; Cam *c = &st->world.cam; c->mode = CAM_ABOVE;
    c->goal = (Pose){.at = {x, 0, z}, .yaw = atan2f(fx, -fz) + (earth ? .5f : -.2f), .tilt = earth ? .42f : .40f, .dist = earth ? 170 : 210}; c->now = c->prev = c->goal; st->globe.mix = st->globe.mix_prev = st->globe.on = 0; st->ui = (Ui){.open = 99, .hidden = earth, .works = WORKS + 1, .shown_cash = st->world.play.cash / 100.f};
    face = (Face){.w = t.width, .h = t.height, .x = -99, .y = -99, .dt = 1 / 20.f}; if (t.width > 1300) face.w /= 2, face.h /= 2;
    for (int f = 0; f < n; f++) { @autoreleasepool {
        for (int k = 0; k < TICK_HZ / 20; k++) { Input in = {0}; if (!earth) in.yaw = .0006f; else if (f > 20 && (!st->globe.on || st->globe.goal.dist < 2.1f)) in.zoom = -.0085f; game->tick(st, &in); }
        sync_world(0); id<MTLCommandBuffer> cb = render(t, 1, 12 + f / 20.f, nil); [cb commit]; [cb waitUntilCompleted]; save_png(t, [dir stringByAppendingFormat:@"/%04d.png", f]); usleep(4000); } }
}

static void showroom(NSString *dir, id<MTLTexture> t, int from, int to) { // every model by itself on flat sand, in the colours this world gives it
    lone = 1; static Inst one[MODELS]; static int has[MODELS]; for (uint32_t i = 0; i < st->ninst; i++) { const int w = st->what[i]; if (!has[w]) { has[w] = 1; one[w] = st->inst[i]; } }
    for (int j = 0; j < GRID; j++) for (int i = 0; i < GRID; i++) { st->h[j][i] = 3; st->hole[j][i] = 0; memcpy(st->land[j][i], (uint8_t[4]){128, 128, 255, 0}, 4); memcpy(st->soil[j][i], (uint8_t[4]){255, 0, 0, 0}, 4); }
    for (int b = 0; b < NPATCH; b++) for (int a = 0; a < NPATCH; a++) { st->low[b][a] = 2; st->high[b][a] = 60; st->peak[b][a] = 3; st->opened[b][a] = 0; memset(st->err[b][a], 0, sizeof st->err[b][a]); }
    memset(st->roads, 0, sizeof st->roads); t_land = picture(MTLPixelFormatRGBA8Unorm, GRID, st->land, 4, YES); t_soil = picture(MTLPixelFormatRGBA8Unorm, GRID, st->soil, 4, YES); t_roads = picture(MTLPixelFormatRGBA8Unorm, RMAP, st->roads, 4, YES);
    st->world.play.made = 0; /* no ship at the quay */ st->nblocks = st->ndecks = 0; memset(&st->town, 0, sizeof st->town); memset(st->cell, 0, sizeof st->cell); st->ninst = 1; st->cell[NPATCH * NPATCH + 1] = 1; memset(&st->ui, 0, sizeof st->ui); st->ui.hidden = 1; st->ui.open = 99;
    for (int m = from; m < to; m++) { const Model *o = &mesh.model[m]; if (!o->lod[0].count || m == M_HAND || m == M_TOWN) continue;
        Inst k = one[m]; if (!has[m]) { k = (Inst){.h = 1, .c = 1, .a = is_plant(m) ? 0x5c9a34 : 0xf4ecd8, .b = 0xa4513a}; } const float l = hypotf(k.c, k.s); k.c = l; k.s = 0; k.p[0] = k.p[1] = k.p[2] = 0; k.p[1] = 3; st->inst[0] = k; st->what[0] = (uint16_t)m;
        const float fly = m == M_BOMBER ? 30 : m == M_FLASH || m == M_BOMB || m == M_SMOKE ? 3 : 0; st->inst[0].p[1] += fly == 3 ? 5 : fly; const float r = o->r * l, top = o->top * k.h, size = fmaxf(r, top * .62f); Cam *c = &st->world.cam; *c = (Cam){.mode = CAM_ABOVE}; c->goal = (Pose){.at = {0, fmaxf(3 + top * .42f - size * .42f, 2) + fly, 0}, .yaw = -.65f, .tilt = fly > 0 || top < r * .3f ? .5f : .24f, .dist = size * 2.3f + 1.0f}; c->now = c->prev = c->goal;
        for (int e = 0; e < 2; e++) { c->goal.yaw = e ? 2.3f : -.65f; c->now = c->prev = c->goal; double w; near_c.x = 1e9f; far_old = 1; shoot(t, 2, &w); save_png(t, [dir stringByAppendingFormat:@"/%03d%c.png", m, "ab"[e]]); }
        printf("%d: %u %u %u %u corners\n", m, o->lod[0].count, o->lod[1].count, o->lod[2].count, o->lod[3].count); }
}

int main(int argc, char **argv) { @autoreleasepool {
    char exe[4096]; if (realpath(argv[0], exe)) { *strrchr(exe, '/') = 0; chdir(exe); chdir(".."); } // run from anywhere
    const char *mode = argc > 1 ? argv[1] : "", *arg = argc > 2 ? argv[2] : ""; setvbuf(stdout, NULL, _IOLBF, 0);
    dev = MTLCreateSystemDefaultDevice(); queue = [dev newCommandQueue]; inflight = dispatch_semaphore_create(2);
    verts = [dev newBufferWithLength:(NSUInteger)VCAP * sizeof(Vtx) options:MTLResourceStorageModeShared]; ixs = [dev newBufferWithLength:(NSUInteger)ICAP * 4 options:MTLResourceStorageModeShared]; mesh.v = verts.contents; mesh.ix = ixs.contents;
    ballv = [dev newBufferWithLength:(NSUInteger)GLOBE_VCAP * sizeof(GlobeVtx) options:MTLResourceStorageModeShared]; balli = [dev newBufferWithLength:(NSUInteger)GLOBE_ICAP * 4 options:MTLResourceStorageModeShared]; ball.v = ballv.contents; ball.ix = balli.contents; for (int i = 0; i < 3; i++) toybuf[i] = [dev newBufferWithLength:GLOBE_TOYS * sizeof(GlobeToy) options:MTLResourceStorageModeShared];
    statebuf = [dev newBufferWithLength:st_cap options:MTLResourceStorageModeShared]; st = statebuf.contents; // the graphics chip reads the land and the copies straight from the game's memory
    for (int i = 0; i < 3; i++) lists[i] = [dev newBufferWithLength:(NSUInteger)LIST * 4 options:MTLResourceStorageModeShared], quads[i] = [dev newBufferWithLength:QUADS * sizeof(Quad) options:MTLResourceStorageModeShared]; type = malloc(sizeof *type);
    { // The land's triangles at each level of detail, with a flap around the edge that hides cracks between levels.
        static uint16_t ix[60000]; uint32_t n = 0;
        for (int l = 0; l < NLOD; l++) { const int k = 1 << l; land_lod[l].first = n; 
            #define N(i, j) (uint16_t)((i) + (j) * 64)
            for (int j = 0; j < PATCH; j += k) for (int i = 0; i < PATCH; i += k) { uint16_t A = N(i, j), B = N(i + k, j), C = N(i, j + k), D = N(i + k, j + k), odd[6] = {A, D, B, A, C, D}, even[6] = {A, C, B, B, C, D}; memcpy(ix + n, (i / k + j / k) & 1 ? odd : even, 12); n += 6; }
            for (int s = 0; s < 4; s++) for (int i = 0; i < PATCH; i += k) { uint16_t a = s == 0 ? N(i, 0) : s == 1 ? N(PATCH, i) : s == 2 ? N(i + k, PATCH) : N(0, i + k), b = s == 0 ? N(i + k, 0) : s == 1 ? N(PATCH, i + k) : s == 2 ? N(i, PATCH) : N(0, i), q[6] = {a, b, a | SKIRT, b, b | SKIRT, a | SKIRT}; memcpy(ix + n, q, 12); n += 6; }
            land_lod[l].count = n - land_lod[l].first; }
        landix = [dev newBufferWithBytes:ix length:n * 2 options:MTLResourceStorageModeShared]; }
    MTLDepthStencilDescriptor *dd = [MTLDepthStencilDescriptor new]; dd.depthCompareFunction = MTLCompareFunctionGreater; dd.depthWriteEnabled = YES; ds_on = [dev newDepthStencilStateWithDescriptor:dd];
    dd.depthWriteEnabled = NO; dd.depthCompareFunction = MTLCompareFunctionGreaterEqual; ds_sky = [dev newDepthStencilStateWithDescriptor:dd]; dd.depthWriteEnabled = YES; dd.depthCompareFunction = MTLCompareFunctionLess; ds_shadow = [dev newDepthStencilStateWithDescriptor:dd]; dd.depthCompareFunction = MTLCompareFunctionAlways; ds_all = [dev newDepthStencilStateWithDescriptor:dd];
    sm_near = target(MTLPixelFormatDepth16Unorm, 2048, 2048, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); sm_far = target(MTLPixelFormatDepth16Unorm, 4096, 4096, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
    if (!load_shaders() || !load_game()) return 1;
    t_src = newest_src();
    if (!strcmp(mode, "--shots")) { // pictures without opening a window: --shots folder kind seed names 1280x800 minutes. After that many minutes of somebody playing
        NSString *dir = @(*arg ? arg : "build/shots"); [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil]; const char *kind = argc > 3 ? argv[3] : "0", *seed = argc > 4 ? argv[4] : "1", *only = argc > 5 ? argv[5] : "", *size = argc > 6 ? argv[6] : ""; int w = 1280, h = 800; sscanf(size, "%dx%d", &w, &h);
        id<MTLTexture> t = target(MTLPixelFormatBGRA8Unorm_sRGB, w * 2, h * 2, 1, MTLStorageModeShared, MTLTextureUsageRenderTarget);
        for (uint32_t k = 0; k < LANDS; k++) if (!strcmp(kind, "all") || atoi(kind) == (int)k) { char pre[16] = ""; if (!strcmp(kind, "all")) snprintf(pre, sizeof pre, "%u-", k); new_world(k, (uint32_t)atoi(seed)); if (getenv("SAVE")) { FILE *f = fopen(getenv("SAVE"), "rb"); if (!f || !get_state(f, SAVE_MAGIC)) { fprintf(stderr, "no such save\n"); return 1; } fclose(f); upload(); } /* pictures of a game that was saved */ if (argc > 7) { Pilot a = {.lazy = 8, .sun = getenv("SUN") != NULL}; for (int q = 0; q < (int)(atof(argv[7]) * 60 * TICK_HZ); q++) { Input in = {.order = game->pilot(&a, st)}; game->tick(st, &in); } } if (!strncmp(only, "film-", 5)) film(dir, only + 5, t); else shots(dir, only, t, pre); }
        return 0;
    }
    if (!strcmp(mode, "--models")) { // every model by itself, from two sides: --models folder first last
        NSString *dir = @(*arg ? arg : "build/models"); [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
        id<MTLTexture> t = target(MTLPixelFormatBGRA8Unorm_sRGB, 960, 720, 1, MTLStorageModeShared, MTLTextureUsageRenderTarget); new_world(LAND_ZANZIBAR, 1); face = (Face){.w = 480, .h = 360, .x = -99, .y = -99, .dt = 1 / 60.f};
        showroom(dir, t, argc > 3 ? atoi(argv[3]) : 0, argc > 4 ? atoi(argv[4]) : MODELS); return 0;
    }
    if (!strcmp(mode, "--savetest")) { // in its own folder, so it can never touch your real save
        mkdir("build/savetest", 0755); if (chdir("build/savetest")) return 1; saving = 1; new_world(LAND_RED, 7); char path[96], aside[128]; save_path(path, "sav"); snprintf(aside, sizeof aside, "%s.unreadable", path); remove(path); remove(aside);
        const float *q = st->site.harbour, *in2 = st->site.inland; game->place(st, q[0] + in2[0] * 90, q[1] + in2[1] * 90, .05f, -.9f); Input in = {K_DIG, 0, 0}; for (int k = 0; k < 10 * TICK_HZ; k++) game->tick(st, &in);
        size_t full = SAVED + st->world.nbricks * sizeof st->world.dig[0]; void *want = malloc(full); memcpy(want, st, full); uint32_t n = st->world.nbricks; save_game();
        new_world(LAND_CHAIN, 3); int loaded = load_save(path), same = loaded && !memcmp(want, st, full);
        truncate(path, 5000); new_world(LAND_CHAIN, 3); int refused = !load_save(path), kept = st->world.kind == LAND_CHAIN && st->world.nbricks == 0 && access(aside, F_OK) == 0;
        // A save from version 5, when the world was 256 bricks wide, must open with every brick where it was.
        ((State *)want)->world.food.village = ((State *)want)->world.food.grown = 0; /* an old save never starts as a village */ remove(path); remove(aside); memcpy(st, want, full); upload(); for (uint32_t i = 0; i < n; i++) { uint32_t w = st->world.where[i], off = (BX - 256) / 2; st->world.where[i] = (w / (BX * BX) * 256 + w / BX % BX - off) * 256 + w % BX - off; }
        FILE *v5 = fopen(path, "wb"); if (v5) { FileHeader h = {SAVE_MAGIC, 5, offsetof(State, world.play)}; fwrite(&h, sizeof h, 1, v5); fwrite(st, h.size, 1, v5); fwrite(st->world.dig, sizeof st->world.dig[0], n, v5); fclose(v5); } new_world(LAND_CHAIN, 3); int older = load_save(path) && !memcmp(want, st, full); if (!older) { const char *x = (char *)want, *y = (char *)st; size_t at = 0; while (at < full && x[at] == y[at]) at++; printf("version 5: differs at %zu of %zu, play starts at %zu, food %zu, earth %zu, trade %zu\n", at, full, offsetof(State, world.play), offsetof(State, world.food), offsetof(State, world.earth), offsetof(State, world.trade)); }
        // Saves from version 7, when Zanzibar was alone on the Earth, 8, before the warehouse, and 9, before the orders: your country comes back as it was.
        for (uint32_t v = 7; v <= 12; v++) { new_world(LAND_ZANZIBAR, 1); st->world.food.village = st->world.food.grown = 0; game->wake(st); /* the town was there already */ for (int k = 0; k < 3 * DAY; k++) { Input none = {0}; game->tick(st, &none); } Play *mine = malloc(sizeof *mine); *mine = st->world.play; if (v < 11) mine->open = mine->fresh = 0; /* not in those saves: they fill in within the hour */ char home[96]; save_path(home, "sav"); FILE *v7 = fopen(home, "wb"); if (v7) { if (v == 12) st->world.trade.market.legacy[11] = (Bid){.on = 1, .buy = 1, .good = G_FISH, .price = 123, .kg = 98700};
            const size_t at = v == 12 ? offsetof(State, world.bid) : v == 11 ? offsetof(State, world.kept) : offsetof(State, world.play); FileHeader h = {SAVE_MAGIC, v, (uint32_t)(v >= 11 ? at : old_size(v))}; Old *o = malloc(sizeof *o); old_write(o, st); fwrite(&h, sizeof h, 1, v7); fwrite(st, at, 1, v7); fwrite(o, h.size - at, 1, v7); free(o); fclose(v7); } new_world(LAND_CHAIN, 3); older &= load_save(home) && (v != 12 || (st->world.nbid == 12 && st->world.bid[11].on && st->world.bid[11].kg == 98700)) && !memcmp(mine, &st->world.play, sizeof *mine) && st->world.earth.n.made && st->world.earth.past.n > 0 && (v >= 9 || !st->world.food.stock[0]) && (v >= 10 || !st->world.trade.offer[0].on) && st->world.kept.on; if (!older) { const char *x = (char *)mine, *y = (char *)&st->world.play; size_t at = 0; while (at < sizeof *mine && x[at] == y[at]) at++; printf("version %u: differs at %zu of %zu, earth %d, past %u, stock %d, offer %d\n", v, at, sizeof *mine, st->world.earth.n.made, st->world.earth.past.n, st->world.food.stock[0], st->world.trade.offer[0].on); } free(mine); remove(home); } new_world(LAND_CHAIN, 3);
        new_world(LAND_ZANZIBAR, 1); save_game(); new_world(LAND_CHAIN, 3); save_game(); FILE *old = fopen("saves/island.sav", "wb"); if (old) fclose(old); struct timeval later[2] = {{time(NULL) + 60, 0}, {time(NULL) + 60, 0}}; utimes("saves/island.sav", later); char last[512] = ""; last_save(last, sizeof last); const int right = strstr(last, "world-6-1") != NULL; // a newer save of the old game, or of an island you only looked at, must not hide yours
        new_world(LAND_ZANZIBAR, 1); st->world.play.tick = 4321; fresh(); FILE *put = fopen("saves/old/zanzibar-1.sav", "rb"); int kept2 = st->world.play.tick == 0 && access("saves/world-6-1.sav", F_OK) && put && get_state(put, SAVE_MAGIC) && st->world.play.tick == 4321; if (put) fclose(put); st->world.play.tick = 5; fresh(); kept2 &= !access("saves/old/zanzibar-1.sav", F_OK) && !access("saves/old/zanzibar-2.sav", F_OK); remove("saves/old/zanzibar-1.sav"); remove("saves/old/zanzibar-2.sav"); // a new game keeps every old one
        printf("save test: dug %u bricks, loads back exactly %d, damaged save set aside %d, old game's save ignored %d, versions 5 and 7 to 12 open %d, a new game keeps the old one %d\n", n, same, refused && kept, right, older, kept2); return !(kept2 && n && same && refused && kept && right && older);
    }
    if (!strcmp(mode, "--replay")) { // re-run a recording exactly
        FILE *f = fopen(*arg ? arg : "build/last.rec", "rb"); Input in; if (!f || !get_state(f, REC_MAGIC)) { fprintf(stderr, "no usable recording\n"); return 1; }
        int n = 0; while (fread(&in, sizeof in, 1, f) == 1) { game->tick(st, &in); n++; } const uint64_t *u = st->world.dug; printf("replayed %d ticks, ended at %.4f %.4f %.4f, looking at %.4f %.4f from %.4f, dug %llu\n", n, st->player.pos[0], st->player.pos[1], st->player.pos[2], st->world.cam.now.at[0], st->world.cam.now.at[2], st->world.cam.now.dist, u[0] + u[1] + u[2] + u[3] + u[4]); return 0;
    }
    saving = !*mode; char last[512] = ""; last_save(last, sizeof last);
    if (!strcmp(mode, "--world")) { saving = 1; new_world((uint32_t)atoi(arg), argc > 3 ? (uint32_t)atoi(argv[3]) : 1); }
    else if (saving && *last && load_save(last)) upload(); else new_world(LAND_ZANZIBAR, 1); // home first, until you have played there
    if (!strcmp(mode, "--drive")) { driving = 1; run_for = 150; }
    if (!*mode || driving) face.front = 1, face.fade = 0; // the game opens with its start screen
    if (!strcmp(mode, "--bench")) { run_for = *arg ? atof(arg) : 30; samples = malloc(4 << 20); }
    else record();
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    NSApplication *a = NSApplication.sharedApplication; a.activationPolicy = driving ? NSApplicationActivationPolicyProhibited : NSApplicationActivationPolicyRegular; app = [App new]; a.delegate = app;
    NSMenu *bar = [NSMenu new], *sub = [NSMenu new]; NSMenuItem *it = [NSMenuItem new]; [bar addItem:it]; it.submenu = sub; [sub addItemWithTitle:@"Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"]; [sub addItemWithTitle:@"Quit Foundry" action:@selector(terminate:) keyEquivalent:@"q"]; a.mainMenu = bar;
    [a run];
} return 0; }

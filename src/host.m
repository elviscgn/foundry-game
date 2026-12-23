// Window, Metal, input, hot reload, recording and picture mode. The game itself is in game.dylib.
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <dirent.h>
#include <dlfcn.h>
#include <simd/simd.h>
#include <sys/stat.h>
#include <time.h>
#include <pthread/qos.h>
#include "game.h"

#define SCALE 1.5 // the 3D picture, in pixels per point. The screen has 2, and text is drawn at 2. Lower is cooler.
#define NEAR_R 58.0f
#define FAR_R 1330.0f
typedef struct { simd_float4x4 vp, shadow[2], inv; simd_float4 eye, sun, fog; simd_float4x4 hand; float pal[PALETTE][4]; } Frame;
typedef struct { uint32_t magic, version; uint64_t size; } FileHeader; // then everything in State that is saved, then the dug bricks
#define REC_MAGIC 0x34524446u
#define SAVE_MAGIC 0x31534446u

static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) * 1e-9; }
static struct timespec mtime(const char *p) { struct stat s; return stat(p, &s) ? (struct timespec){0} : s.st_mtimespec; }
static int newer(struct timespec a, struct timespec b) { return a.tv_sec != b.tv_sec ? a.tv_sec > b.tv_sec : a.tv_nsec > b.tv_nsec; }

@interface View : NSView @end
@interface App : NSObject <NSApplicationDelegate, NSWindowDelegate> @end

enum { PP_MODELS, PP_LAND, PP_CELLS, PP_DUG, PP_GRASS, PP_WATER, PP_SKY, PP_S_MODELS, PP_S_LAND, PP_S_CELLS, PP_S_DUG, PP_POST, NPIPE };
static const char *const PIPE[NPIPE][2] = {{"scene_v", "scene_f"}, {"land_v", "land_f"}, {"cells_v", "land_f"}, {"dug_v", "land_f"}, {"grass_v", "grass_f"}, {"water_v", "water_f"}, {"sky_v", "sky_f"}, {"scene_s", 0}, {"land_s", 0}, {"cells_s", 0}, {"dug_s", 0}, {"post_v", "post_f"}};
#define LIST (MAX_INST * 2u + 4096u) // numbers of the copies and patches seen by the camera and by both shadows

static App *app; static View *view; static NSWindow *win; static NSTextField *hud; static CAMetalLayer *layer;
static id<MTLDevice> dev; static id<MTLCommandQueue> queue; static id<MTLBuffer> verts, ixs, statebuf, lists[3], landix; static Span land_lod[NLOD];
static id<MTLRenderPipelineState> stage[NPIPE]; static id<MTLDepthStencilState> ds_on, ds_sky, ds_shadow;
static id<MTLTexture> msaa, depth, pic, sm_near, sm_far, t_land, t_soil, t_height, t_noise, t_detail, t_roads; static dispatch_semaphore_t inflight;
static void *lib; static const GameApi *game; static State *st; static size_t st_cap = sizeof(State); static Mesh mesh;
static struct timespec t_dylib, t_shader, t_src; static _Atomic int building;
static uint32_t keys; static float look_x, look_y, zoom_in, cur_x, cur_y; static View3 eye3; static int captured; static FILE *rec; static char status[160];
static simd_float3 near_c = {1e9f, 0, 0}; static int far_ready; static uint32_t tris; static int far_old, saving; static NSTextField *bag, *cross; static double saved_t;
static double acc, last_t, stat_t, worst, cpu_sum; static int frames, late; static _Atomic(double) gpu_ms; static double run_for, bench_t0;
static float *samples; static int nsamples;

static int load_shaders(void) {
    NSError *err = nil; NSString *shared = [NSString stringWithContentsOfFile:@"src/shared.h" encoding:NSUTF8StringEncoding error:&err], *src = [NSString stringWithContentsOfFile:@"shaders/scene.metal" encoding:NSUTF8StringEncoding error:&err];
    if (!src || !shared) return 0;
    t_shader = mtime("shaders/scene.metal"); src = [[shared stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""] stringByAppendingFormat:@"\n#line 1\n%@", src];
    id<MTLLibrary> l = [dev newLibraryWithSource:src options:nil error:&err];
    if (!l) { fprintf(stderr, "shader: %s\n", err.localizedDescription.UTF8String); return 0; }
    id<MTLRenderPipelineState> out[NPIPE];
    for (int i = 0; i < NPIPE; i++) {
        MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new]; const int shadow = !PIPE[i][1], last = i == PP_POST;
        d.vertexFunction = [l newFunctionWithName:@(PIPE[i][0])];
        if (!shadow) { d.fragmentFunction = [l newFunctionWithName:@(PIPE[i][1])]; d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB; d.rasterSampleCount = last ? 1 : 4; }
        if (!last) d.depthAttachmentPixelFormat = shadow ? MTLPixelFormatDepth16Unorm : MTLPixelFormatDepth32Float;
        if (!(out[i] = [dev newRenderPipelineStateWithDescriptor:d error:&err])) { fprintf(stderr, "pipeline %s: %s\n", PIPE[i][0], err.localizedDescription.UTF8String); return 0; }
    }
    for (int i = 0; i < NPIPE; i++) stage[i] = out[i];
    return 1;
}

static void wait_idle(void) { id<MTLCommandBuffer> c = [queue commandBuffer]; [c commit]; [c waitUntilCompleted]; }

// ---- files ----
static void save_path(char out[96], const char *end) { snprintf(out, 96, "saves/world-%u-%u.%s", st->world.kind, st->world.seed, end); }
static int put_state(FILE *f, uint32_t magic) { FileHeader h = {magic, STATE_VERSION, SAVED}; size_t n = st->world.nbricks; return fwrite(&h, sizeof h, 1, f) == 1 && fwrite(st, SAVED, 1, f) == 1 && fwrite(st->world.dig, sizeof st->world.dig[0], n, f) == n; }
static int get_state(FILE *f, uint32_t magic) { // all or nothing: a bad file leaves the game as it was
    FileHeader h; if (fread(&h, sizeof h, 1, f) != 1 || h.magic != magic || h.version != STATE_VERSION || h.size != SAVED) return 0;
    State *in = malloc(SAVED + sizeof in->world.dig); size_t n = 0; int ok = fread(in, SAVED, 1, f) == 1 && (n = in->world.nbricks) <= BRICKS && in->world.kind < LANDS && fread(in->world.dig, sizeof in->world.dig[0], n, f) == n;
    if (ok) { wait_idle(); memset(st, 0, offsetof(State, version)); memcpy(st, in, SAVED + n * sizeof in->world.dig[0]); game->wake(st); }
    free(in); return ok;
}
static void save_game(void) { // written beside the old one first, so a crash never ruins it
    if (!saving) return; char to[96], tmp[96]; save_path(to, "sav"); save_path(tmp, "tmp"); mkdir("saves", 0755); FILE *f = fopen(tmp, "wb"); if (!f) return;
    int ok = put_state(f, SAVE_MAGIC); ok &= fclose(f) == 0; if (ok) rename(tmp, to); else snprintf(status, sizeof status, "COULD NOT SAVE"); saved_t = now();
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
static id<MTLTexture> picture(MTLPixelFormat f, NSUInteger size, const void *bytes, NSUInteger px, BOOL mips) {
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:size height:size mipmapped:mips]; d.usage = MTLTextureUsageShaderRead; d.storageMode = MTLStorageModePrivate;
    id<MTLTexture> t = [dev newTextureWithDescriptor:d]; id<MTLBuffer> b = [dev newBufferWithBytes:bytes length:size * size * px options:MTLResourceStorageModeShared]; id<MTLCommandBuffer> cb = [queue commandBuffer]; id<MTLBlitCommandEncoder> e = [cb blitCommandEncoder];
    [e copyFromBuffer:b sourceOffset:0 sourceBytesPerRow:size * px sourceBytesPerImage:size * size * px sourceSize:MTLSizeMake(size, size, 1) toTexture:t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
    if (mips) [e generateMipmapsForTexture:t]; [e optimizeContentsForGPUAccess:t]; [e endEncoding]; [cb commit]; return t;
}
static void upload(void) { // after the world was rebuilt
    static _Float16 half[GRID * GRID]; for (int i = 0; i < GRID * GRID; i++) half[i] = (_Float16)st->h[0][i];
    if (game->build(st, &mesh)) fprintf(stderr, "game: ran out of vertices, scene is incomplete\n");
    t_land = picture(MTLPixelFormatRGBA8Unorm, GRID, st->land, 4, YES); t_soil = picture(MTLPixelFormatRGBA8Unorm, GRID, st->soil, 4, YES); t_height = picture(MTLPixelFormatR16Float, GRID, half, 2, NO); t_noise = picture(MTLPixelFormatRGBA8Unorm, NOISE, mesh.noise, 4, YES); t_detail = picture(MTLPixelFormatRGBA8Unorm, NOISE, mesh.detail, 4, YES); t_roads = picture(MTLPixelFormatRGBA8Unorm, RMAP, st->roads, 4, YES);
    far_ready = 0; near_c.x = 1e9f;
}
static void new_world(uint32_t kind, uint32_t seed) { double t = now(); wait_idle(); game->start(st, kind, seed); upload(); snprintf(status, sizeof status, "world %u-%u in %.0f ms, %u things", kind, seed, (now() - t) * 1e3, st->ninst); printf("%s\n", status); }

static int load_game(void) {
    NSError *err = nil; static int gen; struct timespec stamp = mtime("build/game.dylib");
    NSString *copy = [NSString stringWithFormat:@"build/live-%d-%d.dylib", getpid(), gen++]; // a fresh name, or macOS keeps the old code
    [NSFileManager.defaultManager removeItemAtPath:copy error:nil];
    if (![NSFileManager.defaultManager copyItemAtPath:@"build/game.dylib" toPath:copy error:&err]) { fprintf(stderr, "game: %s\n", err.localizedDescription.UTF8String); return 0; }
    void *h = dlopen([NSURL fileURLWithPath:copy].path.UTF8String, RTLD_NOW | RTLD_LOCAL); unlink(copy.fileSystemRepresentation);
    const GameApi *(*get)(void) = h ? (const GameApi *(*)(void))dlsym(h, "game_api") : NULL;
    if (!get) { fprintf(stderr, "game: %s\n", dlerror()); if (h) dlclose(h); return 0; }
    const GameApi *g = get(); if (g->state_size != st_cap) { t_dylib = stamp; snprintf(status, sizeof status, "RESTART NEEDED: the game's memory layout changed"); printf("%s\n", status); dlclose(h); return 0; }
    double t = now(); int first = !game; wait_idle(); void *old = lib; lib = h; game = g; t_dylib = stamp;
    if (!first) { game->wake(st); upload(); snprintf(status, sizeof status, "reloaded in %.0f ms", (now() - t) * 1e3); printf("%s\n", status); } // the world is rebuilt from code; you stay put
    if (old) dlclose(old);
    return 1;
}
static struct timespec newest_src(void) { static const char *const E[] = {".c", ".h", 0}; return newest("src", E, NULL, 0); }
static void hot_reload(void) { // called twice a second
    if (newer(mtime("shaders/scene.metal"), t_shader)) { double t = now(); t_shader = mtime("shaders/scene.metal"); snprintf(status, sizeof status, load_shaders() ? "shaders reloaded in %.0f ms" : "SHADER ERROR, see terminal", (now() - t) * 1e3); printf("%s\n", status); }
    struct timespec s = newest_src();
    if (newer(s, t_src) && !building) { t_src = s; building = 1; double t = now();
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ int r = system("make -s -j4 build/game.dylib"); double ms = (now() - t) * 1e3;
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

static void sync_world(void) { slot = (slot + 1) % 3; if (game->update(st, &mesh, slot)) { near_c.x = 1e9f; far_old = 1; } }
static id<MTLCommandBuffer> render(id<MTLTexture> dst, float alpha, float time, id<CAMetalDrawable> present) {
    int w = (int)lrint(dst.width * SCALE / 2), h = (int)lrint(dst.height * SCALE / 2);
    if (!pic || (int)pic.width != w || (int)pic.height != h) { msaa = target(MTLPixelFormatBGRA8Unorm_sRGB, w, h, 4, MTLStorageModeMemoryless, MTLTextureUsageRenderTarget); depth = target(MTLPixelFormatDepth32Float, w, h, 4, MTLStorageModeMemoryless, MTLTextureUsageRenderTarget); pic = target(MTLPixelFormatBGRA8Unorm_sRGB, w, h, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); }
    const Player *p = &st->player; game->view(st, alpha, look_x, look_y, &eye3); simd_float3 eye = {eye3.eye[0], eye3.eye[1], eye3.eye[2]};
    float yaw = eye3.yaw, pitch = eye3.pitch, cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    simd_float3 r = {cy, 0, sy}, fwd = {sy * cp, sp, -cy * cp}, u = simd_cross(r, fwd);
    static float fov; if (!fov || eye3.foot < 1) fov = eye3.fov; fov += (eye3.fov - fov) * .12f; // view widens a little at speed
    float f = 1 / tanf(.5f * fov), a = (float)w / h, zn = .12f, zoom = f / 2.5f * h / 1200;
    simd_float4x4 V = {{{r.x, u.x, -fwd.x, 0}, {r.y, u.y, -fwd.y, 0}, {r.z, u.z, -fwd.z, 0}, {-simd_dot(r, eye), -simd_dot(u, eye), simd_dot(fwd, eye), 1}}};
    simd_float4x4 P = {{{f / a, 0, 0, 0}, {0, f, 0, 0}, {0, 0, 0, -1}, {0, 0, zn, 0}}}; // reversed depth, no far limit
    static Frame F; simd_float3 sun = simd_normalize((simd_float3){.62f, .66f, .42f}); memcpy(F.pal, mesh.pal, sizeof F.pal);
    F.vp = simd_mul(P, V); F.inv = simd_inverse(F.vp); F.eye = simd_make_float4(eye, time); F.sun = simd_make_float4(sun, st->town.port.ax); F.fog.y = st->town.port.az; F.fog.z = eye3.foot; F.fog.w = .00019f - .00014f * fminf(fmaxf(eye.y - 60, 0) / 900, 1); // thinner air when you look down
    id<MTLCommandBuffer> cb = [queue commandBuffer]; uint32_t *list = lists[slot].contents; list[0] = st->cell[NPATCH * NPATCH]; listed = 1; // number 0: a copy that is not moved or turned
    // Shadows are only redrawn when you walk far enough or dig. Digging is always close, so the far one can wait.
    // On foot the sharp shadows sit around you; from above, around what you look at, wider as you climb.
    static float near_r = NEAR_R; float dist = eye3.dist * (1 - eye3.foot), want = dist < 45 ? NEAR_R : dist < 95 ? 100 : dist < 200 ? 190 : 330;
    simd_float3 mid = eye + ((simd_float3){eye3.at[0], eye3.at[1], eye3.at[2]} - eye) * (1 - eye3.foot); if (want != near_r) { near_r = want; near_c.x = 1e9f; }
    int moved = simd_distance(near_c, mid) > near_r * .12f;
    if (moved && far_old) far_ready = far_old = 0;
    if (!far_ready) { F.shadow[1] = light(sun, (simd_float3){0, 0, 0}, FAR_R, 1600); draw_shadow(cb, sm_far, F.shadow[1], eye, 1, 2); far_ready = 1; }
    if (moved) { near_c = mid; F.fog.x = near_r / NEAR_R; F.shadow[0] = light(sun, mid, near_r, 260 + near_r); draw_shadow(cb, sm_near, F.shadow[0], eye, zoom, 1); }
    float sw = p->swing ? (p->swing + alpha) : 0, q = sw < SWING_HIT ? sw / SWING_HIT : 1 - (sw - SWING_HIT) / (SWING_LEN - SWING_HIT); q = fmaxf(q, 0);
    float tilt = .18f + (sw && sw < SWING_HIT ? .75f * sinf(q * 3.1416f) * (1 - q) : 0) - 1.15f * q * q, ct = cosf(tilt), stt = sinf(tilt), cz = cosf(.22f), sz = sinf(.22f);
    simd_float3 hx = r * cz + u * sz, hy0 = u * cz - r * sz, hy = hy0 * ct - fwd * stt, hz = -fwd * ct - hy0 * stt, ho = eye + r * .46f + u * (-.44f - .02f * q - .75f * (1 - p->axe) * (1 - p->axe)) + fwd * (.72f + .10f * q);
    F.hand = (simd_float4x4){{simd_make_float4(hx, 0), simd_make_float4(hy, 0), simd_make_float4(hz, 0), simd_make_float4(ho, 1)}};
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new];
    d.colorAttachments[0].texture = msaa; d.colorAttachments[0].resolveTexture = pic; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
    d.depthAttachment.texture = depth; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.clearDepth = 0; d.depthAttachment.storeAction = MTLStoreActionDontCare;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setVertexBytes:&F length:sizeof F atIndex:1]; [e setFragmentBytes:&F length:sizeof F atIndex:1];
    id<MTLTexture> tex[8] = {sm_near, sm_far, t_land, t_soil, t_height, t_noise, t_detail, t_roads}; [e setFragmentTextures:tex withRange:NSMakeRange(0, 8)]; [e setVertexTextures:tex withRange:NSMakeRange(0, 8)]; [e setDepthStencilState:ds_on];
    Eye k = look_from(F.vp, eye, zoom, 0); k.clear = 9 * (1 - eye3.foot); draw_world(e, &k, &tris);
    [e setRenderPipelineState:stage[PP_MODELS]];
    if (mesh.fx_count) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:fx_first(slot) vertexCount:mesh.fx_count instanceCount:1 baseInstance:0];
    if (!p->fly && eye3.foot > .98f && p->axe > 0) { const Span *o = &mesh.model[mesh.hand].lod[0]; [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:o->count indexType:MTLIndexTypeUInt32 indexBuffer:ixs indexBufferOffset:o->first * 4 instanceCount:1 baseVertex:0 baseInstance:0]; }
    if (eye3.foot > .5f || dist < 70) { [e setRenderPipelineState:stage[PP_GRASS]]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:45 instanceCount:TUFTS * TUFTS]; tris += TUFTS * TUFTS * 15; }
    [e setRenderPipelineState:stage[PP_WATER]]; [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    [e setRenderPipelineState:stage[PP_SKY]]; [e setDepthStencilState:ds_sky]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; [e endEncoding];
    // Up to the screen's own resolution.
    d = [MTLRenderPassDescriptor new]; d.colorAttachments[0].texture = dst; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionStore;
    e = [cb renderCommandEncoderWithDescriptor:d]; [e setRenderPipelineState:stage[PP_POST]]; [e setFragmentTexture:pic atIndex:0]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; [e endEncoding];
    if (present) [cb presentDrawable:present]; return cb;
}

static int cmpf(const void *a, const void *b) { float x = *(float *)a, y = *(float *)b; return (x > y) - (x < y); }

static int above(void) { return st->world.cam.mode == CAM_ABOVE; }

@implementation View
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (CALayer *)makeBackingLayer { return layer; }
- (void)setFrameSize:(NSSize)s { [super setFrameSize:s]; layer.contentsScale = 2; layer.drawableSize = CGSizeMake(fmax(16, s.width * 2), fmax(16, s.height * 2)); }
- (void)capture:(int)on { if (captured == on) return; captured = on; keys = 0; CGAssociateMouseAndMouseCursorPosition(!on); if (on) [NSCursor hide]; else [NSCursor unhide]; }
- (void)mouseDown:(NSEvent *)e { [self at:e]; if (above()) keys |= K_GRAB; else if (captured) keys |= K_DIG; else [self capture:1]; }
- (void)mouseUp:(NSEvent *)e { keys &= ~(K_DIG | K_GRAB); }
- (void)rightMouseDragged:(NSEvent *)e { [self at:e]; if (above()) { look_x += e.deltaX * .0030f; look_y -= e.deltaY * .0030f; } }
- (void)otherMouseDragged:(NSEvent *)e { [self rightMouseDragged:e]; }
- (void)scrollWheel:(NSEvent *)e { if (above()) zoom_in += e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? .006f : .12f); }
- (void)magnifyWithEvent:(NSEvent *)e { if (above()) zoom_in += e.magnification * 1.6f; }
- (void)rotateWithEvent:(NSEvent *)e { if (above()) look_x += e.rotation * .011f; }
- (void)at:(NSEvent *)e { NSPoint p = [self convertPoint:e.locationInWindow fromView:nil]; NSSize z = self.bounds.size; cur_y = p.y / z.height * 2 - 1; cur_x = (p.x / z.width * 2 - 1) * z.width / z.height; }
- (void)mouseMoved:(NSEvent *)e { if (above()) [self at:e]; else if (captured) { look_x += e.deltaX * .0022f; look_y -= e.deltaY * .0022f; } }
- (void)mouseDragged:(NSEvent *)e { [self mouseMoved:e]; }
static uint32_t bit(unsigned short c) { switch (c) { case 13: case 126: return K_FWD; case 1: case 125: return K_BACK; case 0: case 123: return K_LEFT; case 2: case 124: return K_RIGHT; case 49: return K_JUMP; case 5: return K_ADMIN; case 12: return K_TURNL; case 14: return K_TURNR; case 48: return K_SWAP; } return 0; }
- (void)keyDown:(NSEvent *)e { if (e.keyCode == 53) { [self capture:0]; return; } keys |= bit(e.keyCode); }
- (void)keyUp:(NSEvent *)e { keys &= ~bit(e.keyCode); }
- (void)flagsChanged:(NSEvent *)e { keys &= ~(K_RUN | K_DOWN); if (e.modifierFlags & NSEventModifierFlagShift) keys |= K_DOWN; if (e.modifierFlags & NSEventModifierFlagControl) keys |= K_RUN; }
@end

@implementation App
- (void)applicationDidFinishLaunching:(NSNotification *)n {
    NSRect f = NSMakeRect(0, 0, 1280, 800);
    win = [[NSWindow alloc] initWithContentRect:f styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    win.title = @"Foundry"; win.delegate = self; win.releasedWhenClosed = NO; win.acceptsMouseMovedEvents = YES; win.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    layer = [CAMetalLayer layer]; layer.device = dev; layer.pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB; layer.framebufferOnly = YES; layer.maximumDrawableCount = 3;
    view = [[View alloc] initWithFrame:f]; view.wantsLayer = YES; win.contentView = view; [view setFrameSize:f.size];
    hud = [NSTextField labelWithString:@""]; hud.font = [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightMedium]; hud.textColor = NSColor.whiteColor; hud.maximumNumberOfLines = 4; hud.frame = NSMakeRect(12, 728, 620, 62); hud.autoresizingMask = NSViewMinYMargin; hud.wantsLayer = YES;
    NSShadow *sh = [NSShadow new]; sh.shadowColor = [NSColor colorWithWhite:0 alpha:.8]; sh.shadowBlurRadius = 2; hud.shadow = sh; [view addSubview:hud];
    cross = [NSTextField labelWithString:@"+"]; cross.font = [NSFont systemFontOfSize:20 weight:NSFontWeightLight]; cross.textColor = [NSColor colorWithWhite:1 alpha:.9]; cross.alignment = NSTextAlignmentCenter; cross.frame = NSMakeRect(620, 387, 40, 28); cross.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin; cross.wantsLayer = YES; cross.shadow = sh; [view addSubview:cross];
    bag = [NSTextField labelWithString:@""]; bag.font = [NSFont systemFontOfSize:16 weight:NSFontWeightSemibold]; bag.textColor = NSColor.whiteColor; bag.alignment = NSTextAlignmentCenter; bag.maximumNumberOfLines = 2; bag.frame = NSMakeRect(240, 22, 800, 46); bag.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMaxYMargin; bag.wantsLayer = YES; bag.shadow = sh; [view addSubview:bag];
    [win center]; [win makeKeyAndOrderFront:nil]; [win makeFirstResponder:view]; [NSApp activateIgnoringOtherApps:YES];
    CADisplayLink *dl = [view displayLinkWithTarget:self selector:@selector(frame:)]; dl.preferredFrameRateRange = CAFrameRateRangeMake(60, 60, 60); [dl addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    last_t = stat_t = bench_t0 = now();
    [NSTimer scheduledTimerWithTimeInterval:.5 repeats:YES block:^(NSTimer *x) { // works even when the window is covered
        hot_reload(); if (run_for > 0 && now() - bench_t0 > run_for) [self finish]; }];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return YES; }
- (void)windowDidResignKey:(NSNotification *)n { [view capture:0]; keys = 0; }
- (void)applicationWillTerminate:(NSNotification *)n { if (rec) fclose(rec); save_game(); }
- (void)frame:(CADisplayLink *)dl {
    double t = now(), dt = t - last_t; last_t = t;
    if (!(win.occlusionState & NSWindowOcclusionStateVisible)) { stat_t = t; frames = late = 0; worst = cpu_sum = 0; return; } // hidden: do nothing at all
    acc += fmin(dt, .1);
    if (run_for > 0) keys = ((int)((t - bench_t0) / 6) & 1) ? K_FWD | K_RUN : K_FWD, look_x += .004f, zoom_in = .02f * sinf((t - bench_t0) * 1.5f), cur_x = cur_y = 0; // hands-free tour
    int was = above();
    while (acc >= 1.0 / TICK_HZ) { Input in = {keys, look_x, look_y, zoom_in, cur_x, cur_y}; look_x = look_y = zoom_in = 0; game->tick(st, &in); if (rec) fwrite(&in, sizeof in, 1, rec); acc -= 1.0 / TICK_HZ; }
    if (above() != was) { [view capture:was]; look_x = look_y = zoom_in = 0; } cross.hidden = above();
    dispatch_semaphore_wait(inflight, DISPATCH_TIME_FOREVER); sync_world();
    static uint64_t shown = ~0ull; const uint32_t *b = st->world.bag; static const char *NOTES[] = {"", "Too close to the water to dig here", "Something is in the way", "Too deep for a pickaxe", "This island can't take any more holes", "That's water. Point at land to drop in"};
    uint32_t nt = (uint32_t)st->player.tick - st->note_at < 150 ? st->note : 0; uint64_t sig = (b[0] + b[1] + b[2] + b[3] + b[4]) * 16ull + nt * 2 + above(); bag.hidden = above() && nt != NOTE_SEA;
    if (sig != shown) { shown = sig; bag.stringValue = above() ? @(NOTES[nt]) : [NSString stringWithFormat:@"%s\nIron %u    Copper %u    Coal %u    Stone %u    Earth %u", NOTES[nt], b[IRON], b[COPPER], b[COAL], b[STONE], b[EARTH]]; }
    @autoreleasepool {
        id<CAMetalDrawable> d = [layer nextDrawable];
        if (!d) { dispatch_semaphore_signal(inflight); return; }
        double c0 = now(); id<MTLCommandBuffer> cb = render(d.texture, acc * TICK_HZ, fmod(t, 3600), d);
        [cb addCompletedHandler:^(id<MTLCommandBuffer> b) { gpu_ms = gpu_ms * .9 + (b.GPUEndTime - b.GPUStartTime) * 1e2; dispatch_semaphore_signal(inflight); }]; [cb commit]; cpu_sum += now() - c0;
    }
    frames++; worst = fmax(worst, dt); late += dt > .025; if (samples && nsamples < 1 << 20) samples[nsamples++] = dt * 1e3;
    if (t - stat_t >= .5) {
        if (t - saved_t > 20) save_game();
        if (rec) fflush(rec); // so a crash can still be replayed
        static const char *th[] = {"cool", "warm", "HOT", "CRITICAL"};
        hud.stringValue = [NSString stringWithFormat:@"%.0f fps   worst frame %.1f ms   GPU %.1f ms   CPU %.2f ms   %.0fk triangles   Mac: %s\n%s\n%s", frames / (t - stat_t), worst * 1e3, (double)gpu_ms, cpu_sum / frames * 1e3, tris / 1e3, th[NSProcessInfo.processInfo.thermalState & 3], status, above() ? "Drag or WASD move, scroll or pinch zoom, right-drag or Q/E turn, Shift faster, Tab: drop in where you point" : captured ? st->player.admin ? "ADMIN: double-tap space to fly, space up, shift down, G to leave" : "Hold click to dig, WASD walk, double-tap W or ctrl sprint, shift sneak, space jump, G admin mode, Tab: back up" : "click to look around"];
        stat_t = t; frames = late = 0; worst = cpu_sum = 0;
    }
}
- (void)finish {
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
enum { BY_HARBOUR, BY_PORT, BY_MINE, BY_FRONT, BY_AVENUE, BY_MIDDLE, BY_BEACH, BY_TOP };
static const struct { const char *name; int foot, by; float in, side, yaw, tilt, dist; } SHOTS[] = {
    {"above", 0, BY_HARBOUR, 0, 0, 0, 0, 0}, {"town", 0, BY_HARBOUR, 130, 0, -.5f, .62f, 150}, {"bay", 0, BY_HARBOUR, 40, 0, .5f, .20f, 420}, {"port", 0, BY_PORT, 10, 0, -.6f, .42f, 190}, {"quay", 1, BY_PORT, 4.5f, -60, 1.35f, .06f, 0}, {"mine", 0, BY_MINE, 18, 0, .5f, .48f, 120},
    {"street", 1, BY_FRONT, 0, 5.8f, -.05f, .06f, 0}, {"avenue", 1, BY_AVENUE, 6, 1.6f, 0, .08f, 0}, {"beach", 1, BY_BEACH, 0, 0, 1.75f, .03f, 0}, {"pier", 1, BY_HARBOUR, -2, 0, 2.6f, .04f, 0}, {"walk", 1, BY_MINE, -120, 40, 2.6f, .02f, 0},
    {"cliff", 0, BY_MINE, 30, 0, 0, .12f, 110}, {"hill", 1, BY_TOP, 0, 0, 3.1416f, -.16f, 0}, {"wide", 0, BY_HARBOUR, 260, 0, -.6f, .50f, 900}, {"whole", 0, BY_MIDDLE, 0, 0, .2f, .9f, 2000}};
static void by(int what, float *x, float *z, float *fx, float *fz) { // the place, and which way is forward
    const Site *q = &st->site; const Town *t = &st->town; const Yard *y = what == BY_PORT ? &t->port : &t->mine; *x = q->harbour[0]; *z = q->harbour[1]; *fx = q->inland[0]; *fz = q->inland[1];
    #define UP(x, z) st->h[(int)(((z) + WORLD / 2) / CELL)][(int)(((x) + WORLD / 2) / CELL)]
    if (what == BY_BEACH && t->nway) { const Way *a = &t->way[0]; int e = a->n / 2; float most = 0; for (int i = 4; i < a->n - 4; i++) { float d = hypotf(a->x[i] - t->port.x, a->z[i] - t->port.z); if (d < 190 && d > most) { most = d; e = i; } } *x = a->x[e]; *z = a->z[e]; for (int k = 0; k < 60 && UP(*x, *z) > 1.3f; k++) { *x -= *fx; *z -= *fz; } return; }
    if (what == BY_TOP) { float a = q->harbour[0] - t->top.x, b = q->harbour[1] - t->top.z, l = hypotf(a, b) + 1e-6f, y0 = UP(t->top.x, t->top.z); *x = t->top.x; *z = t->top.z; *fx = -a / l; *fz = -b / l; for (int k = 0; k < 160 && UP(*x - *fx * 3, *z - *fz * 3) > y0 - 7; k++) { float gap = 99; for (int i = 0; i < st->nblocks && k > 24; i++) gap = fminf(gap, hypotf(*x - st->blocks[i].x, *z - st->blocks[i].z) - fmaxf(st->blocks[i].hw, st->blocks[i].hd)); if (gap < 14 && k > 24) break; *x -= *fx; *z -= *fz; } return; } // the edge of the hill, facing the town
    if (what == BY_MIDDLE) *x = *z = 0; else if ((what == BY_PORT || what == BY_MINE) && y->half > 0) { *x = y->x; *z = y->z; *fx = -y->ox; *fz = -y->oz; }
    else if (what == BY_FRONT || what == BY_AVENUE) for (int k = 0; k < t->nway; k++) { const Way *a = &t->way[k]; if (what == BY_FRONT ? k == 0 : a->hw > 5) { int e = what == BY_FRONT ? a->n * 3 / 5 : 1; if (e > a->n - 2) return; float u = a->x[e + 1] - a->x[e], v = a->z[e + 1] - a->z[e], l = hypotf(u, v) + 1e-6f; *x = a->x[e]; *z = a->z[e]; *fx = u / l; *fz = v / l; return; } }
}
static double shoot(id<MTLTexture> t, int n, double *worst_g) { // average GPU time of n frames
    double g = 0; *worst_g = 0; for (int k = 0; k < n + 8; k++) { @autoreleasepool { sync_world(); id<MTLCommandBuffer> cb = render(t, 1, 12 + k / 60.f, nil); [cb commit]; [cb waitUntilCompleted]; if (cb.error) { fprintf(stderr, "GPU: %s\n", cb.error.localizedDescription.UTF8String); exit(1); }
        double ms = (cb.GPUEndTime - cb.GPUStartTime) * 1e3; if (k >= 8) { g += ms / n; *worst_g = fmax(*worst_g, ms); } usleep(6000); } }
    return g;
}
static void shots(NSString *dir, const char *only, id<MTLTexture> t, const char *prefix) {
    for (unsigned i = 0; i < sizeof SHOTS / sizeof *SHOTS; i++) { if (*only && !strstr(only, SHOTS[i].name)) continue;
        float x, z, fx, fz; by(SHOTS[i].by, &x, &z, &fx, &fz); x += fx * SHOTS[i].in - fz * SHOTS[i].side; z += fz * SHOTS[i].in + fx * SHOTS[i].side; const float yaw = atan2f(fx, -fz) + SHOTS[i].yaw;
        if (!i) { st->world.cam = (Cam){0}; Input none = {0}; game->tick(st, &none); } // what you see when a new game opens
        else if (SHOTS[i].foot) game->place(st, x, z, yaw, SHOTS[i].tilt);
        else { Cam *c = &st->world.cam; c->mode = CAM_ABOVE; c->goal = (Pose){.at = {x, 0, z}, .yaw = yaw, .tilt = SHOTS[i].tilt, .dist = SHOTS[i].dist}; c->now = c->prev = c->goal; Input none = {0}; for (int k = 0; k < 240; k++) game->tick(st, &none); }
        double w, g = shoot(t, 20, &w); save_png(t, [dir stringByAppendingFormat:@"/%s%s.png", prefix, SHOTS[i].name]); printf("%s%-8s GPU %.2f ms (worst %.2f), %uk triangles\n", prefix, SHOTS[i].name, g, w, tris / 1000); }
}

int main(int argc, char **argv) { @autoreleasepool {
    char exe[4096]; if (realpath(argv[0], exe)) { *strrchr(exe, '/') = 0; chdir(exe); chdir(".."); } // run from anywhere
    const char *mode = argc > 1 ? argv[1] : "", *arg = argc > 2 ? argv[2] : ""; setvbuf(stdout, NULL, _IOLBF, 0);
    dev = MTLCreateSystemDefaultDevice(); queue = [dev newCommandQueue]; inflight = dispatch_semaphore_create(2);
    verts = [dev newBufferWithLength:(NSUInteger)VCAP * sizeof(Vtx) options:MTLResourceStorageModeShared]; ixs = [dev newBufferWithLength:(NSUInteger)ICAP * 4 options:MTLResourceStorageModeShared]; mesh.v = verts.contents; mesh.ix = ixs.contents;
    statebuf = [dev newBufferWithLength:st_cap options:MTLResourceStorageModeShared]; st = statebuf.contents; // the graphics chip reads the land and the copies straight from the game's memory
    for (int i = 0; i < 3; i++) lists[i] = [dev newBufferWithLength:(NSUInteger)LIST * 4 options:MTLResourceStorageModeShared];
    { // The land's triangles at each level of detail, with a flap around the edge that hides cracks between levels.
        static uint16_t ix[60000]; uint32_t n = 0;
        for (int l = 0; l < NLOD; l++) { const int k = 1 << l; land_lod[l].first = n; 
            #define N(i, j) (uint16_t)((i) + (j) * 64)
            for (int j = 0; j < PATCH; j += k) for (int i = 0; i < PATCH; i += k) { uint16_t A = N(i, j), B = N(i + k, j), C = N(i, j + k), D = N(i + k, j + k), odd[6] = {A, D, B, A, C, D}, even[6] = {A, C, B, B, C, D}; memcpy(ix + n, (i / k + j / k) & 1 ? odd : even, 12); n += 6; }
            for (int s = 0; s < 4; s++) for (int i = 0; i < PATCH; i += k) { uint16_t a = s == 0 ? N(i, 0) : s == 1 ? N(PATCH, i) : s == 2 ? N(i + k, PATCH) : N(0, i + k), b = s == 0 ? N(i + k, 0) : s == 1 ? N(PATCH, i + k) : s == 2 ? N(i, PATCH) : N(0, i), q[6] = {a, b, a | SKIRT, b, b | SKIRT, a | SKIRT}; memcpy(ix + n, q, 12); n += 6; }
            land_lod[l].count = n - land_lod[l].first; }
        landix = [dev newBufferWithBytes:ix length:n * 2 options:MTLResourceStorageModeShared]; }
    MTLDepthStencilDescriptor *dd = [MTLDepthStencilDescriptor new]; dd.depthCompareFunction = MTLCompareFunctionGreater; dd.depthWriteEnabled = YES; ds_on = [dev newDepthStencilStateWithDescriptor:dd];
    dd.depthWriteEnabled = NO; dd.depthCompareFunction = MTLCompareFunctionGreaterEqual; ds_sky = [dev newDepthStencilStateWithDescriptor:dd]; dd.depthWriteEnabled = YES; dd.depthCompareFunction = MTLCompareFunctionLess; ds_shadow = [dev newDepthStencilStateWithDescriptor:dd];
    sm_near = target(MTLPixelFormatDepth16Unorm, 2048, 2048, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); sm_far = target(MTLPixelFormatDepth16Unorm, 4096, 4096, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
    if (!load_shaders() || !load_game()) return 1;
    t_src = newest_src();
    if (!strcmp(mode, "--shots")) { // pictures without opening a window: --shots folder kind seed names
        NSString *dir = @(*arg ? arg : "build/shots"); [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil]; const char *kind = argc > 3 ? argv[3] : "0", *seed = argc > 4 ? argv[4] : "1", *only = argc > 5 ? argv[5] : "";
        id<MTLTexture> t = target(MTLPixelFormatBGRA8Unorm_sRGB, 2560, 1600, 1, MTLStorageModeShared, MTLTextureUsageRenderTarget);
        for (uint32_t k = 0; k < LANDS; k++) if (!strcmp(kind, "all") || atoi(kind) == (int)k) { char pre[16] = ""; if (!strcmp(kind, "all")) snprintf(pre, sizeof pre, "%u-", k); new_world(k, (uint32_t)atoi(seed)); shots(dir, only, t, pre); }
        return 0;
    }
    if (!strcmp(mode, "--savetest")) { // in its own folder, so it can never touch your real save
        mkdir("build/savetest", 0755); if (chdir("build/savetest")) return 1; saving = 1; new_world(LAND_RED, 7); char path[96], aside[128]; save_path(path, "sav"); snprintf(aside, sizeof aside, "%s.unreadable", path); remove(path); remove(aside);
        const float *q = st->site.harbour, *in2 = st->site.inland; game->place(st, q[0] + in2[0] * 90, q[1] + in2[1] * 90, .05f, -.9f); Input in = {K_DIG, 0, 0}; for (int k = 0; k < 10 * TICK_HZ; k++) game->tick(st, &in);
        size_t full = SAVED + st->world.nbricks * sizeof st->world.dig[0]; void *want = malloc(full); memcpy(want, st, full); uint32_t n = st->world.nbricks; save_game();
        new_world(LAND_CHAIN, 3); int loaded = load_save(path), same = loaded && !memcmp(want, st, full);
        truncate(path, 5000); new_world(LAND_CHAIN, 3); int refused = !load_save(path), kept = st->world.kind == LAND_CHAIN && st->world.nbricks == 0 && access(aside, F_OK) == 0;
        printf("save test: dug %u bricks, loads back exactly %d, damaged save set aside %d\n", n, same, refused && kept); return !(n && same && refused && kept);
    }
    if (!strcmp(mode, "--replay")) { // re-run a recording exactly
        FILE *f = fopen(*arg ? arg : "build/last.rec", "rb"); Input in; if (!f || !get_state(f, REC_MAGIC)) { fprintf(stderr, "no usable recording\n"); return 1; }
        int n = 0; while (fread(&in, sizeof in, 1, f) == 1) { game->tick(st, &in); n++; } const uint64_t *u = st->world.dug; printf("replayed %d ticks, ended at %.4f %.4f %.4f, looking at %.4f %.4f from %.4f, dug %llu\n", n, st->player.pos[0], st->player.pos[1], st->player.pos[2], st->world.cam.now.at[0], st->world.cam.now.at[2], st->world.cam.now.dist, u[0] + u[1] + u[2] + u[3] + u[4]); return 0;
    }
    saving = !*mode; static const char *const SAV[] = {".sav", 0}; char last[512] = ""; newest("saves", SAV, last, sizeof last); // the world you played last
    if (!strcmp(mode, "--world")) { saving = 1; new_world((uint32_t)atoi(arg), argc > 3 ? (uint32_t)atoi(argv[3]) : 1); }
    else if (saving && *last && load_save(last)) upload(); else new_world(LAND_RED, 1);
    if (!strcmp(mode, "--bench")) { run_for = *arg ? atof(arg) : 30; samples = malloc(4 << 20); }
    else { rename("build/last.rec", "build/previous.rec"); if ((rec = fopen("build/last.rec", "wb"))) put_state(rec, REC_MAGIC); }
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    NSApplication *a = NSApplication.sharedApplication; a.activationPolicy = NSApplicationActivationPolicyRegular; app = [App new]; a.delegate = app;
    NSMenu *bar = [NSMenu new], *sub = [NSMenu new]; NSMenuItem *it = [NSMenuItem new]; [bar addItem:it]; it.submenu = sub; [sub addItemWithTitle:@"Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"]; [sub addItemWithTitle:@"Quit Foundry" action:@selector(terminate:) keyEquivalent:@"q"]; a.mainMenu = bar;
    [a run];
} return 0; }

// Window, Metal, input, hot reload, recording and picture mode. The game itself is in game.dylib.
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <simd/simd.h>
#include <sys/stat.h>
#include <time.h>
#include <pthread/qos.h>
#include "game.h"

#define SCALE 1.5 // pixels per point; the screen has 2. Lower is cooler.
#define NEAR_R 58.0f
#define FAR_R 430.0f
typedef struct { simd_float4x4 vp, shadow[2], inv; simd_float4 eye, sun, fog; simd_float4x4 hand; } Frame;
typedef struct { uint32_t magic, version; uint64_t size; } FileHeader; // then the player and everything dug
#define REC_MAGIC 0x34524446u
#define SAVE_MAGIC 0x31534446u

static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) * 1e-9; }
static struct timespec mtime(const char *p) { struct stat s; return stat(p, &s) ? (struct timespec){0} : s.st_mtimespec; }
static int newer(struct timespec a, struct timespec b) { return a.tv_sec != b.tv_sec ? a.tv_sec > b.tv_sec : a.tv_nsec > b.tv_nsec; }

@interface View : NSView @end
@interface App : NSObject <NSApplicationDelegate, NSWindowDelegate> @end

static App *app; static View *view; static NSWindow *win; static NSTextField *hud; static CAMetalLayer *layer;
static id<MTLDevice> dev; static id<MTLCommandQueue> queue; static id<MTLBuffer> verts;
static id<MTLRenderPipelineState> p_scene, p_water, p_sky, p_shadow; static id<MTLDepthStencilState> ds_on, ds_sky, ds_shadow;
static id<MTLTexture> msaa, depth, sm_near, sm_far; static dispatch_semaphore_t inflight;
static void *lib; static const GameApi *game; static State *st; static size_t st_cap = sizeof(State); static Mesh mesh;
static struct timespec t_dylib, t_shader, t_src; static _Atomic int building;
static uint32_t keys; static float look_x, look_y, zoom_in, cur_x, cur_y; static View3 eye3; static int captured; static FILE *rec; static char status[160];
static simd_float3 near_c = {1e9f, 0, 0}; static int far_ready; static uint32_t tris; static int far_old, saving; static NSTextField *bag, *cross; static double saved_t;
static double acc, last_t, stat_t, worst, cpu_sum; static int frames, late; static _Atomic(double) gpu_ms; static double run_for, bench_t0; static int look = 2;
static const char *LOOKS[] = {"", "1 Calm", "2 Canyon", "3 Painted", "4 Map"};
static float *samples; static int nsamples;

static int load_shaders(void) {
    NSError *err = nil;
    NSString *src = [NSString stringWithContentsOfFile:@"shaders/scene.metal" encoding:NSUTF8StringEncoding error:&err];
    if (!src) return 0;
    t_shader = mtime("shaders/scene.metal");
    id<MTLLibrary> l = [dev newLibraryWithSource:src options:nil error:&err];
    if (!l) { fprintf(stderr, "shader: %s\n", err.localizedDescription.UTF8String); return 0; }
    id<MTLRenderPipelineState> out[4]; NSArray *n = @[@"scene", @"water", @"sky", @"shadow"];
    for (int i = 0; i < 4; i++) {
        MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
        d.vertexFunction = [l newFunctionWithName:[n[i] stringByAppendingString:@"_v"]];
        if (i < 3) { d.fragmentFunction = [l newFunctionWithName:[n[i] stringByAppendingString:@"_f"]]; d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB; d.rasterSampleCount = 4; }
        d.depthAttachmentPixelFormat = i < 3 ? MTLPixelFormatDepth32Float : MTLPixelFormatDepth16Unorm;
        if (!(out[i] = [dev newRenderPipelineStateWithDescriptor:d error:&err])) { fprintf(stderr, "pipeline: %s\n", err.localizedDescription.UTF8String); return 0; }
    }
    p_scene = out[0]; p_water = out[1]; p_sky = out[2]; p_shadow = out[3]; return 1;
}

static void wait_idle(void) { id<MTLCommandBuffer> c = [queue commandBuffer]; [c commit]; [c waitUntilCompleted]; }

static int put_state(FILE *f, uint32_t magic) { FileHeader h = {magic, STATE_VERSION, SAVED}; return fwrite(&h, sizeof h, 1, f) == 1 && fwrite(st, SAVED, 1, f) == 1; }
static int get_state(FILE *f, uint32_t magic) { FileHeader h; return fread(&h, sizeof h, 1, f) == 1 && h.magic == magic && h.version == STATE_VERSION && h.size == SAVED && fread(st, SAVED, 1, f) == 1; }
static void load_save(void) {
    FILE *f = fopen("saves/island.sav", "rb"); if (!f) return;
    State *fresh = malloc(SAVED); memcpy(fresh, st, SAVED);
    if (!get_state(f, SAVE_MAGIC)) { memcpy(st, fresh, SAVED); rename("saves/island.sav", "saves/island-unreadable.sav"); printf("save is from another version: kept as island-unreadable.sav\n"); }
    free(fresh); fclose(f);
}
static void save_game(void) { // written beside the old one first, so a crash never ruins it
    if (!saving) return; mkdir("saves", 0755); FILE *f = fopen("saves/island.tmp", "wb"); if (!f) return;
    int ok = put_state(f, SAVE_MAGIC); ok &= fclose(f) == 0; if (ok) rename("saves/island.tmp", "saves/island.sav"); else snprintf(status, sizeof status, "COULD NOT SAVE"); saved_t = now();
}

static int load_game(void) {
    NSError *err = nil; static int gen; struct timespec stamp = mtime("build/game.dylib");
    NSString *copy = [NSString stringWithFormat:@"build/live-%d-%d.dylib", getpid(), gen++]; // a fresh name, or macOS keeps the old code
    [NSFileManager.defaultManager removeItemAtPath:copy error:nil];
    if (![NSFileManager.defaultManager copyItemAtPath:@"build/game.dylib" toPath:copy error:&err]) { fprintf(stderr, "game: %s\n", err.localizedDescription.UTF8String); return 0; }
    void *h = dlopen([NSURL fileURLWithPath:copy].path.UTF8String, RTLD_NOW | RTLD_LOCAL); unlink(copy.fileSystemRepresentation);
    const GameApi *(*get)(void) = h ? (const GameApi *(*)(void))dlsym(h, "game_api") : NULL;
    if (!get) { fprintf(stderr, "game: %s\n", dlerror()); if (h) dlclose(h); return 0; }
    const GameApi *g = get(); if (g->state_size != st_cap) { t_dylib = stamp; snprintf(status, sizeof status, "RESTART NEEDED: the game's memory layout changed"); printf("%s\n", status); dlclose(h); return 0; }
    double t = now(); int first = !game; wait_idle();
    g->init(st, !first); if (first && saving) load_save(); // the island is rebuilt from code; the player stays put
    if (g->build(st, &mesh)) fprintf(stderr, "game: ran out of vertices, scene is incomplete\n");
    if (lib) dlclose(lib);
    lib = h; game = g; t_dylib = stamp; far_ready = 0; near_c.x = 1e9f;
    snprintf(status, sizeof status, "%s in %.0f ms, %.2fM triangles", first ? "island built" : "reloaded", (now() - t) * 1e3, mesh.nv / 3e6);
    printf("%s\n", status); return 1;
}

static struct timespec newest_src(void) { struct timespec a = {0}; const char *f[] = {"src/game.c", "src/world.c", "src/dig.c", "src/camera.c", "src/game.h"}; for (int i = 0; i < 5; i++) { struct timespec b = mtime(f[i]); if (newer(b, a)) a = b; } return a; }
static void hot_reload(void) { // called twice a second
    if (newer(mtime("shaders/scene.metal"), t_shader)) { double t = now(); t_shader = mtime("shaders/scene.metal"); snprintf(status, sizeof status, load_shaders() ? "shaders reloaded in %.0f ms" : "SHADER ERROR, see terminal", (now() - t) * 1e3); printf("%s\n", status); }
    struct timespec s = newest_src();
    if (newer(s, t_src) && !building) { t_src = s; building = 1; double t = now();
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ int r = system("make -s -j2 build/game.dylib"); double ms = (now() - t) * 1e3;
            dispatch_async(dispatch_get_main_queue(), ^{ building = 0; printf(r ? "compile failed\n" : "compiled in %.0f ms\n", ms); if (r) snprintf(status, sizeof status, "COMPILE ERROR, see terminal"); }); }); }
    if (!building && newer(mtime("build/game.dylib"), t_dylib)) load_game();
}

static id<MTLTexture> target(MTLPixelFormat f, int w, int h, int samples_, MTLStorageMode mode, MTLTextureUsage use) {
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:NO];
    d.sampleCount = samples_; d.textureType = samples_ > 1 ? MTLTextureType2DMultisample : MTLTextureType2D; d.storageMode = mode; d.usage = use; return [dev newTextureWithDescriptor:d];
}

static simd_float4x4 light(simd_float3 sun, simd_float3 c, float r, float depth_r) {
    simd_float3 x = simd_normalize(simd_cross((simd_float3){0, 1, 0}, sun)), y = simd_cross(sun, x);
    return (simd_float4x4){{{x.x / r, y.x / r, -sun.x / (2 * depth_r), 0}, {x.y / r, y.y / r, -sun.y / (2 * depth_r), 0}, {x.z / r, y.z / r, -sun.z / (2 * depth_r), 0},
        {-simd_dot(x, c) / r, -simd_dot(y, c) / r, .5f + simd_dot(sun, c) / (2 * depth_r), 1}}};
}
static int inside(const Chunk *c, simd_float4x4 m, int persp) {
    simd_float4x4 t = simd_transpose(m); int n = persp ? 5 : 4;
    simd_float4 pl[5] = {t.columns[3] + t.columns[0], t.columns[3] - t.columns[0], t.columns[3] + t.columns[1], t.columns[3] - t.columns[1], t.columns[3]};
    for (int i = 0; i < n; i++) { simd_float4 q = pl[i]; if (q.x * (q.x > 0 ? c->hi[0] : c->lo[0]) + q.y * (q.y > 0 ? c->hi[1] : c->lo[1]) + q.z * (q.z > 0 ? c->hi[2] : c->lo[2]) + q.w < 0) return 0; }
    return 1;
}
static void draw_shadow(id<MTLCommandBuffer> cb, id<MTLTexture> t, simd_float4x4 m) {
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new]; d.depthAttachment.texture = t; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.storeAction = MTLStoreActionStore; d.depthAttachment.clearDepth = 1;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d]; [e setRenderPipelineState:p_shadow]; [e setDepthStencilState:ds_shadow]; [e setDepthClipMode:MTLDepthClipModeClamp];
    [e setVertexBuffer:verts offset:0 atIndex:0]; [e setVertexBytes:&m length:sizeof m atIndex:1];
    for (uint32_t i = 0; i + 1 < mesh.nchunk; i++) if (mesh.chunk[i].count && inside(&mesh.chunk[i], m, 0)) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:mesh.chunk[i].first vertexCount:mesh.chunk[i].count];
    for (uint32_t i = 0; i < mesh.ndug; i++) { const Chunk *c = &mesh.col[mesh.dug[i]]; if (c->count && inside(c, m, 0)) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:c->first vertexCount:c->count]; }
    [e endEncoding];
}

static int fx_slot;
static void sync_world(void) { fx_slot = (fx_slot + 1) % 3; if (game->update(st, &mesh, fx_slot)) { near_c.x = 1e9f; far_old = 1; } }
static id<MTLCommandBuffer> render(id<MTLTexture> dst, float alpha, float time, id<CAMetalDrawable> present) {
    int w = (int)dst.width, h = (int)dst.height;
    if (!msaa || (int)msaa.width != w || (int)msaa.height != h) { msaa = target(MTLPixelFormatBGRA8Unorm_sRGB, w, h, 4, MTLStorageModeMemoryless, MTLTextureUsageRenderTarget); depth = target(MTLPixelFormatDepth32Float, w, h, 4, MTLStorageModeMemoryless, MTLTextureUsageRenderTarget); }
    const Player *p = &st->player; game->view(st, alpha, look_x, look_y, &eye3); simd_float3 eye = {eye3.eye[0], eye3.eye[1], eye3.eye[2]};
    float yaw = eye3.yaw, pitch = eye3.pitch, cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    simd_float3 r = {cy, 0, sy}, fwd = {sy * cp, sp, -cy * cp}, u = simd_cross(r, fwd);
    static float fov; if (!fov || eye3.foot < 1) fov = eye3.fov; fov += (eye3.fov - fov) * .12f; // view widens a little at speed
    float f = 1 / tanf(.5f * fov), a = (float)w / h, zn = .12f;
    simd_float4x4 V = {{{r.x, u.x, -fwd.x, 0}, {r.y, u.y, -fwd.y, 0}, {r.z, u.z, -fwd.z, 0}, {-simd_dot(r, eye), -simd_dot(u, eye), simd_dot(fwd, eye), 1}}};
    simd_float4x4 P = {{{f / a, 0, 0, 0}, {0, f, 0, 0}, {0, 0, 0, -1}, {0, 0, zn, 0}}}; // reversed depth, no far limit
    static Frame F; simd_float3 sun = simd_normalize((simd_float3){.62f, .66f, .42f});
    F.vp = simd_mul(P, V); F.inv = simd_inverse(F.vp); F.eye = simd_make_float4(eye, time); F.sun = simd_make_float4(sun, look); F.fog.w = .00040f - .00030f * fminf(eye.y / 350, 1); // thinner air when you look down
    id<MTLCommandBuffer> cb = [queue commandBuffer];
    // Shadows are only redrawn when you walk far enough or dig. Digging is always close, so the far one can wait.
    // On foot the sharp shadows sit around you; from above, around what you look at, wider as you climb.
    static float near_r = NEAR_R; float dist = eye3.dist * (1 - eye3.foot), want = dist < 45 ? NEAR_R : dist < 95 ? 100 : dist < 200 ? 190 : 330;
    simd_float3 mid = eye + ((simd_float3){eye3.at[0], eye3.at[1], eye3.at[2]} - eye) * (1 - eye3.foot); if (want != near_r) { near_r = want; near_c.x = 1e9f; }
    int moved = simd_distance(near_c, mid) > near_r * .12f;
    if (moved && far_old) far_ready = far_old = 0;
    if (!far_ready) { F.shadow[1] = light(sun, (simd_float3){0, 0, 0}, FAR_R, 600); draw_shadow(cb, sm_far, F.shadow[1]); far_ready = 1; }
    if (moved) { near_c = mid; F.fog.x = near_r / NEAR_R; F.shadow[0] = light(sun, mid, near_r, 200 + near_r); draw_shadow(cb, sm_near, F.shadow[0]); }
    float sw = p->swing ? (p->swing + alpha) : 0, q = sw < SWING_HIT ? sw / SWING_HIT : 1 - (sw - SWING_HIT) / (SWING_LEN - SWING_HIT); q = fmaxf(q, 0);
    float tilt = .18f + (sw && sw < SWING_HIT ? .75f * sinf(q * 3.1416f) * (1 - q) : 0) - 1.15f * q * q, ct = cosf(tilt), stt = sinf(tilt), cz = cosf(.22f), sz = sinf(.22f);
    simd_float3 hx = r * cz + u * sz, hy0 = u * cz - r * sz, hy = hy0 * ct - fwd * stt, hz = -fwd * ct - hy0 * stt, ho = eye + r * .46f + u * (-.44f - .02f * q) + fwd * (.72f + .10f * q);
    F.hand = (simd_float4x4){{simd_make_float4(hx, 0), simd_make_float4(hy, 0), simd_make_float4(hz, 0), simd_make_float4(ho, 1)}};
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new];
    d.colorAttachments[0].texture = msaa; d.colorAttachments[0].resolveTexture = dst; d.colorAttachments[0].loadAction = MTLLoadActionDontCare; d.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
    d.depthAttachment.texture = depth; d.depthAttachment.loadAction = MTLLoadActionClear; d.depthAttachment.clearDepth = 0; d.depthAttachment.storeAction = MTLStoreActionDontCare;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:d];
    [e setVertexBuffer:verts offset:0 atIndex:0]; [e setVertexBytes:&F length:sizeof F atIndex:1]; [e setFragmentBytes:&F length:sizeof F atIndex:1]; [e setFragmentTexture:sm_near atIndex:0]; [e setFragmentTexture:sm_far atIndex:1];
    [e setDepthStencilState:ds_on]; [e setRenderPipelineState:p_scene]; tris = 0;
    for (uint32_t i = 0; i < mesh.nchunk; i++) { const Chunk *c = &mesh.chunk[i]; int last = i + 1 == mesh.nchunk;
        if (!last && !inside(c, F.vp, 1)) continue;
        float dx = fmaxf(fmaxf(c->lo[0] - eye.x, eye.x - c->hi[0]), 0), dz = fmaxf(fmaxf(c->lo[2] - eye.z, eye.z - c->hi[2]), 0);
        uint32_t n = c->count + (!last && dx * dx + dz * dz < 85 * 85 ? c->dcount : 0); // grass directly follows its chunk
        if (n) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:c->first vertexCount:n]; tris += n / 3; }
    for (uint32_t i = 0; i < mesh.ndug; i++) { const Chunk *c = &mesh.col[mesh.dug[i]]; if (c->count && inside(c, F.vp, 1)) { [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:c->first vertexCount:c->count]; tris += c->count / 3; } }
    if (mesh.fx_count) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:fx_first(fx_slot) vertexCount:mesh.fx_count];
    if (!p->fly && eye3.foot > .98f) [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:mesh.hand_first vertexCount:mesh.hand_count];
    [e setRenderPipelineState:p_water]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:mesh.water_first vertexCount:mesh.water_count]; tris += mesh.water_count / 3;
    [e setRenderPipelineState:p_sky]; [e setDepthStencilState:ds_sky]; [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e endEncoding]; if (present) [cb presentDrawable:present]; return cb;
}

static int cmpf(const void *a, const void *b) { float x = *(float *)a, y = *(float *)b; return (x > y) - (x < y); }

static int above(void) { return st->world.cam.mode == CAM_ABOVE; }

@implementation View
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (CALayer *)makeBackingLayer { return layer; }
- (void)setFrameSize:(NSSize)s { [super setFrameSize:s]; layer.drawableSize = CGSizeMake(fmax(16, s.width * SCALE), fmax(16, s.height * SCALE)); }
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
- (void)keyDown:(NSEvent *)e { if (e.keyCode == 53) { [self capture:0]; return; } if (e.keyCode >= 18 && e.keyCode <= 21) look = e.keyCode - 17; keys |= bit(e.keyCode); }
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
        hud.stringValue = [NSString stringWithFormat:@"%.0f fps   worst frame %.1f ms   GPU %.1f ms   CPU %.2f ms   %.0fk triangles   Mac: %s\nland look: %s (press 1-4)   %s\n%s", frames / (t - stat_t), worst * 1e3, (double)gpu_ms, cpu_sum / frames * 1e3, tris / 1e3, th[NSProcessInfo.processInfo.thermalState & 3], LOOKS[look], status, above() ? "Drag or WASD move, scroll or pinch zoom, right-drag or Q/E turn, Shift faster, Tab: drop in where you point" : captured ? st->player.admin ? "ADMIN: double-tap space to fly, space up, shift down, G to leave" : "Hold click to dig, WASD walk, double-tap W or ctrl sprint, shift sneak, space jump, G admin mode, Tab: back up" : "click to look around"];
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
static const struct { const char *name; float x, z, yaw, pitch; } VIEWS[] = {
    {"start", 14, 125, .02f, -.15f}, {"village", 70, -8, 1.35f, .03f}, {"pier", -4, -5, 1.5f, .05f}, {"mine", 112, -60, 2.35f - 1.57f, .02f}, {"beach", 40, 22, -1.15f, -.02f}, {"track", 66, 84, .3f, -.05f}};

int main(int argc, char **argv) { @autoreleasepool {
    char exe[4096]; if (realpath(argv[0], exe)) { *strrchr(exe, '/') = 0; chdir(exe); chdir(".."); } // run from anywhere
    const char *mode = argc > 1 ? argv[1] : "", *arg = argc > 2 ? argv[2] : ""; setvbuf(stdout, NULL, _IOLBF, 0);
    dev = MTLCreateSystemDefaultDevice(); queue = [dev newCommandQueue]; inflight = dispatch_semaphore_create(2);
    verts = [dev newBufferWithLength:(NSUInteger)VCAP * sizeof(Vtx) options:MTLResourceStorageModeShared]; mesh.v = verts.contents; mesh.cap = VCAP; st = calloc(1, st_cap);
    MTLDepthStencilDescriptor *dd = [MTLDepthStencilDescriptor new]; dd.depthCompareFunction = MTLCompareFunctionGreater; dd.depthWriteEnabled = YES; ds_on = [dev newDepthStencilStateWithDescriptor:dd];
    dd.depthWriteEnabled = NO; dd.depthCompareFunction = MTLCompareFunctionGreaterEqual; ds_sky = [dev newDepthStencilStateWithDescriptor:dd]; dd.depthWriteEnabled = YES; dd.depthCompareFunction = MTLCompareFunctionLess; ds_shadow = [dev newDepthStencilStateWithDescriptor:dd];
    sm_near = target(MTLPixelFormatDepth16Unorm, 2048, 2048, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead); sm_far = target(MTLPixelFormatDepth16Unorm, 4096, 4096, 1, MTLStorageModePrivate, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
    saving = !*mode || !strcmp(mode, "--new"); if (!strcmp(mode, "--new")) rename("saves/island.sav", "saves/island-previous.sav");
    if (!load_shaders() || !load_game()) return 1;
    t_src = newest_src();
    if (getenv("LOOK")) look = atoi(getenv("LOOK")) < 1 || atoi(getenv("LOOK")) > 4 ? 1 : atoi(getenv("LOOK"));
    if (!strcmp(mode, "--shots")) { // pictures without opening a window
        NSString *dir = @(*arg ? arg : "build/shots"); [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
        id<MTLTexture> t = target(MTLPixelFormatBGRA8Unorm_sRGB, 1920, 1200, 1, MTLStorageModeShared, MTLTextureUsageRenderTarget);
        for (unsigned i = 0; i < sizeof VIEWS / sizeof *VIEWS; i++) { game->place(st, VIEWS[i].x, VIEWS[i].z, VIEWS[i].yaw, VIEWS[i].pitch); double g = 0, worst_g = 0;
            for (int k = 0; k < 40; k++) { id<MTLCommandBuffer> cb = render(t, 1, 12 + k / 60.f, nil); [cb commit]; [cb waitUntilCompleted]; if (cb.error) { fprintf(stderr, "GPU: %s\n", cb.error.localizedDescription.UTF8String); return 1; } double ms = (cb.GPUEndTime - cb.GPUStartTime) * 1e3; if (k >= 10) { g += ms / 30; worst_g = fmax(worst_g, ms); } usleep(8000); }
            save_png(t, [dir stringByAppendingFormat:@"/%s.png", VIEWS[i].name]); printf("%-8s GPU %.2f ms (worst %.2f), %uk triangles\n", VIEWS[i].name, g, worst_g, tris / 1000); }
        // From above: several heights, reached with real input, zooming at the village.
        static const struct { const char *name; float x, z, yaw, tilt, dist; } A[] = {{"above", 70, 20, .55f, .72f, 330}, {"whole", 0, 0, .3f, .95f, 850}, {"town", 100, -10, .9f, .75f, 130}, {"street", 98, 2, 1.2f, .75f, 22}, {"top", 60, 0, 0, 1.5f, 420}, {"low", 60, 20, -2.4f, .25f, 260}};
        for (unsigned i = 0; i < sizeof A / sizeof *A; i++) { Cam *c = &st->world.cam; c->mode = CAM_ABOVE; c->goal = (Pose){.at = {A[i].x, 0, A[i].z}, .yaw = A[i].yaw, .tilt = A[i].tilt, .dist = A[i].dist}; c->now = c->prev = c->goal; Input none = {0}; for (int k = 0; k < 240; k++) game->tick(st, &none);
            double g = 0, worst_g = 0; for (int k = 0; k < 30; k++) { id<MTLCommandBuffer> cb = render(t, 1, 12 + k / 60.f, nil); [cb commit]; [cb waitUntilCompleted]; double ms = (cb.GPUEndTime - cb.GPUStartTime) * 1e3; if (k >= 10) { g += ms / 20; worst_g = fmax(worst_g, ms); } usleep(8000); }
            save_png(t, [dir stringByAppendingFormat:@"/a-%s.png", A[i].name]); printf("%-8s GPU %.2f ms (worst %.2f), %uk triangles\n", A[i].name, g, worst_g, tris / 1000); }
        // Dig for real, by holding the button and walking into the red cliff, then look at the result.
        static const struct { const char *name; float x, z, yaw, pitch, turn; int secs; } D[] = {{"tunnel", 172, -22, .05f, -.12f, 0, 40}, {"pit", 22, 84, .4f, -1.1f, 0, 6}};
        for (int i = 0; i < 2; i++) {
            game->place(st, D[i].x, D[i].z, D[i].yaw, D[i].pitch); Input in = {K_DIG | (i ? 0 : K_FWD), 0, 0}; double worst_u = 0; near_c.x = 1e9f;
            for (int k = 0; k < D[i].secs * TICK_HZ; k++) { in.pitch = i ? 0 : -.45f + .65f * sinf(k * .02f) - st->player.pitch; game->tick(st, &in); if (k % 2) { double u = now(); sync_world(); worst_u = fmax(worst_u, now() - u); } }
            for (int v = 0; v < 2; v++) {
                if (!v && !i) { st->player.pitch = -.12f; Input back = {K_BACK, 0, 0}; for (int k = 0; k < TICK_HZ; k++) game->tick(st, &back); printf("  inside at %.1f %.1f %.1f\n", st->player.pos[0], st->player.pos[1], st->player.pos[2]); }
                if (v) { float *q = st->player.pos; float bx = q[0], bz = q[2]; game->place(st, i ? bx - 3 : D[i].x - 2, i ? bz + 5 : -30, i ? .5f : D[i].yaw, i ? -.45f : -.05f); }
                id<MTLCommandBuffer> cb = nil; for (int k = 0; k < 12; k++) { cb = render(t, 1, 12, nil); [cb commit]; [cb waitUntilCompleted]; }
                save_png(t, [dir stringByAppendingFormat:@"/%s%d.png", D[i].name, v]); printf("%s%d GPU %.2f ms\n", D[i].name, v, (cb.GPUEndTime - cb.GPUStartTime) * 1e3); }
            const uint32_t *b = st->world.bag; if (st->note) printf("  note %u\n", st->note); printf("  at %.1f %.1f %.1f, slowest land update %.2f ms, bag: earth %u stone %u iron %u copper %u coal %u, %u vertices in %u columns\n", st->player.pos[0], st->player.pos[1], st->player.pos[2], worst_u * 1e3, b[0], b[1], b[2], b[3], b[4], mesh.used, mesh.ndug); }
        return 0;
    }
    if (!strcmp(mode, "--savetest")) { // in its own folder, so it can never touch your real save
        mkdir("build/savetest", 0755); if (chdir("build/savetest")) return 1; saving = 1; remove("saves/island.sav"); remove("saves/island-unreadable.sav");
        game->place(st, 172, -22, .05f, -.4f); Input in = {K_DIG | K_FWD, 0, 0}; for (int k = 0; k < 10 * TICK_HZ; k++) game->tick(st, &in);
        void *want = malloc(SAVED), *clean = malloc(SAVED); memcpy(want, st, SAVED); save_game();
        game->init(st, 0); memcpy(clean, st, SAVED); int differs = memcmp(want, st, SAVED) != 0; load_save(); int same = !memcmp(want, st, SAVED);
        truncate("saves/island.sav", 5000); game->init(st, 0); load_save(); int safe = !memcmp(clean, st, SAVED) && access("saves/island-unreadable.sav", F_OK) == 0;
        printf("save test: dug something %d, loads back exactly %d, damaged save set aside %d\n", differs, same, safe); return !(differs && same && safe);
    }
    if (!strcmp(mode, "--replay")) { // re-run a recording exactly
        FILE *f = fopen(*arg ? arg : "build/last.rec", "rb"); Input in; if (!f || !get_state(f, REC_MAGIC)) { fprintf(stderr, "no usable recording\n"); return 1; }
        int n = 0; while (fread(&in, sizeof in, 1, f) == 1) { game->tick(st, &in); n++; } const uint64_t *u = st->world.dug; printf("replayed %d ticks, ended at %.4f %.4f %.4f, looking at %.4f %.4f from %.4f, dug %llu\n", n, st->player.pos[0], st->player.pos[1], st->player.pos[2], st->world.cam.now.at[0], st->world.cam.now.at[2], st->world.cam.now.dist, u[0] + u[1] + u[2] + u[3] + u[4]); return 0;
    }
    if (!strcmp(mode, "--bench")) { run_for = *arg ? atof(arg) : 30; samples = malloc(4 << 20); }
    else { rename("build/last.rec", "build/previous.rec"); if ((rec = fopen("build/last.rec", "wb"))) put_state(rec, REC_MAGIC); }
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    NSApplication *a = NSApplication.sharedApplication; a.activationPolicy = NSApplicationActivationPolicyRegular; app = [App new]; a.delegate = app;
    NSMenu *bar = [NSMenu new], *sub = [NSMenu new]; NSMenuItem *it = [NSMenuItem new]; [bar addItem:it]; it.submenu = sub; [sub addItemWithTitle:@"Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"]; [sub addItemWithTitle:@"Quit Foundry" action:@selector(terminate:) keyEquivalent:@"q"]; a.mainMenu = bar;
    [a run];
} return 0; }

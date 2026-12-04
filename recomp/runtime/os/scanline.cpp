// Scanline sync: see scanline.h.
#include "scanline.h"

#include "settings.h"

#include <algorithm>
#include <cmath>

#ifdef __APPLE__
#include <CoreGraphics/CGDirectDisplay.h>
#include <CoreGraphics/CGDisplayConfiguration.h>
#include <CoreVideo/CVDisplayLink.h>
#include <dlfcn.h>
#include <mach/mach_time.h>
#include <unistd.h>

#include <atomic>
#include <mutex>
#endif

namespace hos::scanline {

#ifdef __APPLE__
namespace {

std::atomic<uint64_t> g_vblank_ns{0}, g_period_ns{0};
double g_mode_hz = 0;   // the screen mode's refresh, known before the first refresh time

double ns_per_tick() {
    static const double r = [] {
        mach_timebase_info_data_t tb;
        mach_timebase_info(&tb);
        return (double)tb.numer / tb.denom;
    }();
    return r;
}

CVReturn on_refresh(CVDisplayLinkRef, const CVTimeStamp*, const CVTimeStamp* out, CVOptionFlags, CVOptionFlags*, void*) {
    if (out->videoTimeScale > 0 && out->videoRefreshPeriod > 0) {
        const double measured = out->rateScalar > 0.5 && out->rateScalar < 2.0 ? out->rateScalar : 1.0;
        g_period_ns = (uint64_t)(1e9 * measured * (double)out->videoRefreshPeriod / out->videoTimeScale);
    }
    g_vblank_ns = (uint64_t)(out->hostTime * ns_per_tick());
    return kCVReturnSuccess;
}

// CoreVideo and CoreGraphics are loaded here so that the link line does not change.
void start() {
    static std::once_flag once;
    std::call_once(once, [] {
        void* cv = dlopen("/System/Library/Frameworks/CoreVideo.framework/CoreVideo", RTLD_NOW);
        void* cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_NOW);
        if (!cv || !cg) return;
        auto main_display = (CGDirectDisplayID(*)())dlsym(cg, "CGMainDisplayID");
        auto create = (CVReturn(*)(CGDirectDisplayID, CVDisplayLinkRef*))dlsym(cv, "CVDisplayLinkCreateWithCGDisplay");
        auto set = (CVReturn(*)(CVDisplayLinkRef, CVDisplayLinkOutputCallback, void*))dlsym(cv, "CVDisplayLinkSetOutputCallback");
        auto go = (CVReturn(*)(CVDisplayLinkRef))dlsym(cv, "CVDisplayLinkStart");
        if (!main_display || !create || !set || !go) return;
        auto mode = (CGDisplayModeRef(*)(CGDirectDisplayID))dlsym(cg, "CGDisplayCopyDisplayMode");
        auto rate = (double (*)(CGDisplayModeRef))dlsym(cg, "CGDisplayModeGetRefreshRate");
        auto release = (void (*)(CGDisplayModeRef))dlsym(cg, "CGDisplayModeRelease");
        if (mode && rate && release)
            if (CGDisplayModeRef m = mode(main_display())) g_mode_hz = rate(m), release(m);
        CVDisplayLinkRef link = nullptr;
        if (create(main_display(), &link) != kCVReturnSuccess || !link) return;
        set(link, on_refresh, nullptr);
        go(link);
    });
}

}  // namespace

bool supported() { return true; }
uint64_t period_ns() {
    start();
    return g_period_ns;
}
double refresh_hz() {
    const uint64_t p = period_ns();
    return p ? 1e9 / p : g_mode_hz;
}
bool active() {
    if (!settings().scanline_sync) return false;
    // le premier appel attend le premier balayage (0,5 s au plus) : le jeu lit la cadence de l'écran virtuel au
    // démarrage, avant que le display link n'ait répondu (il gardait alors 120 images par seconde, 2026-12-04)
    static std::once_flag premier;
    std::call_once(premier, [] {
        start();
        for (int i = 0; i < 500 && !(g_period_ns && g_vblank_ns); i++) usleep(1000);
    });
    return g_period_ns && g_vblank_ns;
}
uint64_t now_ns() { return (uint64_t)(mach_absolute_time() * ns_per_tick()); }
uint64_t next_flip_ns(uint64_t after, int position) {
    const uint64_t p = g_period_ns, v = g_vblank_ns;
    if (!p) return after;
    const uint64_t grid = v + p * (uint64_t)std::clamp(position, 0, 99) / 100;
    const int64_t d = (int64_t)(after - grid);
    int64_t n = d / (int64_t)p;
    if (n * (int64_t)p < d) n++;
    return grid + n * (int64_t)p;
}
void wait_until_ns(uint64_t t) {
    constexpr uint64_t spin = 500000;   // the last 0.5 ms are waited actively: the system timer is not precise enough
    if (t > now_ns() + spin) mach_wait_until((uint64_t)((t - spin) / ns_per_tick()));
    while (now_ns() < t) __builtin_ia32_pause();
}

#else

bool supported() { return false; }
double refresh_hz() { return 0; }
bool active() { return false; }
uint64_t period_ns() { return 0; }
uint64_t now_ns() { return 0; }
uint64_t next_flip_ns(uint64_t after, int) { return after; }
void wait_until_ns(uint64_t) {}

#endif

int divisor(int cap) {
    const double hz = refresh_hz();
    // the most frames per second that does not exceed the limit (2 % of tolerance: 143.9998 Hz is 144)
    return hz > 0 && cap > 0 ? std::max(1, (int)std::ceil(hz / std::min(cap, 120) - 0.02)) : 1;   // le jeu s'arrête à 120
}

}  // namespace hos::scanline

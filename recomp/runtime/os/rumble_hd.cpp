// Voir rumble_hd.h.
#ifdef __APPLE__
#include "rumble_hd.h"

#include "hos.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <mach-o/dyld.h>

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <vector>

// renhdrum_recomp_bridge.h includes renhdrum.h, which is C
#include "../third_party/renhdrum/renhdrum_recomp_bridge.h"

// What the bridge asks of its host
extern "C" void hos_log(const char* fmt, ...) {
    char line[400];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    HLOG("input", "%s", line);
}
extern "C" int64_t hos_now_ns(void) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
extern "C" int hos_sdl_init(uint32_t subsystems) { return SDL_InitSubSystem(subsystems) ? 1 : 0; }

namespace rumble_hd {
namespace {
std::atomic<int> g_mode{ALL};
// Open gamepads, and whether the bridge was given each. Touched only by the input thread (input.cpp).
struct Known { void* pad; bool given; };
std::vector<Known> g_known;

// True HD actuators, the only pads taken in AUTO: DualSense and Edge, Switch Pro and Switch 2 Pro, Steam Controller.
// On two- and four-motor pads the bridge drives the motors much lower than input.cpp does (5 to 12 % against 28 to
// 100 % on a Corneria recording, 2026-12-14); tried by hand on a two-motor pad it felt good, so ALL is the default.
bool has_hd_motors(void* gamepad) {
    auto* g = static_cast<SDL_Gamepad*>(gamepad);
    const uint16_t vid = SDL_GetGamepadVendor(g), pid = SDL_GetGamepadProduct(g);
    return (vid == 0x054C && (pid == 0x0CE6 || pid == 0x0DF2)) || (vid == 0x057E && (pid == 0x2009 || pid == 0x2069)) ||
           vid == 0x28DE;
}
void give(Known& k) {
    const bool wanted = g_mode == ALL || (g_mode == AUTO && has_hd_motors(k.pad));
    if (wanted == k.given) return;
    k.given = wanted;
    if (wanted) {
        rh_set_enabled(1);
        rh_attach(k.pad);
    } else {
        rh_detach(k.pad);
    }
}
}

bool available() {
    static const bool found = [] {
        char path[4096];
        uint32_t size = sizeof path;
        if (_NSGetExecutablePath(path, &size) != 0) return false;
        std::string dir = path;
        dir.erase(dir.find_last_of('/'));
        struct stat s;
        const bool ok = stat((dir + "/librenhdrum.dylib").c_str(), &s) == 0 ||
                        stat((dir + "/../Frameworks/librenhdrum.dylib").c_str(), &s) == 0;
        if (!ok) HLOG("input", "HD rumble: not built (python3 recomp/renhdrum_mac.py), two-motor rumble");
        return ok;
    }();
    return found;
}

void set_mode(int mode) {
    if (!available() || g_mode.exchange(mode) == mode) return;
    for (Known& k : g_known) give(k);
}

void attach(void* gamepad) {
    if (!available()) return;
    g_known.push_back({gamepad, false});
    give(g_known.back());
}

void detach(void* gamepad) {
    for (size_t i = 0; i < g_known.size(); i++)
        if (g_known[i].pad == gamepad) {
            if (g_known[i].given) rh_detach(gamepad);
            g_known.erase(g_known.begin() + i);
            return;
        }
}

bool owns(void* gamepad) { return g_mode != OFF && available() && rh_is_active(gamepad); }

void vibration(int side, float amp_low, float freq_low, float amp_high, float freq_high) {
    if (g_mode != OFF && available()) rh_vibration(side, amp_low, freq_low, amp_high, freq_high);
}

void silence() {
    if (g_mode != OFF && available()) rh_permit(0);
}

void shutdown() {
    if (available()) rh_shutdown();
}
}  // namespace rumble_hd
#endif

// MetalFX temporal upscaler of macOS (2026-12-04): anti-aliasing at native resolution, or upscaling, in place of the
// game's temporal anti-aliasing, through the same hook as DLSS and FSR (vk_render.cpp, dlss_taa and dlss_agrandir).
// recomp.ini metalfx = off, native, quality, balanced or performance (RECOMP_METALFX). It needs the game's own
// MoltenVK (launcher/mac/moltenvk): its vkCmdEncodeMetalRECOMP hands the Metal command buffer and textures to
// metalfx_metal.mm at the right point of the frame. If something is missing the game keeps its anti-aliasing and the
// log says why ("metalfx"). Other systems: nothing.
#include "hos.h"
#include "settings.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include "metalfx.h"
#include "fsr.h"

#ifdef __APPLE__
#include "metalfx_metal.h"
#endif

#include <atomic>
#include <chrono>
#include <cstdio>

namespace hos {
namespace mfx {

#ifndef __APPLE__

int mode_demande() { return 0; }
double echelle() { return 0.0; }
bool init(VkDevice, PFN_vkGetDeviceProcAddr) { return false; }
bool pret() { return false; }
void couper(const char*) {}
bool evaluer(VkCommandBuffer, const dlss::Evaluation&, uint64_t) { return false; }
void menage(uint64_t) {}
bool fonction_prete(uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
const char* description() { return ""; }
bool en_service(uint32_t*, uint32_t*, uint32_t*, uint32_t*) { return false; }

#else

namespace {

typedef void (*PFN_encoder)(void*, void* const*, uint32_t, const void*);
typedef void(VKAPI_PTR* PFN_vkCmdEncodeMetal)(VkCommandBuffer, PFN_encoder, uint32_t, const VkImage*, uint32_t, const void*);

struct Etat {
    PFN_vkCmdEncodeMetal encoder = nullptr;
    bool pret = false;
    uint32_t rw = 0, rh = 0, ow = 0, oh = 0;
    char desc[96] = "MetalFX";
} g;

const char* const kModes[] = {"", "native", "quality", "balanced", "performance"};

// dernière évaluation (fil du rendu), lue par le compteur d'images (fil qui présente) : tailles et instant
std::atomic<uint64_t> g_tailles{0};
std::atomic<int64_t> g_vue_ms{0};
int64_t maintenant_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

int mode_demande() {
    static const int m = [] {
        const int mode = settings().metalfx;
        if (mode < 1 || mode > 4) return 0;
        if (fsr::mode_demande()) return 0;   // upscaler = fsr, bibliothèque présente
        if (!mfx_metal::disponible()) {
            HLOG("metalfx", "no graphics card of this Mac supports the MetalFX temporal scaler: off");
            return 0;
        }
        if (!mfx_metal::crochet_present()) {
            HLOG("metalfx", "off: it needs the game's own MoltenVK with vkCmdEncodeMetalRECOMP "
                            "(launcher/mac/moltenvk/build_moltenvk.sh)");
            return 0;
        }
        return mode;
    }();
    return m;
}

double echelle() {
    static const double echelles[] = {0, 0, 1.0 / 1.5, 1.0 / 1.7, 0.5};
    const int mode = mode_demande();
    // native avec render_scale sous 100 : c'est MetalFX qui doit agrandir (l'attente de upsample.frag, dlss_taa)
    if (mode == 1 && settings().render_scale < 100) return settings().render_scale / 100.0;
    return echelles[mode];
}

bool init(VkDevice dev, PFN_vkGetDeviceProcAddr gdpa) {
    if (!mode_demande()) return false;
    g.encoder = (PFN_vkCmdEncodeMetal)gdpa(dev, "vkCmdEncodeMetalRECOMP");
    if (!g.encoder) {
        HLOG("metalfx", "the Vulkan driver in use has no vkCmdEncodeMetalRECOMP: off");
        return false;
    }
    g.pret = true;
    HLOG("metalfx", "ready (%s): it replaces the game's temporal anti-aliasing (taa_resolve)", kModes[mode_demande()]);
    return true;
}

bool pret() { return g.pret; }

void couper(const char* raison) {
    if (!g.pret) return;
    g.pret = false;
    g_vue_ms = 0;
    HLOG("metalfx", "stopped for this session (%s): the game's anti-aliasing is back", raison);
}

const char* description() { return g.desc; }

bool fonction_prete(uint32_t rw, uint32_t rh, uint32_t ow, uint32_t oh) {
    return g.rw == rw && g.rh == rh && g.ow == ow && g.oh == oh;
}

void menage(uint64_t) {}

bool evaluer(VkCommandBuffer cb, const dlss::Evaluation& e, uint64_t) {
    if (!g.pret) return false;
    if (const char* r = mfx_metal::echec()) {   // reported by the encoding thread, for a frame already recorded
        couper(r);
        return false;
    }
    const uint32_t ow = e.sortie.w, oh = e.sortie.h;
    if (ow > 2 * e.rw || oh > 2 * e.rh) {
        couper("the output is more than twice the rendered size");
        return false;
    }
    if (!fonction_prete(e.rw, e.rh, ow, oh)) {
        g.rw = e.rw, g.rh = e.rh, g.ow = ow, g.oh = oh;
        snprintf(g.desc, sizeof g.desc, "MetalFX, %s, %ux%u -> %ux%u", kModes[mode_demande()], e.rw, e.rh, ow, oh);
        static int nlog = 0;
        if (nlog++ < 40) HLOG("metalfx", "now %s", g.desc);
    }
    mfx_metal::Params p = {};
    p.rw = e.rw, p.rh = e.rh, p.ow = ow, p.oh = oh;
    p.gigue[0] = e.gigue[0], p.gigue[1] = e.gigue[1];
    p.echelle_mv[0] = e.echelle_mv[0], p.echelle_mv[1] = e.echelle_mv[1];
    p.reset = e.reset;
    const VkImage images[4] = {e.couleur.image, e.profondeur.image, e.vecteurs.image, e.sortie.image};
    g.encoder(cb, mfx_metal::encoder, 4, images, (uint32_t)sizeof p, &p);
    g_tailles = (uint64_t)e.rw << 48 | (uint64_t)e.rh << 32 | (uint64_t)ow << 16 | oh;
    g_vue_ms = maintenant_ms();
    return true;
}

bool en_service(uint32_t* rw, uint32_t* rh, uint32_t* ow, uint32_t* oh) {
    const int64_t vue = g_vue_ms;
    if (!vue || maintenant_ms() - vue > 500) return false;
    const uint64_t t = g_tailles;
    *rw = (uint32_t)(t >> 48), *rh = (uint32_t)(t >> 32) & 0xFFFF;
    *ow = (uint32_t)(t >> 16) & 0xFFFF, *oh = (uint32_t)t & 0xFFFF;
    return true;
}

#endif

}  // namespace mfx
}  // namespace hos

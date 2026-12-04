// Metal side of the MetalFX upscaler (macOS only, compiled by link.py with ARC). Runs on MoltenVK's encoding thread.
// Conventions measured on an RX 6950 XT (2026-12-04) with synthetic jittered and moving pictures: jitterOffset is the
// projection shift in rendered pixels (x right, y down), motion vectors go from the current to the previous frame, both
// as DLSS takes them, so the game's values are passed as they are. Depth is reversed (1 near) and Depth32Float_Stencil8
// is accepted directly.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>

#include "metalfx_metal.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <string>

namespace hos {
namespace mfx_metal {
namespace {

std::atomic<const char*> g_echec{nullptr};
// The scaler in use and the one it replaced (its commands may still be running).
id<MTLFXTemporalScaler> g_scaler = nil, g_ancien = nil;
struct Cle {
    uint32_t iw, ih, ow, oh;
    MTLPixelFormat couleur, profondeur, mv, sortie;
} g_cle = {};

}  // namespace

bool disponible() {
    static const bool ok = [] {
        @autoreleasepool {
            for (id<MTLDevice> d in MTLCopyAllDevices())
                if ([MTLFXTemporalScalerDescriptor supportsDevice:d]) return true;
            return false;
        }
    }();
    return ok;
}

const char* echec() { return g_echec.load(); }

bool crochet_present() {
    const char* icd = getenv("VK_DRIVER_FILES");   // the game's own: <game>/moltenvk/MoltenVK_icd.json
    if (!icd) return false;
    std::string d = icd;
    d = d.substr(0, d.find_last_of('/') + 1) + "libMoltenVK.dylib";
    void* h = dlopen(d.c_str(), RTLD_LAZY | RTLD_LOCAL);   // the one the Vulkan loader will load: kept open
    return h && dlsym(h, "vkCmdEncodeMetalRECOMP");
}

void encoder(void* mtlCommandBuffer, void* const* textures, uint32_t n, const void* data) {
    if (n != 4 || g_echec.load()) return;
    @autoreleasepool {
        id<MTLCommandBuffer> cb = (__bridge id<MTLCommandBuffer>)mtlCommandBuffer;
        id<MTLTexture> couleur = (__bridge id<MTLTexture>)textures[0], profondeur = (__bridge id<MTLTexture>)textures[1],
                       mv = (__bridge id<MTLTexture>)textures[2], sortie = (__bridge id<MTLTexture>)textures[3];
        Params p;
        memcpy(&p, data, sizeof p);
        if (!couleur || !profondeur || !mv || !sortie) {
            g_echec = "an image has no Metal texture";
            return;
        }
        Cle c = {};
        c.iw = (uint32_t)couleur.width, c.ih = (uint32_t)couleur.height, c.ow = p.ow, c.oh = p.oh;
        c.couleur = couleur.pixelFormat, c.profondeur = profondeur.pixelFormat;
        c.mv = mv.pixelFormat, c.sortie = sortie.pixelFormat;
        if (!g_scaler || memcmp(&c, &g_cle, sizeof c)) {
            MTLFXTemporalScalerDescriptor* d = [MTLFXTemporalScalerDescriptor new];
            d.inputWidth = c.iw, d.inputHeight = c.ih, d.outputWidth = c.ow, d.outputHeight = c.oh;
            d.colorTextureFormat = c.couleur, d.depthTextureFormat = c.profondeur;
            d.motionTextureFormat = c.mv, d.outputTextureFormat = c.sortie;
            id<MTLFXTemporalScaler> s = [d newTemporalScalerWithDevice:cb.device];
            if (!s) {
                g_echec = "MetalFX refused these sizes (the output must be 1 to 2 times the rendered size)";
                return;
            }
            g_ancien = g_scaler;
            g_scaler = s;
            g_cle = c;
            p.reset = 1;
        }
        g_scaler.colorTexture = couleur;
        g_scaler.depthTexture = profondeur;
        g_scaler.motionTexture = mv;
        g_scaler.outputTexture = sortie;
        g_scaler.inputContentWidth = p.rw;
        g_scaler.inputContentHeight = p.rh;
        g_scaler.jitterOffsetX = p.gigue[0];
        g_scaler.jitterOffsetY = p.gigue[1];
        g_scaler.motionVectorScaleX = p.echelle_mv[0];
        g_scaler.motionVectorScaleY = p.echelle_mv[1];
        g_scaler.depthReversed = YES;
        g_scaler.reset = p.reset != 0;
        [g_scaler encodeToCommandBuffer:cb];
    }
}

}  // namespace mfx_metal
}  // namespace hos

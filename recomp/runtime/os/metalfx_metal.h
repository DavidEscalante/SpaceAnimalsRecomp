// Metal side of the MetalFX upscaler (metalfx_metal.mm), kept free of Vulkan and of the game's headers.
#pragma once
#include <cstdint>

namespace hos {
namespace mfx_metal {

// One evaluation, copied into the Vulkan command buffer and handed back when MoltenVK encodes it.
struct Params {
    uint32_t rw, rh, ow, oh;   // rendered size (top left of the inputs) and output size
    float gigue[2];            // projection jitter in rendered pixels (x right, y down)
    float echelle_mv[2];       // motion vectors (current to previous) to rendered pixels
    uint32_t reset;
};

// A graphics card of this Mac can run the MetalFX temporal scaler.
bool disponible();
// The MoltenVK the game is about to load (VK_DRIVER_FILES, set at start-up) has vkCmdEncodeMetalRECOMP. Asked before
// Vulkan exists, so that the 3D is never rendered smaller without an upscaler to enlarge it.
bool crochet_present();
// Called by MoltenVK (vkCmdEncodeMetalRECOMP) while it encodes the command buffer: textures are colour, depth, motion
// vectors and output; data is a Params.
void encoder(void* mtlCommandBuffer, void* const* textures, uint32_t n, const void* data);
// The scaler could not be created or the textures did not suit it: reason, or nullptr.
const char* echec();

}  // namespace mfx_metal
}  // namespace hos

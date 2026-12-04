// MetalFX temporal upscaler of macOS, in place of the game's temporal anti-aliasing: see metalfx.cpp (game side) and
// metalfx_metal.mm (Metal side). Same inputs and same hook as DLSS and FSR (dlss.h, dlss::Evaluation); the functions
// of dlss.h hand over to these on macOS. Elsewhere than macOS every function says "not available".
// Include after <vulkan/vulkan.h> (VK_NO_PROTOTYPES).
#pragma once
#include "dlss.h"

namespace hos {
namespace mfx {

// Mode asked for in recomp.ini (metalfx) and usable here: 0 none, 1 native (anti-aliasing only), 2 quality,
// 3 balanced, 4 performance.
int mode_demande();
// 3D rendering scale imposed by the mode, or 0 (render_scale applies). Read at start-up by the engine variables.
double echelle();
// After vkCreateDevice. False if MetalFX cannot be used (the game keeps its anti-aliasing).
bool init(VkDevice dev, PFN_vkGetDeviceProcAddr gdpa);
bool pret();
void couper(const char* raison);
// Like dlss::evaluer, dlss::menage, dlss::fonction_prete and dlss::description.
bool evaluer(VkCommandBuffer cb, const dlss::Evaluation& e, uint64_t serie);
void menage(uint64_t fini);
bool fonction_prete(uint32_t rw, uint32_t rh, uint32_t ow, uint32_t oh);
const char* description();
// MetalFX a agrandi ou lissé une image dans la dernière demi-seconde : tailles rendue et de sortie (compteur d'images,
// menu.cpp, qui redéclare cette fonction pour se passer de Vulkan).
bool en_service(uint32_t* rw, uint32_t* rh, uint32_t* ow, uint32_t* oh);

}  // namespace mfx
}  // namespace hos

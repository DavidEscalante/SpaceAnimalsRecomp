// Les quatre fonctions de choix de « fournisseur » de l'API FFX, pour le seul agrandisseur FSR 3.1 (le ffx_provider.cpp
// d'AMD tire aussi Direct3D et la génération d'images ; adapté de ce fichier du FidelityFX SDK, Copyright (C) 2024
// Advanced Micro Devices, Inc., licence MIT). ffx_api.cpp, qui les appelle, est compilé sans changement.
#include "ffx_provider.h"
#include "ffx_provider_fsr3upscale.h"
#include "backends.h"

const ffxProvider* GetffxProvider(ffxStructType_t descType, uint64_t overrideId, void*) {
    const ffxProvider& p = ffxProvider_FSR3Upscale::Instance;
    if (!p.CanProvide(descType) || (overrideId && overrideId != p.GetId())) return nullptr;
    return &p;
}
const ffxProvider* GetAssociatedProvider(ffxContext* context) {
    return ((const InternalContextHeader*)(*context))->provider;
}
uint64_t GetProviderVersions(ffxStructType_t descType, void* device, uint64_t capacity, uint64_t* ids, const char** names) {
    const ffxProvider* p = GetffxProvider(descType, 0, device);
    if (!p || !capacity) return 0;
    if (ids) ids[0] = p->GetId();
    if (names) names[0] = p->GetVersionName();
    return 1;
}
uint64_t GetProviderCount(ffxStructType_t descType, void* device) {
    return GetffxProvider(descType, 0, device) ? 1 : 0;
}

// la génération d'images n'est pas construite
#include <FidelityFX/host/backends/vk/ffx_vk.h>
FfxErrorCode ffxSetFrameGenerationConfigToSwapchainVK(FfxFrameGenerationConfig const*) {
    return FFX_ERROR_BACKEND_API_ERROR;
}

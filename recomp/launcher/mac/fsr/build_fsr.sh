#!/bin/bash
# AMD FSR 3.1 pour macOS : l'agrandisseur du FidelityFX SDK 1.1.4 (Vulkan, donc MoltenVK) derrière l'API FFX, en
# libffx_fsr3_mac.dylib. AMD ne le fournit que pour Windows. Facultatif : sans cette bibliothèque, le menu F1 ne propose
# que MetalFX. Installé dans recomp/build/full/fsr/, où runtime/os/fsr.cpp le cherche.
#
# Aucun fichier d'AMD n'est dans le dépôt : l'archive officielle du SDK (471 Mo, licence MIT) est téléchargée depuis
# GitHub, vérifiée par son empreinte, et seules les sources utiles en sont extraites. shaders.py compile les passes,
# compat.h remplace quelques noms propres à Windows, api.cpp ne garde que l'agrandisseur. fsr_mac.patch corrige trois
# points dans les sources d'AMD : taille du contexte (wchar_t fait 4 octets ici), nom Vulkan 1.1 d'une fonction, et la
# demande de contexte écrite avec les en-têtes FidelityFX 2.x.
#
#   build_fsr.sh [dossier de travail, défaut ~/.cache/starfox-fsr]
#   FSR_SDK_ZIP=/chemin/FidelityFX-SDK-v1.1.4.zip   archive déjà téléchargée
#   FSR_OUT=/dossier                                 autre destination (essais)
set -euo pipefail
ICI="$(cd "$(dirname "$0")" && pwd)"
TIERS="$(cd "$ICI/../../../runtime/third_party" && pwd)"
W="${1:-$HOME/.cache/starfox-fsr}"
OUT="${FSR_OUT:-$ICI/../../../build/full/fsr}"
NOM=FidelityFX-SDK-v1.1.4.zip
URL="https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases/download/v1.1.4/$NOM"
SHA=0216556bfb0e243cec30004a2a98d38f4e3f7406cb7938e3c1b85c758e95d952
for o in glslangValidator spirv-cross; do
    command -v "$o" >/dev/null || { echo "$o needed: brew install glslang spirv-cross" >&2; exit 1; }
done
mkdir -p "$W/src" "$W/build/obj" "$OUT"
ZIP="${FSR_SDK_ZIP:-$W/$NOM}"
if [ ! -f "$ZIP" ]; then
    [ -z "${FSR_SDK_ZIP:-}" ] || { echo "$ZIP not found" >&2; exit 1; }
    echo "Downloading the AMD FidelityFX SDK 1.1.4 (471 MB)..."
    curl -L --fail -o "$ZIP.part" "$URL"
    mv "$ZIP.part" "$ZIP"
fi
[ "$(shasum -a 256 "$ZIP" | cut -d' ' -f1)" = "$SHA" ] || { echo "$ZIP: unexpected checksum, not used" >&2; exit 1; }
unzip -o -q "$ZIP" 'sdk/LICENSE.txt' 'sdk/include/*' 'sdk/src/*' 'ffx-api/include/*' 'ffx-api/src/*' -d "$W/src"
patch -s -p1 -d "$W/src" -i "$ICI/fsr_mac.patch"   # fichiers remis à neuf par unzip juste au-dessus

S="$W/src/sdk"
A="$W/src/ffx-api"
B="$W/build"
echo "Compiling the FSR shaders..."
python3 "$ICI/shaders.py" "$S" "$B"

FLAGS=(-std=c++17 -O2 -fdeclspec -fms-extensions -fPIC -fvisibility=default -w
    -DFFX_GCC -DFFX_BACKEND_VK -DFFX_FSR3UPSCALER -include "$ICI/compat.h"
    -I"$S/include" -I"$A/include" -I"$A/src" -I"$S/src/shared" -I"$S/src/backends/shared"
    -I"$S/src/backends/shared/blob_accessors" -I"$S/src/components" -I"$TIERS")
SRC=("$S/src/backends/vk/ffx_vk.cpp" "$S/src/components/fsr3upscaler/ffx_fsr3upscaler.cpp" "$S/src/shared/ffx_assert.cpp"
    "$S/src/shared/ffx_object_management.cpp" "$S/src/shared/ffx_message.cpp" "$S/src/shared/ffx_breadcrumbs_list.cpp"
    "$S/src/backends/shared/ffx_shader_blobs.cpp" "$B/ffx_fsr3upscaler_shaderblobs_mac.cpp"
    "$A/src/ffx_api.cpp" "$A/src/backends.cpp" "$A/src/ffx_provider_fsr3upscale.cpp" "$A/src/validation.cpp" "$ICI/api.cpp")
echo "Compiling the library..."
OBJ=()
PIDS=()
for f in "${SRC[@]}"; do
    o="$B/obj/$(basename "$f" .cpp).o"
    OBJ+=("$o")
    clang++ "${FLAGS[@]}" -c "$f" -o "$o" &
    PIDS+=($!)
done
fail=0
for p in "${PIDS[@]}"; do wait "$p" || fail=1; done
[ "$fail" = 0 ] || { echo "compile failed" >&2; exit 1; }
# les fonctions Vulkan sont résolues au chargement, par celles que le jeu a déjà chargées
clang++ -dynamiclib -o "$B/libffx_fsr3_mac.dylib" "${OBJ[@]}" -undefined dynamic_lookup
cp "$B/libffx_fsr3_mac.dylib" "$OUT/libffx_fsr3_mac.dylib"
cp "$S/LICENSE.txt" "$OUT/FidelityFX-LICENSE.txt"
echo "OK: $OUT/libffx_fsr3_mac.dylib (FSR 3.1 upscaler, FidelityFX SDK 1.1.4)"

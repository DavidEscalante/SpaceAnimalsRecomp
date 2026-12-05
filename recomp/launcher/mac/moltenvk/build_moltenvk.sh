#!/bin/bash
# MoltenVK du jeu : MoltenVK 1.4.2 avec heap_residency.patch, construit par CMake (Xcode inutile : outils en ligne de
# commande, cmake et ninja de Homebrew). Installé dans recomp/build/full/moltenvk/, que recomp_main préfère au MoltenVK
# du système (host_main.cpp, choisir_moltenvk ; RECOMP_SYSTEM_MOLTENVK=1 pour revenir à celui du système).
#
# Le correctif : MoltenVK appelait useResource pour chaque texture du jeu de textures (8 448 cases par type) à chaque
# encodeur Metal (~50 par image) ; sur les cartes AMD, le pilote fait un travail notable par appel et le fil de
# soumission de MoltenVK était saturé (Meteo à 37–66 images/s, le GPU occupé 4 ms par image). Les textures lues
# seulement, placées dans un tas Metal, sont maintenant couvertes par un seul useHeap par tas et par encodeur ;
# celles que le GPU écrit (cibles de rendu, images de stockage, tampons écrits) gardent leur useResource.
# MVK_RECOMP_USE_HEAP_RESIDENCY=0 : correctif coupé (essais).
#
# Le même fichier de correctif ajoute vkCmdEncodeMetalRECOMP : le jeu y encode son propre travail Metal (MetalFX,
# runtime/os/metalfx.cpp) au bon endroit d'un tampon de commandes Vulkan. Sans lui, MetalFX reste coupé.
#
# Et le cache de pipelines est lu en parallèle (2026-12-05) : MoltenVK compilait ses bibliothèques une par une, et macOS
# n'accepte que 2 compilations à la fois par défaut (≈ 7 min après chaque reconstruction du jeu). Le temps de la lecture,
# MoltenVK demande à Metal son maximum et compile avec autant de fils : 1 982 bibliothèques en 51 s sur i9-10900KF.
# MVK_RECOMP_PARALLEL_CACHE=0 : une à la fois, comme avant (essais).
#
#   build_moltenvk.sh [dossier de travail, défaut ~/.cache/starfox-moltenvk]
set -euo pipefail
ICI="$(cd "$(dirname "$0")" && pwd)"
FULL="$(cd "$ICI/../../../build/full" && pwd)"
W="${1:-$HOME/.cache/starfox-moltenvk}"
VERSION=v1.4.2
command -v cmake >/dev/null && command -v ninja >/dev/null || { echo "cmake and ninja needed: brew install cmake ninja" >&2; exit 1; }
mkdir -p "$W"
if [ ! -d "$W/MoltenVK/.git" ]; then
    git clone -q --depth 1 --branch "$VERSION" https://github.com/KhronosGroup/MoltenVK.git "$W/MoltenVK"
fi
cd "$W/MoltenVK"
git checkout -q -- .
git apply "$ICI/heap_residency.patch"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMVK_CONFIG_LOG_LEVEL=warn >/dev/null
ninja -C build MoltenVK
mkdir -p "$FULL/moltenvk"
cp build/MoltenVK/libMoltenVK.1.4.2.dylib "$FULL/moltenvk/libMoltenVK.dylib"
cat > "$FULL/moltenvk/MoltenVK_icd.json" <<'EOF'
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "./libMoltenVK.dylib",
        "api_version": "1.4.0",
        "is_portability_driver": true
    }
}
EOF
echo "OK: $FULL/moltenvk (MoltenVK $VERSION + heap_residency.patch)"

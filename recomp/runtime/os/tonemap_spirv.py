#!/usr/bin/env python3
"""Compile runtime/os/tonemap.comp en SPIR-V et écrit runtime/os/tonemap_spirv.h, inclus par vk_render.cpp. À relancer
après une modification de tonemap.comp ; tonemap_spirv.h est rangé avec les sources (comme dlss_spirv.h).

  python runtime/os/tonemap_spirv.py
"""
import os
import struct
import subprocess
import sys
import tempfile

import dlss_spirv   # la recherche de glslang

OS_DIR = os.path.dirname(os.path.abspath(__file__))


def main():
    with tempfile.TemporaryDirectory() as tmp:
        sortie = os.path.join(tmp, "tonemap.spv")
        r = subprocess.run([dlss_spirv.glslang(), "-V", "--target-env", "vulkan1.3", "-o", sortie,
                            os.path.join(OS_DIR, "tonemap.comp")], capture_output=True, text=True)
        if r.returncode != 0:
            raise SystemExit(f"tonemap.comp : échec de glslang\n{r.stdout}{r.stderr}")
        data = open(sortie, "rb").read()
    mots = struct.unpack(f"<{len(data) // 4}I", data)
    lignes = ["// Produit par runtime/os/tonemap_spirv.py à partir de tonemap.comp : ne pas modifier à la main.",
              "#pragma once", "#include <cstdint>", "", f"// tonemap.comp : {len(mots)} mots",
              "static const uint32_t TONEMAP_SPV[] = {"]
    lignes += ["    " + ", ".join(f"0x{m:08x}" for m in mots[i:i + 8]) + "," for i in range(0, len(mots), 8)]
    lignes += ["};", ""]
    cible = os.path.join(OS_DIR, "tonemap_spirv.h")
    with open(cible, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lignes))
    print(f"écrit : {cible}")


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Compile les passes de l'agrandisseur FSR 3.1 en SPIR-V (toutes les combinaisons d'options) et écrit en C++ la table
qui remplace ffx_fsr3upscaler_shaderblobs.cpp d'AMD, dont les en-têtes viennent d'un outil Windows.

    shaders.py <dossier sdk du FidelityFX SDK> <dossier de construction>
"""
import hashlib, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
SDK, B = sys.argv[1], sys.argv[2]
os.makedirs(B + "/spv", exist_ok=True)
PASSES = {  # FfxFsr3UpscalerPass -> source
    "PREPARE_INPUTS": "prepare_inputs", "LUMA_PYRAMID": "luma_pyramid", "SHADING_CHANGE_PYRAMID": "shading_change_pyramid",
    "SHADING_CHANGE": "shading_change", "PREPARE_REACTIVITY": "prepare_reactivity", "LUMA_INSTABILITY": "luma_instability",
    "ACCUMULATE": "accumulate", "ACCUMULATE_SHARPEN": "accumulate", "RCAS": "rcas", "DEBUG_VIEW": "debug_view",
    "GENERATE_REACTIVE": "autogen_reactive"}
OPTS = ["REPROJECT_USE_LANCZOS_TYPE", "HDR_COLOR_INPUT", "LOW_RESOLUTION_MOTION_VECTORS", "JITTERED_MOTION_VECTORS",
        "INVERTED_DEPTH", "APPLY_SHARPENING"]   # bit i of FSR3UPSCALER_SHADER_PERMUTATION
BASE = ["-DFFX_GPU=1", "-DFFX_GLSL=1", "-DFFX_HALF=0", "-DFFX_FSR3UPSCALER_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF=0",
        "-DFFX_FSR3UPSCALER_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF=0",
        "-DFFX_FSR3UPSCALER_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF=1",
        "-DFFX_FSR3UPSCALER_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF=0",
        "-DFFX_FSR3UPSCALER_OPTION_UPSAMPLE_USE_LANCZOS_TYPE=2"]

def compile_one(job):
    src, bits = job
    out = f"{B}/spv/{src}_{bits:02d}.spv"
    cmd = ["glslangValidator", "-V", "-Os", "--target-env", "vulkan1.2", "-S", "comp", *BASE,
           *[f"-DFFX_FSR3UPSCALER_OPTION_{o}={bits >> i & 1}" for i, o in enumerate(OPTS)],
           "-I" + SDK + "/include/FidelityFX/gpu", "-I" + SDK + "/include/FidelityFX/gpu/fsr3upscaler",
           f"{SDK}/src/backends/vk/shaders/fsr3upscaler/ffx_fsr3upscaler_{src}_pass.glsl", "-o", out]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"{src} {bits}: {r.stdout}{r.stderr}")
    data = open(out, "rb").read()
    refl = json.loads(subprocess.run(["spirv-cross", out, "--reflect"], capture_output=True, text=True, check=True).stdout)
    return job, data, refl

srcs = sorted(set(PASSES.values()))
with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
    done = {job: (d, r) for job, d, r in ex.map(compile_one, [(s, b) for s in srcs for b in range(64)])}

KINDS = [("cb", "ubos"), ("srvTex", "separate_images"), ("uavTex", "images"), ("srvBuf", None), ("uavBuf", "ssbos"),
         ("smp", None), ("rt", None)]
out = ["// Écrit par shaders.py : passes de l'agrandisseur FSR 3.1 pour Vulkan (pleine précision, taille de vague au pilote).",
       "#include <FidelityFX/host/ffx_util.h>", '#include "ffx_fsr3upscaler_shaderblobs.h"',
       '#include "fsr3upscaler/ffx_fsr3upscaler_private.h"', "#include <string.h>", "namespace {"]
blobs, index = {}, {}
for job, (data, refl) in sorted(done.items()):
    unknown = set(refl) - {"entryPoints", "types", "ubos", "separate_images", "images", "ssbos", "separate_samplers"}
    if unknown:
        sys.exit(f"{job}: unexpected resources {unknown}")
    key = hashlib.sha1(data).hexdigest()
    if key not in blobs:
        n = len(blobs)
        blobs[key] = n
        words = [f"0x{int.from_bytes(data[i:i + 4], 'little'):08x}u" for i in range(0, len(data), 4)]
        out.append(f"const uint32_t d{n}[] = {{{','.join(words)}}};")
        args = []
        counts = []
        for kind, field in KINDS:
            res = sorted(refl.get(field, []), key=lambda r: r["binding"]) if field else []
            assert all(r.get("set", 0) == 0 for r in res), (job, res)
            counts.append(len(res))
            if res:
                out.append(f"const char* n{n}_{kind}[] = {{{','.join(json.dumps(r['name'].removesuffix('_t').replace('FSR3UPSCALER', 'FSR3Upscaler')) for r in res)}}};")
                out.append(f"const uint32_t b{n}_{kind}[] = {{{','.join(str(r['binding']) for r in res)}}};")
                out.append(f"const uint32_t c{n}_{kind}[] = {{{','.join(str(r.get('array', [1])[0]) for r in res)}}};")
                out.append(f"const uint32_t s{n}_{kind}[] = {{{','.join('0' for r in res)}}};")
                args += [f"n{n}_{kind}", f"b{n}_{kind}", f"c{n}_{kind}", f"s{n}_{kind}"]
            else:
                args += ["nullptr"] * 4
        out.append(f"#define ARGS{n} (const uint8_t*)d{n}, {len(data)}u, {', '.join(map(str, counts))}, {', '.join(args)}")
    index[job] = blobs[key]
out.append("}  // namespace")
out.append("""FfxErrorCode fsr3UpscalerGetPermutationBlobByIndex(FfxFsr3UpscalerPass passId, uint32_t permutationOptions,
                                                   FfxShaderBlob* outBlob) {
    const uint32_t bits = permutationOptions & 63u;
    int n = -1;
    switch (passId) {""")
for pas, src in PASSES.items():
    tab = ",".join(str(index[(src, b)]) for b in range(64))
    out.append(f"    case FFX_FSR3UPSCALER_PASS_{pas}: {{ static const int t[64] = {{{tab}}}; n = t[bits]; break; }}")
out.append("    default: break;\n    }\n    switch (n) {")
for n in range(len(blobs)):
    out.append(f"    case {n}: {{ const FfxShaderBlob b = {{ARGS{n}}}; memcpy(outBlob, &b, sizeof b); return FFX_OK; }}")
out.append("""    default: memset(outBlob, 0, sizeof(FfxShaderBlob)); return FFX_OK;
    }
}
FfxErrorCode fsr3UpscalerIsWave64(uint32_t, bool& isWave64) {
    isWave64 = false;
    return FFX_OK;
}""")
open(B + "/ffx_fsr3upscaler_shaderblobs_mac.cpp", "w").write("\n".join(out) + "\n")
print(len(done), "compiled,", len(blobs), "distinct blobs")

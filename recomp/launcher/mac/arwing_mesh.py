#!/usr/bin/env python3
"""Saves the Arwing's shape from the player's own game copy, for the macOS loading screen (runtime/os/loading_live.cpp),
which draws it as lines. Positions and triangles only: no textures. The copy is only read; the file stays on this
computer, next to the game (build/full/loading/arwing.mesh).

  python launcher/mac/arwing_mesh.py <game.nup> [output file]

Version 2.0.0 of the game. data.zip names its entries by a hash: the six below are the Arwing's model description (which
holds the box its positions are packed in) and its five meshes. A mesh is a list of 16-bit indices followed by six
vertex streams, the first being the positions (4 x snorm16); 36 bytes per vertex in all.

File written: "ARW1", u32 vertices, u32 triangles, float32 x y z per vertex, u32 indices.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RECOMP = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(RECOMP, "shaders"))
from romfs_shaders import DataZip  # noqa: E402

MODEL, BOX_AT = "d0c2924445188f74", 6272   # six floats: scale x y z, offset x y z
MESHES = [("137f27f7f579b5e0", 12822), ("234d28657bc1d896", 30978), ("31a466820e7294b9", 5322),
          ("c039584d40026734", 4824), ("ea965924c80bf747", 11208)]   # entry, number of indices


def extract(nup_path, out_path):
    data = DataZip(nup_path)
    entries = {e[0]: e for e in data.entries}
    box = struct.unpack_from("<6f", data.read(entries[MODEL]), BOX_AT)
    scale, offset = box[:3], box[3:]
    if not all(1 < s < 1000 for s in scale):
        raise ValueError("unexpected model description (another game version?)")
    positions, triangles = [], []
    for name, count in MESHES:
        d = data.read(entries[name])
        indices = struct.unpack_from("<%dH" % count, d, 0)
        vertices = max(indices) + 1
        if len(d) != 2 * count + 36 * vertices:
            raise ValueError("unexpected mesh layout (another game version?)")
        base = len(positions)
        for v in range(vertices):
            x, y, z = (max(-1.0, struct.unpack_from("<h", d, 2 * count + 8 * v + 2 * a)[0] / 32767) * scale[a] + offset[a]
                       for a in range(3))
            positions.append((x * 0.1, z * 0.1, -y * 0.1))   # y up, about a metre per unit
        for k in range(0, count, 3):
            if len(set(indices[k:k + 3])) == 3:
                triangles.append([base + i for i in indices[k:k + 3]])
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path + ".tmp", "wb") as f:
        f.write(struct.pack("<4sII", b"ARW1", len(positions), len(triangles)))
        for p in positions:
            f.write(struct.pack("<3f", *p))
        for t in triangles:
            f.write(struct.pack("<3I", *t))
    os.replace(out_path + ".tmp", out_path)
    return len(positions), len(triangles)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: arwing_mesh.py <game.nup> [output file]")
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(RECOMP, "build", "full", "loading", "arwing.mesh")
    print("%d vertices, %d triangles -> %s" % (*extract(sys.argv[1], out), out))

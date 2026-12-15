#!/usr/bin/env python3
"""macOS : construit librenhdrum.dylib (vibration HD, runtime/third_party/renhdrum) et la pose à côté du jeu.

  python3 recomp/renhdrum_mac.py [--vers dossier]

Sources prises sur GitHub à la version des fichiers de third_party/renhdrum, au commit écrit ci-dessous ; compilées
avec Rust (cargo : https://rustup.rs). Le jeu marche sans : il garde alors ses vibrations à deux moteurs.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEPOT = "https://github.com/trzz1214/RenHDrum"
VERSION = "v0.8.0"
COMMIT = "493dfddc7967bd184423d16b84287882e0e363ec"


def main():
    p = argparse.ArgumentParser(description="Builds librenhdrum.dylib (HD rumble) and puts it next to the game.")
    p.add_argument("--vers", "--to", default=os.path.join(HERE, "build", "full"), help="folder of the game executable")
    a = p.parse_args()
    if sys.platform != "darwin":
        sys.exit("macOS only")
    cargo = shutil.which("cargo") or os.path.expanduser("~/.cargo/bin/cargo")
    if not os.path.exists(cargo):
        sys.exit("Rust is needed (cargo): https://rustup.rs")
    src = os.path.join(HERE, "build", "renhdrum-" + VERSION)
    if not os.path.exists(os.path.join(src, "Cargo.toml")):
        shutil.rmtree(src, ignore_errors=True)
        subprocess.run(["git", "clone", "--depth", "1", "--branch", VERSION, DEPOT, src], check=True)
    head = subprocess.run(["git", "-C", src, "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()
    if head != COMMIT:   # étiquette déplacée ou sources modifiées : rien n'est compilé
        sys.exit(f"{src}: commit {head}, expected {COMMIT}: not built")
    subprocess.run([cargo, "build", "--release", "--locked"], cwd=src, check=True)
    os.makedirs(a.vers, exist_ok=True)
    dst = os.path.join(a.vers, "librenhdrum.dylib")
    shutil.copy2(os.path.join(src, "target", "release", "librenhdrum.dylib"), dst)
    subprocess.run(["install_name_tool", "-id", "@rpath/librenhdrum.dylib", dst], check=True)
    subprocess.run(["codesign", "--force", "--sign", "-", dst], check=True, capture_output=True)
    print("HD rumble library:", dst)


if __name__ == "__main__":
    main()

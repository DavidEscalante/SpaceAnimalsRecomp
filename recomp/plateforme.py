"""Différences entre Windows et Linux pour les scripts de construction (build.py, link.py, launcher/preparer.py…).

Sous Windows, rien ne change : ces fonctions rendent ce que les scripts utilisaient déjà. Sous Linux (portage Linux,
AppImage pour le Steam Deck), la chaîne de construction est zig (clang et la bibliothèque C++ de LLVM, avec les
en-têtes de la glibc) : un seul compilateur, fourni avec le paquet, compile le code généré, le runtime et fait
l'édition de liens. SDL3 (fenêtre, son, manettes) et glslang sont fournis aussi, dans outils/.
"""
import os
import sys

# macOS (portage Mac) : même chemin que Linux partout où il s'agit de POSIX (pas de .exe, pas de windll, SDL3) ;
# seuls le compilateur (clang d'Apple), l'édition de liens et la lecture de la mémoire (sysctl, ps) diffèrent, ici.
MAC = sys.platform == "darwin"
LINUX = sys.platform.startswith("linux") or MAC   # « POSIX » : vrai aussi sur Mac
# macOS 14.4 : os_sync_wait_on_address (équivalent du futex, kernel.cpp)
CIBLE_MAC = "14.4"
EXE = "" if LINUX else ".exe"            # suffixe des exécutables (recomp_main, lanceur)
ICI = os.path.dirname(os.path.abspath(__file__))   # recomp/
RACINE = os.path.dirname(ICI)
# glibc visée par zig : celle du Steam Runtime « sniper » (Debian 11). Le jeu est construit sur le PC du joueur, mais
# une cible fixe rend la construction identique d'un PC à l'autre (mêmes empreintes d'objets) et l'exécutable
# démarre sur toute distribution au moins aussi récente.
CIBLE_LINUX = "x86_64-linux-gnu.2.31"


def dossiers_outils():
    """outils/ du paquet (à côté de recomp/), puis recomp/outils (arbre de développement)."""
    return [d for d in (os.path.join(RACINE, "outils"), os.path.join(ICI, "outils")) if os.path.isdir(d)]


def outil(*chemin):
    """Premier fichier outils/<chemin> trouvé, sinon None."""
    for d in dossiers_outils():
        p = os.path.join(d, *chemin)
        if os.path.exists(p):
            return p
    return None


def zig_cxx():
    """Compilateur C++ sous Linux : RECOMP_CXX, sinon le zig fourni (outils/zig), appelé par un petit script « c++ »
    (zig se lance en « zig c++ » : deux mots, alors que les scripts passent un seul chemin de compilateur), sinon zig
    ou clang++ du PATH."""
    choix = os.environ.get("RECOMP_CXX")
    if choix:
        return choix
    if MAC:   # clang d'Apple (xcode-select --install), avec repli sur le clang de Homebrew s'il plante (launcher/mac/cxx)
        enveloppe = os.path.join(ICI, "launcher", "mac", "cxx")
        return enveloppe if os.access(enveloppe, os.X_OK) else "/usr/bin/clang++"
    zig = outil("zig", "zig")
    if not zig:
        import shutil
        zig = shutil.which("zig")
        if not zig:
            return shutil.which("clang++") or "clang++"
    return enveloppe_zig(zig) or os.path.join(os.path.dirname(zig), "c++")


def enveloppe_zig(zig):
    """Pose (si besoin) le script « c++ » à côté de zig ; rend son chemin, None s'il n'a pas pu être écrit."""
    enveloppe = os.path.join(os.path.dirname(zig), "c++")
    # (zig nomme les processeurs à sa façon : « x86_64_v3 » pour le « x86-64-v3 » de clang et de GCC)
    # Une compilation (-c) a son propre cache de zig, sur le disque du dossier personnel : plusieurs zig compilant en
    # même temps dans le même cache échouaient au hasard (« unable to rename temporary … to output file », vu le
    # 2026-11-14 sur un tiers des lots). L'édition de liens garde le cache commun (libc++ compilée une fois).
    texte = ('#!/bin/sh\n'
             'for a do shift; case "$a" in -march=x86-64-v*) a="-march=x86_64_v${a#-march=x86-64-v}";; esac; set -- "$@" "$a"; done\n'
             'z="$(dirname "$0")/zig"\n'
             'case " $* " in *" -c "*)\n'
             '  b="${XDG_CACHE_HOME:-$HOME/.cache}/spaceanimalsrecomp-zig"; mkdir -p "$b"\n'
             '  c=$(mktemp -d "$b/c.XXXXXX") || exit 1\n'
             '  ZIG_GLOBAL_CACHE_DIR="$c" ZIG_LOCAL_CACHE_DIR="$c" "$z" c++ "$@"; r=$?; rm -rf "$c"; exit $r;;\n'
             'esac\n'
             'exec "$z" c++ "$@"\n')
    try:
        if not os.path.exists(enveloppe) or open(enveloppe).read() != texte:
            with open(enveloppe, "w") as f:
                f.write(texte)
            os.chmod(enveloppe, 0o755)
    except OSError:   # dossier en lecture seule (image montée) : le script y est déjà
        return enveloppe if os.path.exists(enveloppe) else None
    return enveloppe


def est_zig(cxx):
    if MAC:
        return False
    return os.path.basename(str(cxx)) == "c++" and os.path.exists(os.path.join(os.path.dirname(str(cxx)), "zig"))


def cible_linux(cxx):
    """Drapeaux de cible du compilateur Linux (zig : glibc 2.31 ; clang du système : sa glibc)."""
    if MAC:
        return ["-arch", "x86_64", "-mmacosx-version-min=" + CIBLE_MAC]
    return ["-target", CIBLE_LINUX] if est_zig(cxx) else ["--target=x86_64-linux-gnu"]


def sdl3():
    """(dossier des en-têtes, dossier de libSDL3.so) fournis avec le paquet, ou (None, None).
    Mac : SDL3 de Homebrew (brew install sdl3) si le paquet n'en fournit pas."""
    inc, lib = outil("sdl3", "include"), outil("sdl3", "lib")
    if not (inc and lib) and MAC:
        for pre in (os.environ.get("HOMEBREW_PREFIX") or "", "/usr/local", "/opt/homebrew"):
            if pre and os.path.exists(os.path.join(pre, "include", "SDL3", "SDL.h")):
                return os.path.join(pre, "include"), os.path.join(pre, "lib")
    return (inc, lib) if inc and lib else (None, None)


def glslang():
    """glslang fourni (outils/glslang/bin), sinon None."""
    for nom in ("glslang" + EXE, "glslangValidator" + EXE):   # (Linux : glslangValidator est un lien vers glslang)
        p = outil("glslang", "bin", nom)
        if p:
            return p
    if MAC:   # Homebrew (brew install glslang)
        import shutil
        return shutil.which("glslang") or shutil.which("glslangValidator")
    return None


def _sysctl(nom):
    import subprocess
    return subprocess.run(["sysctl", "-n", nom], capture_output=True, text=True).stdout.strip()


def _memoire_libre_mac():
    """RAM disponible (pages libres, inactives, purgeables, spéculatives) et swap libre (vm.swapusage), en octets.
    macOS agrandit le swap à la demande : le « validable » compte la RAM totale en plus."""
    import subprocess
    sortie = subprocess.run(["vm_stat"], capture_output=True, text=True).stdout
    page = 4096
    v = {}
    for ligne in sortie.splitlines():
        if "page size of" in ligne:
            page = int(ligne.split("page size of")[1].split()[0])
        k, _, reste = ligne.partition(":")
        try:
            v[k.strip()] = int(reste.strip().rstrip("."))
        except ValueError:
            pass
    pages = sum(v.get(k, 0) for k in ("Pages free", "Pages inactive", "Pages purgeable", "Pages speculative"))
    ram = pages * page
    total = int(_sysctl("hw.memsize") or 0)
    return ram, ram + total


def _meminfo():
    v = {}
    with open("/proc/meminfo") as f:
        for ligne in f:
            k, _, reste = ligne.partition(":")
            try:
                v[k] = int(reste.split()[0]) * 1024
            except (ValueError, IndexError):
                pass
    return v


def memoire_libre():
    """(Go de RAM disponibles, Go « validables » disponibles). Linux : MemAvailable, et MemAvailable + SwapFree (Linux
    surengage : la mémoire validable de Windows n'a pas d'équivalent strict). Lève OSError si illisible."""
    if os.environ.get("RECOMP_MEM_LIBRE_GO"):
        v = float(os.environ["RECOMP_MEM_LIBRE_GO"])
        return v, v
    if MAC:
        ram, validable = _memoire_libre_mac()
        return ram / 1e9, validable / 1e9
    if LINUX:
        m = _meminfo()
        ram = m.get("MemAvailable", 0)
        return ram / 1e9, (ram + m.get("SwapFree", 0)) / 1e9
    import ctypes

    class Etat(ctypes.Structure):
        _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong), ("ullTotalPhys", ctypes.c_ulonglong),
                    ("ullAvailPhys", ctypes.c_ulonglong), ("ullTotalPageFile", ctypes.c_ulonglong),
                    ("ullAvailPageFile", ctypes.c_ulonglong), ("ullTotalVirtual", ctypes.c_ulonglong),
                    ("ullAvailVirtual", ctypes.c_ulonglong), ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]
    e = Etat()
    e.dwLength = ctypes.sizeof(Etat)
    if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(e)):
        raise OSError("GlobalMemoryStatusEx")
    return e.ullAvailPhys / 1e9, e.ullAvailPageFile / 1e9


def _enfants_linux(pid):
    """pids des enfants directs (/proc/<pid>/task/*/children ; sinon le ppid de chaque /proc/<n>/stat)."""
    enfants = []
    if MAC:
        import subprocess
        r = subprocess.run(["pgrep", "-P", str(pid)], capture_output=True, text=True).stdout
        return [int(x) for x in r.split() if x.isdigit()]
    try:
        for t in os.listdir(f"/proc/{pid}/task"):
            with open(f"/proc/{pid}/task/{t}/children") as f:
                enfants += [int(x) for x in f.read().split()]
        return enfants
    except (OSError, ValueError):
        pass
    for n in os.listdir("/proc"):
        if n.isdigit():
            try:
                with open(f"/proc/{n}/stat") as f:
                    if int(f.read().rsplit(")", 1)[1].split()[1]) == pid:
                        enfants.append(int(n))
            except (OSError, ValueError, IndexError):
                pass
    return enfants


def memoire_processus_linux(pid):
    """Mémoire (Go) d'un processus Linux et de ses descendants : pour chacun, le plus grand de VmHWM (pic) et VmRSS,
    additionnés ; 0 si illisible. Les descendants comptent : une compilation est lancée par le script c++ (zig), qui
    passe la main à zig puis à clang, son enfant ; le seul processus lancé ne pèse que quelques Mo (« 0.00 GB each »
    jusqu'au 2026-11-15, et le garde-fou mémoire ne freinait jamais rien)."""
    total, vus, a_voir = 0, set(), [pid]
    while a_voir:
        p = a_voir.pop()
        if p in vus:
            continue
        vus.add(p)
        if MAC:   # ps : taille résidente en Ko (pas de pic sous macOS)
            import subprocess
            r = subprocess.run(["ps", "-o", "rss=", "-p", str(p)], capture_output=True, text=True).stdout.strip()
            if not r.isdigit():
                continue
            total += int(r) * 1024
            a_voir += _enfants_linux(p)
            continue
        try:
            with open(f"/proc/{p}/status") as f:
                v = [int(l.split()[1]) * 1024 for l in f if l.startswith(("VmHWM:", "VmRSS:"))]
            total += max(v) if v else 0
        except (OSError, ValueError, IndexError):
            continue
        a_voir += _enfants_linux(p)
    return total / 1e9


def avx2():
    """Le processeur a-t-il l'AVX2 ? (Linux : /proc/cpuinfo ; Windows : IsProcessorFeaturePresent)"""
    if MAC:
        return "AVX2" in _sysctl("machdep.cpu.leaf7_features").split()
    if LINUX:
        try:
            with open("/proc/cpuinfo") as f:
                for ligne in f:
                    if ligne.startswith("flags"):
                        return " avx2" in ligne
        except OSError:
            return True
        return True
    import ctypes
    return bool(ctypes.windll.kernel32.IsProcessorFeaturePresent(40))   # PF_AVX2_INSTRUCTIONS_AVAILABLE


def dossier_donnees():
    """Dossier des données du joueur hors de l'installation : %APPDATA%\\SpaceAnimalsRecomp sous Windows,
    $XDG_DATA_HOME/SpaceAnimalsRecomp (~/.local/share/…) sous Linux, comme runtime/os/svc_fs.cpp. None si inconnu."""
    if MAC:   # comme svc_fs.cpp : ~/Library/Application Support/SpaceAnimalsRecomp
        base = os.path.join(os.environ["HOME"], "Library", "Application Support") if os.environ.get("HOME") else None
    elif LINUX:
        base = os.environ.get("XDG_DATA_HOME") or (os.path.join(os.environ["HOME"], ".local", "share")
                                                   if os.environ.get("HOME") else None)
    else:
        base = os.environ.get("APPDATA")
    return os.path.join(base, "SpaceAnimalsRecomp") if base else None

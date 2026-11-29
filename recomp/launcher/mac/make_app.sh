#!/bin/bash
# Crée « Star Fox Recomp.app » : une petite app macOS qui lance le jeu construit (recomp/build/full/recomp_main)
# depuis son dossier, avec la copie du joueur (.nup). Le jeu lui-même reste dans recomp/build/full : l'app ne contient
# que le script de lancement et l'icône (tirée de la copie du joueur, build/full/icone_jeu.jpg).
#
#   make_app.sh <copie.nup> [dossier de destination, défaut ~/Applications] [image pour l'icône]
set -euo pipefail
NUP="${1:?usage: make_app.sh <game.nup> [destination folder]}"
DEST="${2:-$HOME/Applications}"
ICI="$(cd "$(dirname "$0")" && pwd)"
FULL="$(cd "$ICI/../../build/full" && pwd)"
[ -x "$FULL/recomp_main" ] || { echo "game not built: $FULL/recomp_main missing" >&2; exit 1; }
[ -f "$NUP" ] || { echo "game copy not found: $NUP" >&2; exit 1; }

APP="$DEST/Star Fox Recomp.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"

cat > "$APP/Contents/MacOS/starfox" <<EOF
#!/bin/bash
# Lancement du jeu recompilé (fait par make_app.sh)
FULL="$FULL"
export RECOMP_NUP="$NUP"
# MoltenVK : pilote Vulkan de Homebrew (brew install molten-vk vulkan-loader)
for icd in /usr/local/etc/vulkan/icd.d/MoltenVK_icd.json /opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json; do
    [ -f "\$icd" ] && export VK_DRIVER_FILES="\$icd" && break
done
cd "\$FULL" || exit 1
[ -f recomp_run.log ] && mv -f recomp_run.log recomp_run_precedent.log
exec ./recomp_main "\$@"
EOF
chmod +x "$APP/Contents/MacOS/starfox"

ICONE=""
# icône : celle de la copie (icone_jeu.jpg), sinon un carré pris au centre d'un instantané du jeu (RECOMP_SNAPSHOT),
# donné en 3e argument
SOURCE_ICONE="$FULL/icone_jeu.jpg"
if [ ! -f "$SOURCE_ICONE" ] && [ -n "${3:-}" ] && [ -f "$3" ]; then
    T0="$(mktemp -d)"
    h=$(sips -g pixelHeight "$3" | awk '/pixelHeight/ {print $2}')
    sips -c "$h" "$h" "$3" --out "$T0/carre.png" >/dev/null && SOURCE_ICONE="$T0/carre.png"
fi
if [ -f "$SOURCE_ICONE" ]; then
    T="$(mktemp -d)"
    mkdir "$T/icone.iconset"
    for s in 16 32 64 128 256 512; do
        sips -z $s $s "$SOURCE_ICONE" -s format png --out "$T/icone.iconset/icon_${s}x${s}.png" >/dev/null
        d=$((s * 2))
        sips -z $d $d "$SOURCE_ICONE" -s format png --out "$T/icone.iconset/icon_${s}x${s}@2x.png" >/dev/null
    done
    iconutil -c icns "$T/icone.iconset" -o "$APP/Contents/Resources/icone.icns" && ICONE="icone"
    rm -r "$T"
fi

cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Star Fox Recomp</string>
    <key>CFBundleDisplayName</key><string>Star Fox Recomp</string>
    <key>CFBundleIdentifier</key><string>local.spaceanimalsrecomp.game</string>
    <key>CFBundleVersion</key><string>$(cat "$ICI/../../VERSION")</string>
    <key>CFBundleShortVersionString</key><string>$(cat "$ICI/../../VERSION")</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleExecutable</key><string>starfox</string>
    <key>CFBundleIconFile</key><string>$ICONE</string>
    <key>LSMinimumSystemVersion</key><string>14.4</string>
    <key>NSHighResolutionCapable</key><true/>
    <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
    <key>GCSupportsControllerUserInteraction</key><true/>
</dict>
</plist>
EOF
echo "OK: $APP"

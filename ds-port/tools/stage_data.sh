#!/bin/sh
# Stages the game data for the DS ROM's NitroFS (ds-port/game/nitrofs, not in git):
#   nitrofs/data    textures (converted to .ntx), sound, models, resource (maps), language
#   nitrofs/config  the installed configuration files
# Taken from a "make install" of the desktop build tree (build-host), so generated
# files (aiplayers.cfg, language lists, ...) are included. Sound effects are
# converted by sndconv.py (needs ffmpeg); music is left out until it can be played.
#
# usage: ds-port/tools/stage_data.sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$ROOT/ds-port/game/nitrofs
STAGE=$(mktemp -d "${TMPDIR:-/tmp}/aa-stage.XXXXXX")
trap 'rm -rf "$STAGE"' EXIT

make -C "$ROOT/build-host" install DESTDIR="$STAGE" > "$STAGE.log" 2>&1 || {
    cat "$STAGE.log"; exit 1; }
rm -f "$STAGE.log"
SHARE=$(find "$STAGE" -type d -path '*/share/armagetronad' | head -1)
ETC=$(find "$STAGE" -type d -path '*/etc/armagetronad' | head -1)

rm -rf "$OUT"
mkdir -p "$OUT/data" "$OUT/config"
cp -r "$SHARE/models" "$SHARE/resource" "$SHARE/language" "$OUT/data/"
# 6-segment wheels: 112 instead of 180 triangles per cycle
python3 "$ROOT/ds-port/tools/lowpoly_wheels.py" "$SHARE/models" "$OUT/data/models" 6 > /dev/null
cp -r "$ETC/." "$OUT/config/"
# DS button bindings (ds-port/config overrides the desktop files)
cp -r "$ROOT/ds-port/config/." "$OUT/config/"

# textures: DS formats; the configuration file stays as it is
mkdir -p "$OUT/data/textures"
python3 "$ROOT/ds-port/tools/ntxconv.py" "$ROOT/textures" "$OUT/data/textures" > /dev/null
cp "$SHARE/textures/settings_textures.cfg" "$OUT/data/textures/"

python3 "$ROOT/ds-port/tools/sndconv.py" "$ROOT/sound" "$OUT/data/sound"

echo "staged $(du -sh "$OUT" | cut -f1) into $OUT"
du -sh "$OUT"/data/* "$OUT"/config | sed 's/^/  /'

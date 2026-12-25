#!/bin/bash
# Copies the ROM to the user's DSi SD card and fetches new profile log lines.
# The user allows this after every change; the card isn't always plugged in.
#
#   tocard.sh [ROM]      default: ds-port/game/armagetronad-dsi.nds
#
# Mounts the card if necessary (and then unmounts it again). Touches nothing on
# it but the ROM. New lines of profile.txt go to build/dsi-logs/ (not in git).
set -e
UUID=0F25-B5B1
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
ROM=$(realpath "${1:-$ROOT/ds-port/game/armagetronad-dsi.nds}")
DEV=/dev/disk/by-uuid/$UUID
[ -e "$DEV" ] || { echo "SD card not plugged in"; exit 2; }

M=$(findmnt -n -o TARGET "$DEV" | head -1)
if [ -z "$M" ]; then
    udisksctl mount -b "$DEV"
    trap 'udisksctl unmount -b "$DEV"' EXIT
    M=$(findmnt -n -o TARGET "$DEV" | head -1)
fi

# the game appends to its log: keep a copy of the whole file to find what's new
LOGS=$ROOT/build/dsi-logs; mkdir -p "$LOGS"
LOG=$M/data/armagetronad/profile.txt; OLD=$LOGS/card-profile.txt
if [ -f "$LOG" ] && ! cmp -s "$LOG" "$OLD"; then
    NEW=$LOGS/dsi-$(date +%Y-%m-%d-%H%M).txt
    N=$(wc -c < "$OLD" 2>/dev/null || echo 0)
    if [ "$N" -gt 0 ] && cmp -s -n "$N" "$LOG" "$OLD"; then
        tail -c +$((N + 1)) "$LOG" > "$NEW"
    else
        cp "$LOG" "$NEW"
    fi
    cp "$LOG" "$OLD"
    echo "new log: $NEW ($(wc -l < "$NEW") seconds)"
fi

cp "$ROM" "$M/armagetronad-dsi.nds"
sync "$M/armagetronad-dsi.nds"
cmp "$ROM" "$M/armagetronad-dsi.nds"
# (from the ROM itself: it need not be the one of this working tree's commit)
ID=$(grep -aom1 'armagetronad build [0-9a-f]*\(-dirty\)\?' "$ROM" || echo "unknown build")
echo "ROM on the card: $(stat -c %s "$ROM") bytes, $ID"

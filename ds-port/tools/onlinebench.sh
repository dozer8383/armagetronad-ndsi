#!/bin/bash
# Repeatable online benchmark: a dedicated server on this PC with 11 AIs, joined
# by the ROM in melonDS over the real network protocol.
#
#   onlinebench.sh ROM NAME [SECONDS]    default 80 s after joining
#
# Writes NAME.txt (profile log, see profstat.py) and NAME-*.png to $OUT
# (default: the current directory) and prints the summary. The player drives
# straight ahead, dies and watches the rest of each round.
# LAG=MS adds that much ping (plus a third of it as jitter), EXTRA='A 1;B 2'
# adds server settings (e.g. EXTRA='SP_WALLS_LENGTH -1' for endless walls),
# CLIENT='A 1;B 2' settings on the DS (e.g. CLIENT='SPARKS 0').
# TURNS=N first makes the player turn left and right N times, once a second
# (turns are acknowledged by the server, driving straight sends nothing).
# KEYS='STEP STEP' are melonrun.py steps after joining (e.g. taps on the touch keyboard);
# what the server saw is in build/replaytest/online-4601/server.log.
# MSGID=61000 starts the server's message counter there instead of at 1. On a real
# server that has been up for a while it passes 65536 in every longer game; here
# it would take half an hour.
# The server binary comes from replaytest.sh (run its "base" once). SERVER=dm: a
# deathmatch where everybody comes back 0.5 s after dying, so that rounds go on
# until LIMIT_TIME; made by "onlinebench.sh build-dm".
set -e
TOOLS=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$TOOLS/../.." && pwd)
WORK=$ROOT/build/replaytest
DATA=$ROOT/ds-port/game/nitrofs
if [ "$1" = build-dm ]; then
    # (compiles the game's own switch for it into the server of the last replaytest.sh)
    cd "$WORK/src/build/b"; OBJ=src/tron/libtron_a-gGame.o; rm -f $OBJ
    make -j"$(nproc)" CXXFLAGS="$(sed -n 's/^CXXFLAGS = //p' src/Makefile | head -1) -DRESPAWN_HACK" > make.log 2>&1
    cp src/armagetronad_main "$WORK/bin/dm"; rm -f $OBJ
    exit
fi
ROM=$(realpath "$1"); NAME=$2; SECS=${3:-80}; OUT=$(realpath "${OUT:-.}")
PORT=${PORT:-4601}
SD=${MELON_SD:-$HOME/.local/share/melonDS-dsi/sd.img}

D=$WORK/online-$PORT; mkdir -p "$D/cfg" "$D/data" "$D/var"
# (with a single human, the server uses the SP_ settings)
cat > "$D/cfg/autoexec.cfg" <<E
SERVER_NAME DSbench
SERVER_PORT $PORT
TALK_TO_MASTER 0
CYCLE_RUBBER 5
$(for p in "" SP_; do echo "${p}NUM_AIS 11
${p}MIN_PLAYERS 12
${p}AUTO_AIS 0
${p}TEAMS_MAX 16
${p}TEAM_MAX_PLAYERS 1
${p}LIMIT_ROUNDS 1000
${p}LIMIT_SCORE 100000
${p}LIMIT_TIME 1000"; done)
$(echo "$EXTRA" | tr ';' '\n')
E
BIN=$WORK/bin/${SERVER:-base}
if [ -n "$MSGID" ]; then
    # (the server only finds its data from a directory called bin)
    mkdir -p "$D/bin"
    python3 - "$BIN" "$D/bin/server" "$MSGID" <<'E'
import struct, subprocess, sys
src, dst, start = sys.argv[1:]
sym = [l.split() for l in subprocess.check_output(['nm', src], text=True).splitlines() if l.endswith(' D current_id')]
sec = [l.split() for l in subprocess.check_output(['objdump', '-h', src], text=True).splitlines() if l.split()[1:2] == ['.data']][0]
off = int(sym[0][0], 16) - int(sec[3], 16) + int(sec[5], 16)
b = bytearray(open(src, 'rb').read())
assert struct.unpack_from('<Q', b, off)[0] == 1, 'current_id not found'
struct.pack_into('<Q', b, off, int(start))
open(dst, 'wb').write(b)
E
    chmod +x "$D/bin/server"; BIN=$D/bin/server
fi
"$BIN" --datadir "$DATA/data" --configdir "$DATA/config" --userconfigdir "$D/cfg" \
    --userdatadir "$D/data" --vardir "$D/var" --resourcedir "$WORK/src/build/b/resource" \
    > "$D/server.log" 2>&1 < /dev/null &
PIDS=$!
trap 'kill $PIDS 2>/dev/null' EXIT
STEPS=
for ((i = 0; i < ${TURNS:-0}; i++)); do
    STEPS="$STEPS key:$([ $((i % 2)) = 0 ] && echo Left || echo Right) sleep:0.9"
done
CONNECT=$PORT
if [ "${LAG:-0}" -gt 0 ]; then
    CONNECT=$((PORT + 100))
    python3 "$TOOLS/udplag.py" $CONNECT $PORT "$LAG" & PIDS="$PIDS $!"
fi

MELON_ROM=$ROM python3 "$TOOLS/melonrun.py" \
    --cfg "NDS_PROFILE_LOG 2;CUSTOM_SERVER_NAME 10.64.0.1;CLIENT_PORT $CONNECT;$CLIENT" \
    boot setup sleep:5 key:z sleep:1 key:z sleep:1 key:z sleep:1 nav-bookmarks key:x $STEPS ${KEYS:+sleep:15 $KEYS} sleep:25 shot:$NAME-a sleep:$((SECS - 25)) shot:$NAME-b
mcopy -o -i "$SD" ::/data/armagetronad/profile.txt "$OUT/$NAME.txt"
for s in a b; do mv "$ROOT/ds-port/game/$NAME-$s.png" "$OUT/"; done
rm -f "$ROOT/ds-port/game/$NAME"-?-{top,bottom}.png
python3 "$TOOLS/profstat.py" "$OUT/$NAME.txt"

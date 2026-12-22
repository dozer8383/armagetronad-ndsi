#!/bin/bash
# Checks that a change to the simulation leaves its results bit for bit the same.
#
#   replaytest.sh base [SECONDS]   build the current source as the reference and
#                                  record AI-only games with it (default 300 s,
#                                  three setups in parallel, real time)
#   replaytest.sh check            build the current source, replay the recordings
#                                  with it and compare every recorded value
#
# Run "base" before the change and "check" after it. Works on a patched copy of
# the source in build/replaytest (not in git): a dedicated server that plays
# without humans and doesn't correct itself from the recording during playback.
# Needs the staged game data (ds-port/game/nitrofs).
#
# Sensitivity: one rounding step added to every 1000th wall crossing is found
# within seconds of game time; a single one usually has no consequences.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$ROOT/build/replaytest
DATA=$ROOT/ds-port/game/nitrofs
export AA_TEST_AIS=1

build() { # NAME
    mkdir -p "$WORK/src" "$WORK/run" "$WORK/bin"
    # (compared by content: the patches below don't cause rebuilds each time)
    rsync -rlpc --exclude=/build --exclude=/build-host --exclude='/ds-p*' --exclude=/.git \
          --exclude=/src/tron/gGame.cpp --exclude=/src/tools/tRecorder.h "$ROOT/" "$WORK/src/"
    python3 - "$ROOT" "$WORK/src" <<'E'
import os, sys
root, work = sys.argv[1:]
def patch(path, old, new, count):
    s = open(os.path.join(root, path)).read()
    assert s.count(old) == count, (path, old)
    s, out = s.replace(old, new), os.path.join(work, path)
    if not os.path.exists(out) or open(out).read() != s:
        open(out, 'w').write(s)
patch('src/tron/gGame.cpp', 'int sg_NumHumans()\n{\n', 'int sg_NumHumans()\n{\n    if ( getenv( "AA_TEST_AIS" ) ) return 2;\n', 1)
s = os.path.join(work, 'src/tron/gGame.cpp')
t = open(s).read().replace('int sg_NumUsers()\n{\n', 'int sg_NumUsers()\n{\n    if ( getenv( "AA_TEST_AIS" ) ) return 2;\n')
open(s, 'w').write(t)
patch('src/tools/tRecorder.h', '                data = copy;\n', '                ; // data = copy;\n', 1)
E
    mkdir -p "$WORK/src/build/b"; cd "$WORK/src/build/b"
    [ -f Makefile ] || ../../configure --enable-dedicated --disable-glout --disable-sysinstall --disable-useradd \
        --disable-etc --disable-desktop --disable-initscripts --disable-uninstall --disable-games > configure.log 2>&1
    make -j"$(nproc)" > make.log 2>&1 || { echo "build failed, see $PWD/make.log"; exit 1; }
    cp src/armagetronad_main "$WORK/bin/$1" # (it wants to be in a bin directory)
}

setup() { # NAME PORT SETTINGS
    mkdir -p "$WORK/run/cfg-$1"
    printf "SERVER_PORT $2\n$3\nMIN_PLAYERS 11\nAUTO_AIS 0\nTALK_TO_MASTER 0\nRECORDING_DEBUGLEVEL 9\nLIMIT_ROUNDS 1000\nLIMIT_SCORE 100000\nLIMIT_TIME 1000\n" \
        > "$WORK/run/cfg-$1/autoexec.cfg"
}

run() { # BINARY SETUP SECONDS ARGS...
    local d=$WORK/run/$2.$1 bin=$1 name=$2 secs=$3; shift 3
    mkdir -p "$d/data" "$d/var"
    cd "$WORK/run" # (the game rejects absolute paths for recordings)
    timeout -s INT "$secs" "$WORK/bin/$bin" --datadir "$DATA/data" --configdir "$DATA/config" \
        --userconfigdir "$WORK/run/cfg-$name" --userdatadir "$d/data" --vardir "$d/var" \
        --resourcedir "$WORK/src/build/b/resource" "$@" < /dev/null > "$d/log" 2>&1 || true
}

# the replay repeats the config lines elsewhere; everything else has to match
values() { grep -av '^CONFIG\|^$' "$1"; }

case "$1" in
base)
    build base
    setup a 4601 'NUM_AIS 10'
    setup b 4602 'NUM_AIS 16\nARENA_AXES 6\nWALLS_LENGTH 300\nSPEED_FACTOR 1'
    setup c 4603 'NUM_AIS 14\nSIZE_FACTOR 1\nCYCLE_RUBBER 5'
    rm -f "$WORK"/run/*.aarec
    echo "${2:-300}" > "$WORK/run/seconds"
    for s in a b c; do run base $s "${2:-300}" --record $s.aarec & done; wait
    ls -la "$WORK"/run/{a,b,c}.aarec
    ;;
check)
    build check
    cd "$WORK/run"
    # (a replay runs at least at the original speed, then plays on)
    for s in a b c; do
        rm -f $s.replay.aarec
        run check $s "$(( $(cat seconds) + 15 ))" --playback $s.aarec --record $s.replay.aarec --benchmark &
    done; wait
    fail=0
    for s in a b c; do
        n=$(( $(values $s.aarec | wc -l) - 2 )) # (the end is cut off)
        if [ $n -lt 10000 ]; then
            echo "$s: recording missing or too short ($n records), see $WORK/run/$s.base/log"; fail=1
        elif d=$(cmp <(values $s.aarec | head -n $n) <(values $s.replay.aarec | head -n $n) 2>&1); then
            echo "$s: $n records identical"
        else
            echo "$s: DIFFERENT, $d"; fail=1
        fi
    done
    exit $fail
    ;;
*)
    sed -n '2,17p' "$0"; exit 1
    ;;
esac

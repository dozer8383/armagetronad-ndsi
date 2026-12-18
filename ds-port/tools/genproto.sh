#!/bin/sh
# Generates the protobuf C++ sources for the DS build with protoc 3.21.12,
# matching the ARM9 libprotobuf built by ds-probe/build_pb.sh. (The host build
# uses the system protoc, whose output needs abseil and a newer runtime.)
#
# usage: ds-port/tools/genproto.sh        -> ds-port/gen/protobuf/*.pb.{h,cc}
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
PB=$ROOT/ds-probe/protobuf-3.21.12
PROTOC=$ROOT/ds-probe/protoc-host/protoc
OUT=$ROOT/ds-port/gen/protobuf

# host protoc from the same source tree, built once
if [ ! -x "$PROTOC" ]; then
    cmake -S "$PB/cmake" -B "$ROOT/ds-probe/protoc-host" -DCMAKE_BUILD_TYPE=Release \
          -Dprotobuf_BUILD_TESTS=OFF -Dprotobuf_WITH_ZLIB=OFF -DCMAKE_CXX_STANDARD=17 > /dev/null
    cmake --build "$ROOT/ds-probe/protoc-host" --target protoc -j"$(nproc)" > /dev/null
fi
"$PROTOC" --version | grep -q '3\.21\.12' || { echo "wrong protoc: $("$PROTOC" --version)"; exit 1; }

mkdir -p "$OUT"
cd "$ROOT/src/protobuf"
n=0
for f in *.proto; do
    # prototype.proto is a template, not part of the build
    [ "$f" = prototype.proto ] && continue
    "$PROTOC" "$f" --cpp_out="$OUT" --proto_path=. --proto_path="$PB/src"
    n=$((n + 1))
done
echo "generated $n files into $OUT"

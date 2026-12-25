#!/bin/sh
# Builds the third-party libraries the DS port needs, into ds-port/deps (not in git):
#   libxml2 2.13.8    -> deps/libxml2-arm9/{include,lib}   (maps, cockpit files)
#   protobuf 3.21.12  -> deps/protobuf-arm9/libprotobuf.a  (network messages)
#                        deps/protoc-host/protoc           (generator, see genproto.sh)
#   dswifi 2.0.2 + fixes -> deps/dswifi/{include,lib}     (ds-port/patches)
# All ARM9, Thumb, -Os, single threaded (ds-port/include/compat/pthread.h,
# nds_mutex.h). Boost is used header-only from the host's /usr/include/boost.
#
# usage: ds-port/tools/build_deps.sh [libxml2|protobuf|protoc|dswifi]...   (default: all)
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DEPS=$ROOT/ds-port/deps
INC=$ROOT/ds-port/include
mkdir -p "$DEPS"
cd "$DEPS"

export BLOCKSDS=${BLOCKSDS:-/opt/blocksds/core}
export WONDERFUL_TOOLCHAIN=${WONDERFUL_TOOLCHAIN:-/opt/wonderful}
T=$WONDERFUL_TOOLCHAIN/toolchain/gcc-arm-none-eabi/bin
ARCH="-mthumb -mcpu=arm946e-s+nofp -specs=$BLOCKSDS/sys/crts/ds_arm9.specs -D__NDS__ -D__BLOCKSDS__ -DARM9"
OPT="-Os -ffunction-sections -fdata-sections"

LIBXML_VER=2.13.8
PB_VER=3.21.12
DSWIFI_VER=2.0.2

fetch() { # url file
    [ -f "$2" ] && return 0
    curl -fsSL --retry 3 --retry-all-errors -o "$2.part" "$1"
    mv "$2.part" "$2"
}

build_libxml2() {
    fetch https://download.gnome.org/sources/libxml2/2.13/libxml2-$LIBXML_VER.tar.xz libxml2-$LIBXML_VER.tar.xz
    [ -d libxml2-$LIBXML_VER ] || tar xf libxml2-$LIBXML_VER.tar.xz
    cd libxml2-$LIBXML_VER
    ./configure --host=arm-none-eabi --prefix="$DEPS/libxml2-arm9" \
        CC=$T/arm-none-eabi-gcc AR=$T/arm-none-eabi-ar RANLIB=$T/arm-none-eabi-ranlib \
        CFLAGS="$ARCH $OPT -isystem $BLOCKSDS/libs/libnds/include" \
        LDFLAGS="-L$BLOCKSDS/libs/libnds/lib" LIBS="-Wl,--start-group -lnds9 -lc -Wl,--end-group" \
        --disable-shared --enable-static --without-threads --without-thread-alloc \
        --without-http --without-ftp --without-iconv --without-icu --without-zlib --without-lzma \
        --without-python --without-modules --without-readline --without-history \
        --without-catalog --without-debug > configure.log 2>&1
    make -j"$(nproc)" libxml2.la > build.log 2>&1
    make install-libLTLIBRARIES > /dev/null 2>&1
    make -C include install > /dev/null 2>&1
    cd "$DEPS"
    echo "libxml2: $(ls -la libxml2-arm9/lib/libxml2.a | awk '{print $5}') bytes"
}

fetch_protobuf() {
    fetch https://github.com/protocolbuffers/protobuf/releases/download/v21.12/protobuf-cpp-$PB_VER.tar.gz protobuf-cpp-$PB_VER.tar.gz
    [ -d protobuf-$PB_VER ] || tar xzf protobuf-cpp-$PB_VER.tar.gz
}

build_protobuf() {
    fetch_protobuf
    OUT=$DEPS/protobuf-arm9
    mkdir -p "$OUT"
    cd protobuf-$PB_VER
    # uint32_t is unsigned long on arm-none-eabi, so field_aux(0u) is ambiguous
    # between field_aux(uint32_t) and field_aux(const FieldEntry*) (0u is a null
    # pointer constant)
    sed -i 's/table->field_aux(0u)/table->field_aux(uint32_t{0})/' \
        src/google/protobuf/generated_message_tctable_lite.cc
    # int32_t is long there too, so Reflection's RepeatedField accessors exist
    # for long but not for int, which repeated enum fields use (wire_format.cc)
    grep -q 'NDS: int' src/google/protobuf/message.h || {
        sed -i 's|^DECLARE_GET_REPEATED_FIELD(bool)$|&\n#ifdef __NDS__  // NDS: int is not int32_t\nDECLARE_GET_REPEATED_FIELD(int)\n#endif|' \
            src/google/protobuf/message.h
        sed -i 's|^HANDLE_TYPE(bool, FieldDescriptor::CPPTYPE_BOOL, -1);$|&\n#ifdef __NDS__  // NDS: int is not int32_t; enums\nHANDLE_TYPE(int, FieldDescriptor::CPPTYPE_INT32, -1);\n#endif|' \
            src/google/protobuf/generated_message_reflection.cc
    }
    FLAGS="-std=gnu++17 $ARCH $OPT -w -Isrc -isystem $INC/compat -DHAVE_ZLIB=0 \
           -DGOOGLE_PROTOBUF_NO_THREADLOCAL -include $INC/nds_mutex.h -include pthread.h"
    # (protobuf's ThreadLocalStorage expects <mutex> to have pulled in pthread.h)
    SRCS=$(sed -n 's,.*\${protobuf_SOURCE_DIR}/\(src/google/protobuf/[^ )]*\.cc\).*,\1,p' \
           cmake/libprotobuf-lite.cmake cmake/libprotobuf.cmake | sort -u)
    n=0; fail=0
    for s in $SRCS; do
        n=$((n + 1)); o=$OUT/$(echo "$s" | tr / _).o
        if ! $T/arm-none-eabi-g++ $FLAGS -c "$s" -o "$o" 2> "$o.err"; then
            fail=$((fail + 1)); echo "  FAIL $s: $(grep -m1 error "$o.err")"
        fi
    done
    rm -f "$OUT/libprotobuf.a" "$OUT"/*.o.err.ok
    find "$OUT" -name '*.err' -empty -delete
    $T/arm-none-eabi-ar rcs "$OUT/libprotobuf.a" "$OUT"/*.o
    cd "$DEPS"
    echo "protobuf: $((n - fail))/$n files"
}

build_protoc() {
    fetch_protobuf
    cmake -S protobuf-$PB_VER/cmake -B protoc-host -DCMAKE_BUILD_TYPE=Release \
          -Dprotobuf_BUILD_TESTS=OFF -Dprotobuf_WITH_ZLIB=OFF -DCMAKE_CXX_STANDARD=17 > /dev/null
    cmake --build protoc-host --target protoc -j"$(nproc)" > /dev/null
    echo "protoc: $(protoc-host/protoc --version)"
}

build_boost() {
    # header-only use (shared_ptr, lexical_cast, tuple, ...): link the host's headers
    mkdir -p boost-include
    ln -sfn /usr/include/boost boost-include/boost
    echo "boost: $(grep -m1 'define BOOST_LIB_VERSION' boost-include/boost/version.hpp)"
}

build_dswifi() {
    # ARM9 library only; the ARM7 side is part of BlocksDS' prebuilt core
    [ -d dswifi-src ] || git clone -q --depth 1 -b v$DSWIFI_VER-blocks https://codeberg.org/blocksds/dswifi.git dswifi-src
    git -C dswifi-src checkout -q -f v$DSWIFI_VER-blocks
    git -C dswifi-src apply "$ROOT/ds-port/patches/dswifi-$DSWIFI_VER-threads.patch"
    git -C dswifi-src apply "$ROOT/ds-port/patches/dswifi-$DSWIFI_VER-count.patch"
    make -C dswifi-src -f Makefile.arm9 ENABLE_LWIP=1 -j"$(nproc)" > dswifi-build.log 2>&1
    rm -rf dswifi && mkdir -p dswifi/lib
    cp -r dswifi-src/include dswifi/
    cp dswifi-src/lib/libdswifi9.a dswifi/lib/
    echo "dswifi: $(ls -la dswifi/lib/libdswifi9.a | awk '{print $5}') bytes"
}

[ $# -gt 0 ] || set -- boost libxml2 protobuf protoc dswifi
for what in "$@"; do
    "build_$what"
done

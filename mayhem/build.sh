#!/usr/bin/env bash
#
# mayhem/build.sh — build the dhewm3 fuzz harnesses and the idlib self-test.
#
# The full engine can't start without the proprietary Doom 3 game data (and needs GL/AL/SDL), so,
# like the engine's own CMake `idlib` target, we compile idlib plus the individual framework/
# renderer sources that parse untrusted data straight from neo/, and link each harness in
# mayhem/harnesses/ against them and a stub idCommon/idFileSystem (mayhem/harnesses/fuzz_env.cpp).
# Flags mirror neo/CMakeLists.txt (D3_IS_BIG_ENDIAN, D3_OSTYPE, -fno-strict-aliasing, ...); the only
# addition is -DUSE_LIBC_MALLOC=1 for the fuzz build so ASan sees id's heap allocations (the default
# small/medium block heap would hide overflows inside its pools).
#
# Outputs: /mayhem/fuzz_<name> (libFuzzer), /mayhem/fuzz_<name>-standalone (run-once reproducer),
#          build-test/idlib_selftest (normal flags; run by mayhem/test.sh).
# Build trees build-fuzz/ and build-test/ are covered by upstream's `/build*` .gitignore entry.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
N="$SRC/neo"

IDLIB=(
  idlib/bv/Bounds.cpp idlib/bv/Frustum.cpp idlib/bv/Sphere.cpp idlib/bv/Box.cpp
  idlib/geometry/DrawVert.cpp idlib/geometry/Winding2D.cpp idlib/geometry/Surface_SweptSpline.cpp
  idlib/geometry/Winding.cpp idlib/geometry/Surface.cpp idlib/geometry/Surface_Patch.cpp
  idlib/geometry/TraceModel.cpp idlib/geometry/JointTransform.cpp
  idlib/hashing/CRC32.cpp idlib/hashing/MD4.cpp idlib/hashing/MD5.cpp
  idlib/math/Angles.cpp idlib/math/Lcp.cpp idlib/math/Math.cpp idlib/math/Matrix.cpp
  idlib/math/Ode.cpp idlib/math/Plane.cpp idlib/math/Pluecker.cpp idlib/math/Polynomial.cpp
  idlib/math/Quat.cpp idlib/math/Rotation.cpp idlib/math/Simd.cpp idlib/math/Simd_Generic.cpp
  idlib/math/Simd_AltiVec.cpp idlib/math/Simd_MMX.cpp idlib/math/Simd_3DNow.cpp
  idlib/math/Simd_SSE.cpp idlib/math/Simd_SSE2.cpp idlib/math/Simd_SSE3.cpp idlib/math/Vector.cpp
  idlib/BitMsg.cpp idlib/LangDict.cpp idlib/Lexer.cpp idlib/Lib.cpp idlib/containers/HashIndex.cpp
  idlib/Dict.cpp idlib/Str.cpp idlib/Parser.cpp idlib/MapFile.cpp idlib/CmdArgs.cpp
  idlib/Token.cpp idlib/Base64.cpp idlib/Timer.cpp idlib/Heap.cpp
)
# Framework / renderer sources with untrusted-input parsers that compile without the engine.
EXTRA=(
  framework/File.cpp framework/minizip/unzip.cpp framework/Compressor.cpp
  framework/async/MsgChannel.cpp
  renderer/Model_ase.cpp renderer/Model_ma.cpp renderer/Model_lwo.cpp
  tools/compilers/aas/AASFile.cpp tools/compilers/aas/AASFile_sample.cpp tools/compilers/aas/AASFile_optimize.cpp
)
EXTRA_C=( framework/minizip/ioapi.c framework/miniz/miniz.c )

HARNESSES=( parser mapfile charset cmdargs ase ma lwo compressor langdict msgchannel aas )

DEFS=( -DD3_IS_BIG_ENDIAN=0 '-DD3_OSTYPE="linux"' -DD3_SIZEOFPTR=8 '-DD3_ARCH="x86_64"'
       -DIMGUI_DISABLE -fno-strict-aliasing -fno-math-errno -fno-trapping-math -w )

# make_config <dir>: neo/config.h from neo/config.h.in, as CMake's configure_file does.
make_config() {
  mkdir -p "$1/include"
  sed -e 's/@os@/linux/' -e 's/@cpu@/x86_64/' -e 's/@CMAKE_SHARED_LIBRARY_SUFFIX@/.so/' \
      -e 's|@libdir@|/usr/lib|' -e 's|@datadir@|/usr/share|' -e 's|^#cmakedefine \(.*\)|/* #undef \1 */|' \
      "$N/config.h.in" > "$1/include/config.h.tmp"
  cmp -s "$1/include/config.h.tmp" "$1/include/config.h" 2>/dev/null \
    && rm "$1/include/config.h.tmp" || mv "$1/include/config.h.tmp" "$1/include/config.h"
}

# compile_one <dir> <tool> <src>: one object, flags from $LIB_CFLAGS (exported for xargs).
compile_one() {
  local dir="$1" tool="$2" s="$3"
  local o="$dir/obj/${s%.*}.o"
  mkdir -p "$(dirname "$o")"
  # AASFile.cpp static_casts a declManager result to idDeclEntityDef (only in idAASSettings::FromDict,
  # the AAS compiler path); UBSan's vptr check needs that class's typeinfo, i.e. the whole decl
  # manager, so vptr alone is off for the AAS sources.
  local extra=""
  case "$s:$LIB_CFLAGS" in tools/compilers/aas/*undefined*) extra="-fno-sanitize=vptr" ;; esac
  if [ "$tool" = CXX ]; then
    $CXX -std=c++11 $LIB_CFLAGS $extra $DEFS_STR -I"$N" -I"$dir/include" -I/usr/include/SDL2 -c "$N/$s" -o "$o"
  else
    $CC $LIB_CFLAGS -w -I"$N" -I"$dir/include" -c "$N/$s" -o "$o"
  fi
}
export -f compile_one
export N
DEFS_STR='-DD3_IS_BIG_ENDIAN=0 -DD3_OSTYPE="linux" -DD3_SIZEOFPTR=8 -DD3_ARCH="x86_64" -DIMGUI_DISABLE -fno-strict-aliasing -fno-math-errno -fno-trapping-math -w'

# build_lib <dir> <cflags...>: compile IDLIB+EXTRA into <dir>/libdhewm.a (in parallel).
build_lib() {
  local dir="$1"; shift
  make_config "$dir"
  rm -f "$dir/libdhewm.a"
  {
    for s in "${IDLIB[@]}" "${EXTRA[@]}"; do echo "$dir CXX $s"; done
    for s in "${EXTRA_C[@]}"; do echo "$dir CC $s"; done
  } | LIB_CFLAGS="$*" DEFS_STR="$DEFS_STR" xargs -P "$MAYHEM_JOBS" -L1 bash -c 'compile_one "$0" "$1" "$2"'
  find "$dir/obj" -name '*.o' | sort | xargs ar rcs "$dir/libdhewm.a"
}

# 1) The project, sanitized + DWARF 3 + coverage, for the fuzzers.
F="$SRC/build-fuzz"
# UBSan relaxations (ASan and the rest of UBSan stay on and halting):
#  - float-cast-overflow: idMath::Ftol/FtoiFast cast floats to (unsigned) int everywhere by design;
#    it fires on nearly every numeric token and hides everything else.
#  - function: the LWO loader frees typed lists through a void(*)(void*) callback (lwListFree).
# Only added when UBSan is on, so an empty SANITIZER_FLAGS still builds.
UBSAN_RELAX=""
case "$SANITIZER_FLAGS" in *undefined*) UBSAN_RELAX="-fno-sanitize=float-cast-overflow,function" ;; esac
SANITIZER_FLAGS="$SANITIZER_FLAGS $UBSAN_RELAX"
FUZZ_CFLAGS="-O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -DUSE_LIBC_MALLOC=1"
build_lib "$F" $FUZZ_CFLAGS

# 2) Each harness twice: libFuzzer binary and standalone reproducer.
INC=( -I"$N" -I"$F/include" -I/usr/include/SDL2 -I"$SRC/mayhem/harnesses" )
$CXX -std=c++11 $FUZZ_CFLAGS "${DEFS[@]}" "${INC[@]}" -c "$SRC/mayhem/harnesses/fuzz_env.cpp" -o "$F/fuzz_env.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$F/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$F/standalone_main.o"
for h in "${HARNESSES[@]}"; do
  $CXX -std=c++11 $FUZZ_CFLAGS "${DEFS[@]}" "${INC[@]}" -c "$SRC/mayhem/harnesses/fuzz_$h.cpp" -o "$F/fuzz_$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$F/fuzz_$h.o" "$F/fuzz_env.o" "$F/lsan_off.o" \
      "$F/libdhewm.a" -lpthread -lm -o "$SRC/fuzz_$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$F/standalone_main.o" "$F/fuzz_$h.o" "$F/fuzz_env.o" "$F/lsan_off.o" \
      "$F/libdhewm.a" -lpthread -lm -o "$SRC/fuzz_$h-standalone"
done

# 3) The self-test (known-answer checks of the same parsers) with normal flags.
T="$SRC/build-test"
build_lib "$T" -O2 $COVERAGE_FLAGS
$CXX -std=c++11 -O2 $COVERAGE_FLAGS "${DEFS[@]}" -I"$N" -I"$T/include" -I/usr/include/SDL2 -I"$SRC/mayhem/harnesses" \
    "$SRC/mayhem/selftest/idlib_selftest.cpp" "$SRC/mayhem/harnesses/fuzz_env.cpp" "$T/libdhewm.a" \
    -lpthread -lm -o "$T/idlib_selftest"
echo "build.sh: done"

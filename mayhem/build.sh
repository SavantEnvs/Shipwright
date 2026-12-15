#!/usr/bin/env bash
# mayhem/build.sh — builds libultraship (Shipwright's resource/archive layer) twice:
#   build/mayhem-fuzz: ASan+UBSan + DWARF-3, with the fuzz harnesses and their -standalone reproducers
#                      (copied to /mayhem/fuzz_*)
#   build/mayhem-test: normal flags, libultraship's own gtest suite (lus_tests) for mayhem/test.sh
# Every dependency libultraship's CMake would download is pre-fetched under /opt/toolchains/deps
# (see mayhem/Dockerfile), so this runs offline and re-runs incrementally. build/ is gitignored upstream.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export CC CXX

cd "$SRC"
D=/opt/toolchains/deps
DEPS=(
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  -DFETCHCONTENT_SOURCE_DIR_IMGUI=$D/imgui-1.91.9b-docking/src
  -DFETCHCONTENT_SOURCE_DIR_THREADPOOL=$D/thread-pool-4.1.0/src
  -DFETCHCONTENT_SOURCE_DIR_PRISM=$D/prism-1de05445/src
  -DFETCHCONTENT_SOURCE_DIR_MONOCYPHER=$D/monocypher-0d85f98c/src
  -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-1.16.0/src
)
# libultraship file(DOWNLOAD)s stb_image.h into <build>/_deps/stb unless a copy with the pinned hash
# is already there: put the pre-fetched one in place first.
stage_stb() { mkdir -p "$1/_deps/stb"; cp -f "$D/stb-0bc88af4/src/stb_image.h" "$1/_deps/stb/stb_image.h"; }

# 1) Sanitized libultraship + harnesses.
FB=build/mayhem-fuzz
# SanCov on the project AND the harnesses (libFuzzer's -fsanitize=fuzzer is only a link flag below):
# without it the binaries iterate but report zero coverage, so Mayhem sees no edges.
: "${FUZZ_COV_FLAGS=-fsanitize=fuzzer-no-link}"
stage_stb "$FB"
"$CC" $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FB/standalone_main.o"
# LeakSanitizer off at build time (leaks are not what we fuzz for); linked into every fuzz + standalone binary.
"$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$FB/lsan_off.o"
cmake -S mayhem -B "$FB" -G Ninja "${DEPS[@]}" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="$SANITIZER_FLAGS $FUZZ_COV_FLAGS $DEBUG_FLAGS -O1" \
  -DCMAKE_CXX_FLAGS="$SANITIZER_FLAGS $FUZZ_COV_FLAGS $DEBUG_FLAGS -O1" \
  -DCMAKE_C_FLAGS_DEBUG="" -DCMAKE_CXX_FLAGS_DEBUG="" \
  -DFUZZ_ENGINE="$LIB_FUZZING_ENGINE" \
  -DSTANDALONE_MAIN_OBJ="$SRC/$FB/standalone_main.o" \
  -DLSAN_OFF_OBJ="$SRC/$FB/lsan_off.o" \
  -DFUZZ_OUT_DIR="$SRC"
cmake --build "$FB" -j"$MAYHEM_JOBS" --target fuzz_o2r fuzz_o2r-standalone fuzz_resource fuzz_resource-standalone fuzz_soh_resource fuzz_soh_resource-standalone

# 2) libultraship's unit tests, normal flags.
TB=build/mayhem-test
stage_stb "$TB"
cmake -S libultraship -B "$TB" -G Ninja "${DEPS[@]}" \
  -DCMAKE_BUILD_TYPE=Release -DLUS_BUILD_TESTS=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$TB" -j"$MAYHEM_JOBS" --target lus_tests

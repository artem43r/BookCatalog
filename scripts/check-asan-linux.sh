#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=${BOOKCATALOG_ASAN_BUILD_DIR:-"$ROOT/build-asan"}
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" \
    -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address -no-pie"
cmake --build "$BUILD" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ctest --test-dir "$BUILD" --output-on-failure
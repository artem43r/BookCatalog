#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=${BOOKCATALOG_LINUX_BUILD_DIR:-"$ROOT/build-linux"}
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
ctest --test-dir "$BUILD" --output-on-failure
cmake --install "$BUILD" --prefix "$ROOT/dist/linux"
test -x "$ROOT/dist/linux/bin/BookCatalog"
printf 'Run: %s\n' "$ROOT/dist/linux/bin/BookCatalog"
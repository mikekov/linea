#!/bin/bash
# Configure (if needed) and run the test suite.
#
# Usage:
#   ./test.sh                   # Debug build in build/
#   ./test.sh -r                # Release build in build-release/
#   ./test.sh -a                # Debug + AddressSanitizer build in build-asan/
#   ./test.sh -r -a             # Release + ASan build in build-release-asan/
#   ./test.sh -j4               # build with 4 parallel jobs
#   ./test.sh -- -R xml         # extra args after -- are passed to ctest
#                               # e.g. ./test.sh -- -R xml --output-on-failure
#
# Tests are built with the 'tests' target and run via ctest. To run a single
# test binary directly: ./build/bin/<test-name> --gtest_filter=Suite.Case

ROOT_DIR=$(cd "$(dirname "$0")" && pwd)
RELEASE=0
ASAN=0
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || echo 8)
CONFIGURE_FLAGS=()

while getopts "raj:" opt; do
    case $opt in
        r) RELEASE=1; CONFIGURE_FLAGS+=(-r) ;;
        a) ASAN=1; CONFIGURE_FLAGS+=(-a) ;;
        j) JOBS="$OPTARG" ;;
        *) echo "Usage: $0 [-r] [-a] [-j jobs] [-- <ctest args>]" >&2; exit 1 ;;
    esac
done
shift $((OPTIND - 1))
if [ "$1" = "--" ]; then
    shift
fi
CTEST_ARGS=("$@")

# Keep build directory selection in sync with configure.sh.
BUILD_DIR="$ROOT_DIR/build"
if [ "$RELEASE" = 1 ]; then
    BUILD_DIR="$ROOT_DIR/build-release"
fi
if [ "$ASAN" = 1 ]; then
    BUILD_DIR="$BUILD_DIR-asan"
fi

# Configure only when the build directory does not exist yet; incremental
# runs rely on the build system regenerating itself after CMake edits.
if [ ! -f "$BUILD_DIR/CMakeCache.txt" ]; then
    "$ROOT_DIR/configure.sh" "${CONFIGURE_FLAGS[@]}" || exit 1
fi

cmake --build "$BUILD_DIR" --target tests -j "$JOBS" || exit 1
ctest --test-dir "$BUILD_DIR" --output-on-failure "${CTEST_ARGS[@]}"

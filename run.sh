#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-$SCRIPT_DIR/build}"
BINARY="$BUILD_DIR/latex-live-editor"
LOCAL_POPPLER_PREFIX="$SCRIPT_DIR/.deps/poppler-qt6"

if [[ -d "$LOCAL_POPPLER_PREFIX" ]]; then
    export POPPLER_QT6_ROOT="$LOCAL_POPPLER_PREFIX"
    export LD_LIBRARY_PATH="$LOCAL_POPPLER_PREFIX/lib64:$LOCAL_POPPLER_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

LOCAL_TECTONIC="$SCRIPT_DIR/.deps/bin/tectonic"
if [[ -x "$LOCAL_TECTONIC" ]]; then
    export LATEX_LIVE_ENGINE="${LATEX_LIVE_ENGINE:-tectonic}"
    export LATEX_LIVE_PROGRAM="${LATEX_LIVE_PROGRAM:-$LOCAL_TECTONIC}"
fi

if [[ -z "${VCPKG_ROOT:-}" && ! -d "$LOCAL_POPPLER_PREFIX" && -d "$HOME/vcpkg" ]]; then
    VCPKG_ROOT="$HOME/vcpkg"
fi

CMAKE_ARGS=()
if [[ -n "${VCPKG_ROOT:-}" && -f "$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" ]]; then
    CMAKE_ARGS+=("-DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake")
    if [[ "$(uname -s)" == "MINGW"* || "$(uname -s)" == "MSYS"* ]]; then
        CMAKE_ARGS+=("-DVCPKG_TARGET_TRIPLET=x64-windows")
    fi
else
    CMAKE_ARGS+=("-DCMAKE_TOOLCHAIN_FILE=")
fi

if [[ "$(uname -s)" == "Darwin" ]] && command -v brew >/dev/null 2>&1; then
    if [[ -z "${CMAKE_PREFIX_PATH:-}" ]]; then
        CMAKE_PREFIX_PATH="$(brew --prefix qt@6);$(brew --prefix poppler)"
        export CMAKE_PREFIX_PATH
    fi
fi

cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" "${CMAKE_ARGS[@]}"

cmake --build "$BUILD_DIR" --parallel
exec "$BINARY" "$@"

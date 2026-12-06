#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ROM_ARG="${1:-}"
if [[ -z "$ROM_ARG" ]]; then
    echo "Usage: $0 /path/to/Summer-Carnival-92-Recca-Japan.nes" >&2
    exit 2
fi
if [[ ! -f "$ROM_ARG" ]]; then
    echo "ROM not found: $ROM_ARG" >&2
    exit 2
fi
ROM="$(realpath "$ROM_ARG")"

: "${DEVKITPRO:=/opt/devkitpro}"
if [[ ! -f "$DEVKITPRO/cmake/Switch.cmake" ]]; then
    echo "devkitPro Switch toolchain not found: $DEVKITPRO/cmake/Switch.cmake" >&2
    exit 2
fi
if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake is required." >&2
    exit 2
fi

JOBS="${JOBS:-2}"
HOST_BUILD="$ROOT/build-host"
SWITCH_BUILD="$ROOT/build-switch"
HOST_COMPILER="$HOST_BUILD/NESRecomp"

echo "== Build native NESRecomp host compiler =="
cmake -S "$ROOT/framework/recompiler" -B "$HOST_BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$HOST_BUILD" --parallel "$JOBS"
if [[ ! -x "$HOST_COMPILER" ]]; then
    echo "Host compiler was not produced at $HOST_COMPILER" >&2
    exit 1
fi

echo "== Configure ReccaNX using the supplied ROM =="
cmake -S "$ROOT" -B "$SWITCH_BUILD" \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DNESRECOMP_ROM="$ROM" \
    -DNESRECOMP_HOST_COMPILER="$HOST_COMPILER" \
    -DNESRECOMP_RECOMP_UI=OFF \
    -DNRO_NAME="ReccaNX" \
    -DNRO_AUTHOR="SodaSoba1" \
    -DNRO_VERSION="${NRO_VERSION:-0.1-nx}"

echo "== Build NRO =="
cmake --build "$SWITCH_BUILD" --target recca_nro --parallel "$JOBS"

echo
echo "Built: $SWITCH_BUILD/recca.nro"
echo "Copy the NRO to sdmc:/switch/ReccaNX/recca.nro"
echo "Copy your own matching ROM to sdmc:/switch/ReccaNX/recca.nes"

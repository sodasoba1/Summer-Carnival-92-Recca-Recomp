#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROM_ARG="${1:-}"
if [[ -z "$ROM_ARG" || ! -f "$ROM_ARG" ]]; then
    echo "Usage: $0 /path/to/Summer-Carnival-92-Recca-Japan.nes" >&2
    exit 2
fi
ROM="$(realpath "$ROM_ARG")"

: "${DEVKITPRO:=/opt/devkitpro}"
export DEVKITPRO
TOOLCHAIN="$DEVKITPRO/cmake/Switch.cmake"
if [[ ! -f "$TOOLCHAIN" ]]; then
    echo "devkitPro Switch toolchain not found: $TOOLCHAIN" >&2
    exit 2
fi
for tool in cmake "$DEVKITPRO/tools/bin/elf2nro" "$DEVKITPRO/tools/bin/nacptool" "$DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-pkg-config"; do
    if ! command -v "$tool" >/dev/null 2>&1 && [[ ! -x "$tool" ]]; then
        echo "Required build tool not found: $tool" >&2
        exit 2
    fi
done

# deko3d video is optional: CMake falls back to SDL video when either part is
# missing (dkp-pacman -S deko3d uam).
if [[ ! -x "$DEVKITPRO/tools/bin/uam" ]] && ! command -v uam >/dev/null 2>&1; then
    echo "note: uam not found; building without deko3d video (install uam)" >&2
fi
if [[ ! -f "$DEVKITPRO/libnx/lib/libdeko3d.a" ]]; then
    echo "note: deko3d not found; building without deko3d video (install deko3d)" >&2
fi

# The generator is a host executable. devkitPro shell setup may export CC to
# aarch64-none-elf-gcc, so choose an explicit native compiler for this stage.
HOST_CC="${HOST_CC:-}"
if [[ -z "$HOST_CC" ]]; then
    for candidate in cc gcc clang; do
        if command -v "$candidate" >/dev/null 2>&1; then HOST_CC="$(command -v "$candidate")"; break; fi
    done
fi
if [[ -z "$HOST_CC" ]]; then
    echo "No native C compiler found. Set HOST_CC to a host compiler (not aarch64-none-elf-gcc)." >&2
    exit 2
fi

JOBS="${JOBS:-2}"
HOST_BUILD="$ROOT/build-host"
SWITCH_BUILD="$ROOT/build-switch"

echo "== Build native NESRecomp host compiler with $HOST_CC =="
(
    # switchvars.sh exports target CFLAGS/CPPFLAGS/LDFLAGS; do not leak
    # those AArch64 options into the native host compiler build.
    unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS
    cmake -S "$ROOT/framework/recompiler" -B "$HOST_BUILD" \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$HOST_CC"
    cmake --build "$HOST_BUILD" --parallel "$JOBS"
)

if [[ -x "$HOST_BUILD/NESRecomp" ]]; then
    HOST_COMPILER="$HOST_BUILD/NESRecomp"
elif [[ -x "$HOST_BUILD/NESRecomp.exe" ]]; then
    HOST_COMPILER="$HOST_BUILD/NESRecomp.exe"
else
    echo "Host compiler was not produced in $HOST_BUILD" >&2
    exit 1
fi

echo "== Configure ReccaNX with the supplied ROM =="
cmake -S "$ROOT" -B "$SWITCH_BUILD" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
    -DCMAKE_BUILD_TYPE=Release \
    -DNESRECOMP_ROM="$ROM" \
    -DNESRECOMP_HOST_COMPILER="$HOST_COMPILER" \
    -DRECCA_DEKO3D="${RECCA_DEKO3D:-ON}" \
    -DNRO_NAME="ReccaNX" \
    -DNRO_AUTHOR="SodaSoba1" \
    -DNRO_VERSION="${NRO_VERSION:-0.1-nx}"

echo "== Build NRO =="
cmake --build "$SWITCH_BUILD" --target recca_nro --parallel "$JOBS"

echo
echo "Built: $SWITCH_BUILD/recca.nro"
echo "Copy the NRO to sdmc:/switch/ReccaNX/recca.nro"
echo "Copy your own matching ROM to sdmc:/switch/ReccaNX/recca.nes"

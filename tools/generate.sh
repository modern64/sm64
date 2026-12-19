#!/usr/bin/env bash
# Generates the recompiled game code from your own ROM.
#
#   tools/generate.sh [path/to/sm64.us.z64]
#
# 1. Builds the decomp (needs the ROM for asset extraction) to get a
#    matching ELF with full symbols.
# 2. Builds the host tools N64Recomp and RSPRecomp.
# 3. Recompiles the game code into RecompiledFuncs/ and the audio
#    microcode into rsp/aspMain.cpp.
#
# The output is plain C/C++ that doesn't depend on the platform, so it can
# be generated once on the host and then cross-compiled for any target.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_BUILD="$ROOT/build-tools"
US_SHA1="9bef1128717f958171a4afac3ed78ee2bb4e86ce"
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

die() { echo "error: $*" >&2; exit 1; }

# --- ROM ---------------------------------------------------------------------
BASEROM="$ROOT/decomp/baserom.us.z64"
if [[ $# -ge 1 ]]; then
    [[ -f "$1" ]] || die "ROM not found: $1"
    cp -f "$1" "$BASEROM"
fi
[[ -f "$BASEROM" ]] || die "no ROM given. Usage: tools/generate.sh path/to/sm64.us.z64"

sha1="$(sha1sum "$BASEROM" | cut -d' ' -f1)"
[[ "$sha1" == "$US_SHA1" ]] || die "ROM is not Super Mario 64 (US) in .z64 (big-endian) format (sha1 $sha1)"

# --- Decomp ELF --------------------------------------------------------------
echo "==> Building decomp (US)"
make -C "$ROOT/decomp" VERSION=us -j"$JOBS"

# --- Host tools --------------------------------------------------------------
echo "==> Building N64Recomp and RSPRecomp"
cmake -S "$ROOT/lib/N64ModernRuntime/N64Recomp" -B "$TOOLS_BUILD" \
    -DCMAKE_BUILD_TYPE=Release ${CMAKE_GENERATOR:+-G "$CMAKE_GENERATOR"} > /dev/null
cmake --build "$TOOLS_BUILD" --target N64RecompCLI RSPRecomp -j"$JOBS"

# --- Recompile ---------------------------------------------------------------
echo "==> Recompiling game code"
cd "$ROOT"
# Start clean so files from an earlier run with different splits don't linger.
rm -rf RecompiledFuncs
mkdir -p RecompiledFuncs rsp
"$TOOLS_BUILD/N64Recomp" sm64.us.toml

echo "==> Recompiling audio microcode"
"$TOOLS_BUILD/RSPRecomp" aspMain.us.toml

echo "==> Done. Now build the port:"
echo "    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release"
echo "    cmake --build build"

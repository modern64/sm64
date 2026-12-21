#!/usr/bin/env bash
# Builds the Super Mario 64 port and installs it for Modern64.
#
#   ./install.sh path/to/sm64.z64 [...]  # install, or add a version
#   ./install.sh                         # rebuild/reinstall (reuses the ROMs)
#
# Give one or more ROMs: Super Mario 64 US, Japan or Europe (.z64). The game is
# built with every version you've given, and plays the last one given unless
# told otherwise (./play.sh --version us|jp|eu).
#
# Installs to ~/.local/share/modern64/sm64/ ($XDG_DATA_HOME/modern64/sm64 if
# set). That folder is also the game's data folder, so it holds:
#   sm64                    the game
#   play.sh                 launcher (or run ./play.sh from this repository)
#   sm64.n64.<version>.z64  your ROMs, as the game stores them
#   saves/                  save data, one file per version
#
# You supply the ROMs: they're used to generate the recompiled code (see
# tools/generate.sh) and are never committed or redistributed.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INSTALL_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/modern64/sm64"
BUILD_DIR="$ROOT/build"
VERSIONS=(us jp eu)

die() { echo "error: $*" >&2; exit 1; }
step() { echo; echo "==> $*"; }
have() { command -v "$1" >/dev/null 2>&1; }

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    sed -n '2,19p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit 0
fi

# --- Requirements -------------------------------------------------------------
missing=()
for tool in git make cmake python3; do
    have "$tool" || missing+=("$tool")
done
have cc || have gcc || have clang || missing+=("a C/C++ compiler (clang or gcc)")
have mips64-elf-nm || have mips-linux-gnu-nm || have mips64-linux-gnu-nm ||
    missing+=("MIPS binutils (mips64-elf or mips-linux-gnu)")
[[ ${#missing[@]} -eq 0 ]] || die "missing requirements: ${missing[*]} (see README.md)"

# Make the ROM paths absolute: the rest runs from the repository.
roms=()
for rom in "$@"; do
    [[ -f "$rom" ]] || die "ROM not found: $rom"
    roms+=("$(cd "$(dirname "$rom")" && pwd)/$(basename "$rom")")
done
set -- ${roms[@]+"${roms[@]}"}
if [[ $# -eq 0 ]] && ! compgen -G "$ROOT/decomp/baserom.*.z64" > /dev/null; then
    die "no ROM given. Usage: ./install.sh path/to/sm64.z64 [...]"
fi

cd "$ROOT"

# --- Submodules ---------------------------------------------------------------
if [[ ! -f lib/N64ModernRuntime/CMakeLists.txt || ! -f lib/rt64/CMakeLists.txt ]]; then
    step "Fetching submodules"
    git submodule update --init --recursive
fi

# --- Generate the recompiled code (checks the ROM) -----------------------------
step "Generating recompiled code"
tools/generate.sh "$@"

# --- Build ----------------------------------------------------------------------
step "Building the port"
if [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    args=(-DCMAKE_BUILD_TYPE=Release)
    have ninja && args+=(-G Ninja)
    have clang && have clang++ && args+=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++)
    cmake -S "$ROOT" -B "$BUILD_DIR" "${args[@]}"
fi
cmake --build "$BUILD_DIR" --parallel

# --- Install ----------------------------------------------------------------------
step "Installing to $INSTALL_DIR"
cmake --install "$BUILD_DIR" --prefix "$INSTALL_DIR" --component sm64 --strip
# generate.sh has verified the ROMs (as decomp/baserom.<version>.z64); store
# them where the game looks for them, so it starts without needing --rom. The
# file name must match recomp::GameEntry::stored_filename(): the game id plus
# ".z64". The game plays the ROM stored last, so store the ROMs given now
# last, in the order given.
store_rom() {
    install -m 644 "$ROOT/decomp/baserom.$1.z64" "$INSTALL_DIR/sm64.n64.$1.z64"
}
for v in "${VERSIONS[@]}"; do
    if [[ -f "decomp/baserom.$v.z64" && -d "RecompiledFuncs/$v" ]] &&
       ! cmp -s "decomp/baserom.$v.z64" "$INSTALL_DIR/sm64.n64.$v.z64"; then
        store_rom "$v"
    fi
done
for rom in "$@"; do
    for v in "${VERSIONS[@]}"; do
        if cmp -s "$rom" "decomp/baserom.$v.z64"; then
            store_rom "$v"
        fi
    done
done

echo
echo "Installed. Play with:"
echo "    ./play.sh"
echo "or  $INSTALL_DIR/play.sh"

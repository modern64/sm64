#!/usr/bin/env bash
# Generates the recompiled game code from your own ROM(s).
#
#   tools/generate.sh [ROM...]
#
# Each ROM can be Super Mario 64 US, Japan or Europe (.z64, big-endian); its
# version is recognised from its checksum. With no ROMs given, regenerates
# every version whose ROM was given before (decomp/baserom.<version>.z64).
#
# For each version:
# 1. Builds the decomp (needs the ROM for asset extraction) to get a
#    matching ELF with full symbols.
# 2. Recompiles the game code (plus the static functions listed in the
#    decomp's .mdebug) into RecompiledFuncs/<version>/.
# Then recompiles the audio microcode, which every version shares, into
# rsp/aspMain.cpp.
#
# The output is plain C/C++ that doesn't depend on the platform, so it can
# be generated once on the host and then cross-compiled for any target.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_BUILD="$ROOT/build-tools"
# Versions the port supports, as named by the decomp (VERSION=...).
VERSIONS=(us jp eu)
NM="$(command -v mips64-elf-nm || command -v mips-linux-gnu-nm || command -v mips64-linux-gnu-nm || true)"
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

die() { echo "error: $*" >&2; exit 1; }

[[ -n "$NM" ]] || die "no MIPS binutils found (mips64-elf-nm / mips-linux-gnu-nm)"

# Prints the decomp version (us, jp, eu, ...) a ROM is, from the checksums in
# decomp/sm64.<version>.sha1, or nothing if it isn't a known SM64 ROM.
rom_version() {
    local sha1 file
    sha1="$(sha1sum "$1" | cut -d' ' -f1)"
    for file in "$ROOT"/decomp/sm64.*.sha1; do
        if [[ "$(cut -d' ' -f1 "$file")" == "$sha1" ]]; then
            basename "$file" .sha1 | cut -d. -f2
            return
        fi
    done
}

supported() {
    local v
    for v in "${VERSIONS[@]}"; do [[ "$v" == "$1" ]] && return 0; done
    return 1
}

# --- ROMs --------------------------------------------------------------------
selected=()
for rom in "$@"; do
    [[ -f "$rom" ]] || die "ROM not found: $rom"
    version="$(rom_version "$rom")"
    [[ -n "$version" ]] ||
        die "$rom is not Super Mario 64 (US, Japan or Europe) in .z64 (big-endian) format"
    supported "$version" ||
        die "$rom is Super Mario 64 ($version), which isn't supported yet (US, Japan and Europe are)"
    baserom="$ROOT/decomp/baserom.$version.z64"
    if [[ ! "$rom" -ef "$baserom" ]]; then
        # Replace rather than write through: baserom may be a link to your file.
        rm -f "$baserom"
        cp "$rom" "$baserom"
    fi
    selected+=("$version")
done
if [[ ${#selected[@]} -eq 0 ]]; then
    for v in "${VERSIONS[@]}"; do
        [[ -f "$ROOT/decomp/baserom.$v.z64" ]] && selected+=("$v")
    done
    [[ ${#selected[@]} -gt 0 ]] || die "no ROM given. Usage: tools/generate.sh path/to/sm64.z64 [...]"
fi
# Drop duplicates, keeping the order given.
readarray -t selected < <(printf '%s\n' "${selected[@]}" | awk '!seen[$0]++')

for v in "${selected[@]}"; do
    [[ "$(rom_version "$ROOT/decomp/baserom.$v.z64")" == "$v" ]] ||
        die "decomp/baserom.$v.z64 is not Super Mario 64 ($v); give the ROM again"
done

# --- Host tools --------------------------------------------------------------
echo "==> Building N64Recomp and RSPRecomp"
cmake -S "$ROOT/lib/N64ModernRuntime/N64Recomp" -B "$TOOLS_BUILD" \
    -DCMAKE_BUILD_TYPE=Release ${CMAKE_GENERATOR:+-G "$CMAKE_GENERATOR"} > /dev/null
cmake --build "$TOOLS_BUILD" --target N64RecompCLI RSPRecomp -j"$JOBS"

cd "$ROOT"
# Files from before RecompiledFuncs/ had a folder per version.
find RecompiledFuncs -maxdepth 1 -type f -delete 2>/dev/null || true

for v in "${selected[@]}"; do
    elf="decomp/build/$v/sm64.$v.elf"
    out="RecompiledFuncs/$v"

    # --- Decomp ELF ----------------------------------------------------------
    echo "==> Building decomp ($v)"
    make -C "$ROOT/decomp" VERSION="$v" -j"$JOBS"

    # --- Recompile -----------------------------------------------------------
    echo "==> Recompiling game code ($v)"
    # Start clean so files from an earlier run with different splits don't linger.
    rm -rf "$out"
    mkdir -p "$out"
    # Add the static functions (only recorded in .mdebug) to the config.
    python3 tools/mdebug_static_funcs.py "$elf" > "$TOOLS_BUILD/static_funcs.$v.toml"
    awk -v funcs="$TOOLS_BUILD/static_funcs.$v.toml" '
        /^\[patches\]/ && !done { while ((getline line < funcs) > 0) print line; print ""; done = 1 }
        { print }
    ' "sm64.$v.toml" > "sm64.$v.generated.toml"
    # Hooks for the widescreen fixes (src/game/widescreen.cpp), each at the
    # start of a function. Their addresses differ between versions, so they're
    # added here rather than in sm64.<version>.toml.
    func_addr() {
        local addr
        addr="$("$NM" "$elf" | awk -v s="$1" '$3 == s && ($2 == "T" || $2 == "t") { print $1; exit }')"
        if [[ -z "$addr" ]]; then
            # Static functions are only in .mdebug.
            addr="$(grep -o "name = \"$1\", .*vram = 0x[0-9A-Fa-f]*" "$TOOLS_BUILD/static_funcs.$v.toml" |
                sed 's/.*vram = 0x//')"
        fi
        [[ -n "$addr" ]] || die "$1 not found in the $v ELF"
        echo "$addr"
    }
    hook() { # function, C code
        printf '\n[[patches.hook]]\nfunc = "%s"\nbefore_vram = 0x%s\ntext = "%s"\n' "$1" "$(func_addr "$1")" "$2"
    }
    {
        hook render_game 'void sm64_widescreen_clear(uint8_t* rdram, recomp_context* ctx); sm64_widescreen_clear(rdram, ctx);'
        hook draw_skybox_tile_grid 'int sm64_widescreen_skybox_grid(uint8_t* rdram, recomp_context* ctx); if (sm64_widescreen_skybox_grid(rdram, ctx)) return;'
        hook obj_is_in_view 'int sm64_widescreen_obj_is_in_view(uint8_t* rdram, recomp_context* ctx); if (sm64_widescreen_obj_is_in_view(rdram, ctx)) return;'
    } >> "sm64.$v.generated.toml"
    "$TOOLS_BUILD/N64Recomp" "sm64.$v.generated.toml"

    # Every version's code goes into one program, but N64Recomp names functions
    # after the game's symbols, which are the same in every version. This header
    # gives this version's names a prefix (sm64_us_...). It covers the functions
    # the code defines and the ones it calls that the port provides; libultra
    # functions (*_recomp, provided by the runtime) are shared and keep their names.
    {
        echo "// Generated by tools/generate.sh: prefixes this version's function names"
        echo "// so that every version can be linked into one program."
        echo "#pragma once"
        {
            grep -ho '^RECOMP_FUNC void [A-Za-z0-9_]*' "$out"/*.c | awk '{ print $3 }'
            grep -hoE '\b[A-Za-z_][A-Za-z0-9_]*\(rdram, ctx\)' "$out"/*.c |
                sed 's/(rdram, ctx)$//' | grep -v '_recomp$'
            # Defined in lookup.cpp.
            echo get_entrypoint_address
            echo get_rom_name
        } | sort -u | awk -v prefix="sm64_${v}_" '{ print "#define " $1 " " prefix $1 }'
    } > "$out/sm64_names.h"

    # Addresses of game symbols the port's C++ code needs (src/game/), for
    # those this version has (gRefreshRate and D_EU_802298D0 are Europe's).
    # The widescreen fixes use sSkyBoxInfo and gCurGraphNodeCamFrustum.
    {
        echo "// Generated by tools/generate.sh from the decomp ELF."
        echo "#pragma once"
        for sym in gAudioFrameCount gRefreshRate D_EU_802298D0 sSkyBoxInfo gCurGraphNodeCamFrustum; do
            addr="$("$NM" "$elf" | awk -v s="$sym" '$3 == s { print $1 }')"
            if [[ -n "$addr" ]]; then
                echo "#define SM64_SYM_${sym} 0x${addr}u"
            fi
        done
    } > "$out/sm64_symbols.h"
done

echo "==> Recompiling audio microcode"
sed "s|decomp/build/us/|decomp/build/${selected[0]}/|" aspMain.toml > aspMain.generated.toml
mkdir -p rsp
"$TOOLS_BUILD/RSPRecomp" aspMain.generated.toml

echo "==> Done ($(IFS=,; echo "${selected[*]}")). Now build the port:"
echo "    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release"
echo "    cmake --build build"

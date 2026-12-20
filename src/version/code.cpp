// One game version's recompiled code, as the rest of the port sees it.
//
// Built once per version (see CMakeLists.txt) with SM64_VERSION set to us, jp
// or eu and that version's RecompiledFuncs/<version>/ on the include path.
// Defines sm64::code_<version>, which registers the code sections N64Recomp
// produced with the runtime, so it can find recompiled functions by address
// (function pointers, jump tables).

#include "librecomp/overlays.hpp"
#include "librecomp/sections.h"
#include "recomp.h"

#include "sm64_version.h"

// Everything below uses this version's prefixed names (sm64_us_...).
#include "sm64_names.h"
#include "recomp_overlays.inl"

gpr get_entrypoint_address(); // RecompiledFuncs/<version>/lookup.cpp
extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);

#define SM64_CONCAT_(a, b) a##b
#define SM64_CONCAT(a, b) SM64_CONCAT_(a, b)

namespace {
    // The runtime loads the boot segment from this ROM address (see init() in librecomp).
    constexpr uint32_t boot_rom = 0x1000;
    constexpr uint32_t boot_size = 1024 * 1024;

    void register_overlays() {
        recomp::overlays::overlay_section_table_data_t sections{
            .code_sections = section_table,
            .num_code_sections = ARRLEN(section_table),
            .total_num_sections = num_sections,
        };

        recomp::overlays::overlays_by_index_t overlays{
            .table = overlay_sections_by_index,
            .len = ARRLEN(overlay_sections_by_index),
        };

        recomp::overlays::register_overlays(sections, overlays);
    }

    // SM64's code sections (.main, .engine, .goddard) are all linked at fixed
    // addresses. The runtime only registers code when the game starts, assuming
    // the first 1 MiB of ROM is a single block loaded at the entrypoint, and PI DMA
    // never registers code. That leaves .engine (in that first 1 MiB but not
    // contiguous with .main in RAM) at the wrong address and .goddard missing.
    //
    // Register every section at its linked address instead. Registering .goddard
    // before the game DMAs it in is harmless: its functions are only looked up
    // once the game has loaded it, and nothing else is ever loaded there.
    void load_code_sections(uint8_t*, recomp_context*) {
        for (const SectionTableEntry& section : section_table) {
            if (section.rom_addr == boot_rom) {
                continue; // .main: already registered correctly.
            }
            if (section.rom_addr < boot_rom + boot_size) {
                // Undo the runtime's registration at the wrong address.
                int32_t wrong_ram = int32_t(get_entrypoint_address()) + int32_t(section.rom_addr - boot_rom);
                unload_overlays(wrong_ram, section.size);
            }
            load_overlays(section.rom_addr, int32_t(section.ram_addr), section.size);
        }
    }
}

const sm64::VersionCode sm64::SM64_CONCAT(code_, SM64_VERSION){
    .entrypoint_address = get_entrypoint_address(),
    .entrypoint = recomp_entrypoint,
    .register_overlays = register_overlays,
    .load_code_sections = load_code_sections,
};

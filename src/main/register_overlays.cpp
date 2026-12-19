// Registers the code sections produced by N64Recomp with the runtime, so it
// can find recompiled functions by address (function pointers, jump tables).

#include "../../RecompiledFuncs/recomp_overlays.inl"

#include "librecomp/overlays.hpp"

#include "sm64_platform.h"

gpr get_entrypoint_address(); // RecompiledFuncs/lookup.cpp

namespace {
    // The runtime loads the boot segment from this ROM address (see init() in librecomp).
    constexpr uint32_t boot_rom = 0x1000;
    constexpr uint32_t boot_size = 1024 * 1024;
}

void sm64::register_overlays() {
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
void sm64::load_code_sections(uint8_t*, recomp_context*) {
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

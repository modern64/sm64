#ifndef SM64_VERSION_H
#define SM64_VERSION_H

// The recompiled code of one game version (US, Japan, Europe).
//
// Each version's generated code is built into its own library, with its
// function names prefixed by RecompiledFuncs/<version>/sm64_names.h, together
// with src/version/code.cpp, which defines sm64::code_<version>. CMake defines
// SM64_HAS_<VERSION> for every version built in, since a version's code can
// only be generated from its ROM.

#include <cstdint>

#include "recomp.h"

namespace sm64 {
    struct VersionCode {
        gpr entrypoint_address;
        void (*entrypoint)(uint8_t* rdram, recomp_context* ctx);
        // Registers the code sections with the runtime. Call before recomp::start.
        void (*register_overlays)();
        // GameEntry::on_init_callback: registers code sections at their real addresses.
        void (*load_code_sections)(uint8_t* rdram, recomp_context* ctx);
    };

    extern const VersionCode code_us;
    extern const VersionCode code_jp;
    extern const VersionCode code_eu;
}

#endif

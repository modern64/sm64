cmake_minimum_required(VERSION 3.20)

project(Modern64SM64 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Some third-party submodules declare very old minimum CMake versions,
# which CMake 4 otherwise refuses.
if (NOT DEFINED CMAKE_POLICY_VERSION_MINIMUM)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# --- Dependencies -------------------------------------------------------------
set(RT64_STATIC TRUE)
set(RT64_SDL_WINDOW_VULKAN TRUE)
add_compile_definitions(HLSL_CPU)
add_subdirectory(${CMAKE_SOURCE_DIR}/lib/rt64 ${CMAKE_BINARY_DIR}/rt64)
target_include_directories(rt64 PRIVATE ${CMAKE_BINARY_DIR}/rt64/src)

add_subdirectory(${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime)

find_package(SDL2 REQUIRED)
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
find_package(Threads REQUIRED)

set(RUNTIME_INCLUDES
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/N64Recomp/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/ultramodern/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/librecomp/include
)

# --- Recompiled game code -----------------------------------------------------
# Generated per version by tools/generate.sh into RecompiledFuncs/<version>/;
# re-run CMake after generating a new version. Every version found is built
# into the game, which picks one by the ROM it's given.
#
# A version's library holds its generated code plus the port files that use
# its names and addresses. sm64_names.h gives its function names a prefix
# (sm64_us_...) so the versions don't clash. The generated code is
# force-included with it; the port files include it after their other headers.
set(SM64_ALL_VERSIONS us jp eu)
set(SM64_VERSIONS)
# Re-run CMake when a version is generated or removed.
file(GLOB version_markers CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/RecompiledFuncs/*/sm64_names.h)
set(SM64_PER_VERSION_SOURCES
    src/version/code.cpp
    src/game/audio.cpp
    src/game/widescreen.cpp
)
foreach (version IN LISTS SM64_ALL_VERSIONS)
    set(dir ${CMAKE_SOURCE_DIR}/RecompiledFuncs/${version})
    if (NOT EXISTS ${dir}/recomp_overlays.inl OR
        NOT EXISTS ${dir}/sm64_names.h OR
        NOT EXISTS ${dir}/sm64_symbols.h)
        continue()
    endif()
    list(APPEND SM64_VERSIONS ${version})

    file(GLOB generated_sources CONFIGURE_DEPENDS ${dir}/*.c ${dir}/*.cpp)
    set_source_files_properties(${generated_sources} PROPERTIES
        COMPILE_OPTIONS "-include;recomp.h;-include;${dir}/sm64_names.h")

    set(lib RecompiledFuncs_${version})
    add_library(${lib} STATIC ${generated_sources} ${SM64_PER_VERSION_SOURCES})
    target_compile_definitions(${lib} PRIVATE SM64_VERSION=${version})
    target_include_directories(${lib} PRIVATE
        ${dir}
        ${CMAKE_SOURCE_DIR}/include
        ${RUNTIME_INCLUDES}
    )
    target_compile_options(${lib} PRIVATE
        -fno-strict-aliasing
        $<$<COMPILE_LANGUAGE:C>:-Wno-unused-variable>
        $<$<COMPILE_LANGUAGE:C>:-Wno-unused-but-set-variable>
        $<$<COMPILE_LANGUAGE:C>:-Wno-implicit-function-declaration>
    )
endforeach()

if (NOT SM64_VERSIONS OR NOT EXISTS ${CMAKE_SOURCE_DIR}/rsp/aspMain.cpp)
    message(FATAL_ERROR
        "Recompiled code not found. Generate it from your ROM first:\n"
        "    tools/generate.sh path/to/sm64.z64")
endif()
message(STATUS "Super Mario 64 versions: ${SM64_VERSIONS}")

# --- Port executable ------------------------------------------------------------
add_executable(sm64
    src/main/main.cpp
    src/main/render.cpp
    src/main/audio.cpp
    src/main/input.cpp
    src/main/settings.cpp
    src/main/widescreen.cpp
    src/game/tlb.cpp
    rsp/aspMain.cpp
)

target_include_directories(sm64 PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${RUNTIME_INCLUDES}
    ${CMAKE_SOURCE_DIR}/lib/rt64/src
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/hlslpp/include
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/dxc/inc
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/rhi
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/render
    ${CMAKE_BINARY_DIR}/rt64/src
)

target_compile_options(sm64 PRIVATE -fno-strict-aliasing)

foreach (version IN LISTS SM64_VERSIONS)
    string(TOUPPER ${version} upper)
    target_compile_definitions(sm64 PRIVATE SM64_HAS_${upper})
    target_link_libraries(sm64 PRIVATE RecompiledFuncs_${version})
endforeach()

# The recompiled RSP microcode's vector unit needs SSE4.1 on x86-64 (on ARM,
# e.g. the Raspberry Pi, the runtime maps it onto NEON via sse2neon).
if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|AMD64")
    target_compile_options(sm64 PRIVATE -march=nehalem)
endif()

if (CMAKE_SYSTEM_NAME MATCHES "Linux")
    target_compile_definitions(sm64 PRIVATE RT64_SDL_WINDOW_VULKAN)
endif()

target_link_libraries(sm64 PRIVATE
    librecomp
    ultramodern
    rt64
    SDL2::SDL2
    Threads::Threads
    ${CMAKE_DL_LIBS}
)

# Install layout (see install.sh): the binary and its launcher sit in the game's
# data folder, ~/.local/share/modern64/sm64/, alongside the stored ROM and saves.
install(TARGETS sm64 RUNTIME DESTINATION . COMPONENT sm64)
install(PROGRAMS play.sh DESTINATION . COMPONENT sm64)

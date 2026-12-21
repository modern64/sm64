// Replacements for game audio functions that don't work as recompiled.
//
// Built once per version, like src/version/code.cpp: function names here get
// the version's prefix from sm64_names.h, and game addresses come from its
// sm64_symbols.h.

#include <cstdint>
#include <cstring>

#include "recomp.h"
#include "sm64_symbols.h" // generated: RecompiledFuncs/<version>/sm64_symbols.h

// ultramodern: handle pending events, then switch to a higher-priority game
// thread if one is ready.
extern "C" void yield_self_1ms(uint8_t* rdram);

#include "sm64_names.h"

// void wait_for_audio_frames(s32 frames)    (decomp/src/audio/heap.c, US and JP)
//
// The original resets gAudioFrameCount and spins until the sound thread has
// counted `frames` audio frames. On the N64 the sound thread preempts the
// spin; the runtime schedules game threads cooperatively, so the spin would
// never let it run. Yield on every iteration instead.
//
// Each replacement is built only for the versions that use it: sm64_names.h
// defines a function's name only if that version's code calls it.
#ifdef wait_for_audio_frames
extern "C" void wait_for_audio_frames(uint8_t* rdram, recomp_context* ctx) {
    const int32_t frames = int32_t(ctx->r4);
    const gpr frame_count = gpr(int32_t(SM64_SYM_gAudioFrameCount));

    MEM_W(0, frame_count) = 0;
    while (MEM_W(0, frame_count) < frames) {
        yield_self_1ms(rdram);
    }
}
#endif

// void port_eu_init(void)    (decomp/src/audio/port_eu.c, Europe)
//
// audio_init() sets the audio driver's frame rate to 50 Hz (PAL), with a frame
// length of 20.03 ms, just before calling this. The runtime's VI, which paces
// the audio thread, always runs at 60 Hz, so the driver would make 6/5 of the
// audio that plays and the excess would be dropped. Use the 60 Hz values the
// Shindou (NTSC) release of the same driver sets instead (load_sh.c), then do
// what the original does.
#ifdef port_eu_init
extern "C" void port_eu_init_queues(uint8_t* rdram, recomp_context* ctx);

extern "C" void port_eu_init(uint8_t* rdram, recomp_context* ctx) {
    const float frame_ms = 16.713f;
    uint32_t frame_ms_bits;
    std::memcpy(&frame_ms_bits, &frame_ms, sizeof(frame_ms_bits));

    MEM_W(0, gpr(int32_t(SM64_SYM_D_EU_802298D0))) = frame_ms_bits;
    MEM_W(0, gpr(int32_t(SM64_SYM_gRefreshRate))) = 60;

    port_eu_init_queues(rdram, ctx);
}
#endif

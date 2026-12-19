// Replacements for game audio functions that don't work as recompiled.

#include <cstdint>

#include "recomp.h"
#include "sm64_symbols.h" // generated: RecompiledFuncs/sm64_symbols.h

// ultramodern: handle pending events, then switch to a higher-priority game
// thread if one is ready.
extern "C" void yield_self_1ms(uint8_t* rdram);

// void wait_for_audio_frames(s32 frames)    (decomp/src/audio/heap.c)
//
// The original resets gAudioFrameCount and spins until the sound thread has
// counted `frames` audio frames. On the N64 the sound thread preempts the
// spin; the runtime schedules game threads cooperatively, so the spin would
// never let it run. Yield on every iteration instead.
extern "C" void wait_for_audio_frames(uint8_t* rdram, recomp_context* ctx) {
    const int32_t frames = int32_t(ctx->r4);
    const gpr frame_count = gpr(int32_t(SM64_SYM_gAudioFrameCount));

    MEM_W(0, frame_count) = 0;
    while (MEM_W(0, frame_count) < frames) {
        yield_self_1ms(rdram);
    }
}

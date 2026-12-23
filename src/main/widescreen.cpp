// The window's aspect ratio, for the game code's widescreen fixes
// (src/game/widescreen.cpp). RT64's expanded aspect ratio draws the game at
// the window's shape, so that is the shape the fixes draw for.

#include <atomic>

#include "ultramodern/config.hpp"

#include "sm64_widescreen.h"

namespace {
    constexpr float original_aspect = 4.0f / 3.0f;

    // Written by the main thread, read by the game thread.
    std::atomic<float> window_aspect{ original_aspect };
}

void sm64::widescreen::set_window_size(int width, int height) {
    if (width > 0 && height > 0) {
        window_aspect = float(width) / float(height);
    }
}

extern "C" float sm64_widescreen_aspect(void) {
    if (ultramodern::renderer::get_graphics_config().ar_option == ultramodern::renderer::AspectRatio::Original) {
        return original_aspect;
    }
    return window_aspect;
}

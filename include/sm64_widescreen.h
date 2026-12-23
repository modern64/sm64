#ifndef SM64_WIDESCREEN_H
#define SM64_WIDESCREEN_H

// Widescreen support shared by the main program and the game code (see
// src/game/widescreen.cpp).

#ifdef __cplusplus
extern "C" {
#endif

// The aspect ratio (width / height) the game is drawn at: the window's when
// widescreen is on, otherwise 4:3.
float sm64_widescreen_aspect(void);

#ifdef __cplusplus
}

namespace sm64::widescreen {
    // Called by the main thread when the window is created or resized.
    void set_window_size(int width, int height);
}
#endif

#endif

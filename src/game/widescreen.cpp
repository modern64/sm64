// Widescreen fixes for the game's drawing.
//
// With widescreen on, RT64 widens the game's 3D view to the window, but the
// game still only draws what a 4:3 screen shows. These functions are called
// by hooks at the start of game functions (tools/generate.sh adds them to the
// recompiler config). Each one returns false to let the original run as it
// is, which they always do in 4:3; returning true skips the original.
//
// Built once per version, like audio.cpp: function names here get the
// version's prefix from sm64_names.h, and game addresses come from its
// sm64_symbols.h.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "recomp.h"
#include "sm64_symbols.h" // generated: RecompiledFuncs/<version>/sm64_symbols.h
#include "sm64_widescreen.h"

#include "sm64_names.h"

extern "C" void clear_framebuffer(uint8_t* rdram, recomp_context* ctx);
extern "C" void alloc_display_list(uint8_t* rdram, recomp_context* ctx);
extern "C" void draw_skybox_tile_grid(uint8_t* rdram, recomp_context* ctx);
extern "C" void obj_is_in_view(uint8_t* rdram, recomp_context* ctx);

namespace {
    constexpr float original_aspect = 4.0f / 3.0f;

    bool widescreen(float aspect) {
        return aspect > original_aspect + 0.01f;
    }

    gpr address(uint32_t addr) {
        return gpr(int32_t(addr));
    }

    float read_float(uint8_t* rdram, gpr addr) {
        int32_t bits = MEM_W(0, addr);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    void write_float(uint8_t* rdram, gpr addr, float value) {
        int32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        MEM_W(0, addr) = bits;
    }

    // F3D display list commands (the microcode every version uses).
    constexpr uint32_t g_vtx = 0x04;
    constexpr uint32_t g_dl = 0x06;
    constexpr uint32_t g_enddl = 0xB8;
    constexpr uint32_t gfx_size = 8;

    void write_gfx(uint8_t* rdram, gpr addr, uint32_t w0, uint32_t w1) {
        MEM_W(0, addr) = int32_t(w0);
        MEM_W(4, addr) = int32_t(w1);
    }

    uint32_t to_physical(gpr addr) {
        return uint32_t(addr) & 0x1FFFFFFFu;
    }

    gpr from_physical(uint32_t addr) {
        return address(0x80000000u | addr);
    }

    // Calls a recompiled function, keeping the caller's registers (other than
    // what the call returns) as they were.
    template <typename F>
    void call_preserving(uint8_t* rdram, recomp_context* ctx, F&& call) {
        const recomp_context saved = *ctx;
        call();
        const gpr result = ctx->r2;
        *ctx = saved;
        ctx->r2 = result;
    }
}

// Hooked at the start of render_game(), which draws each frame right after
// init_rcp() has set the frame up.
//
// The game only clears the screen in some scenes: elsewhere the skybox, or the
// background colour, covers it. Neither covers what widescreen adds, so it
// would keep what earlier frames left there. Clear it first, the way
// render_init() clears the first frame. The clear covers the whole 4:3
// screen, which RT64 stretches to the window.
extern "C" void sm64_widescreen_clear(uint8_t* rdram, recomp_context* ctx) {
    if (!widescreen(sm64_widescreen_aspect())) {
        return;
    }
    call_preserving(rdram, ctx, [&] {
        ctx->r4 = 0; // Black.
        clear_framebuffer(rdram, ctx);
    });
}

// Hooked at the start of
// void draw_skybox_tile_grid(Gfx **dlist, s8 background, s8 player, s8 colorIndex)
// (decomp/src/game/skybox.c).
//
// The skybox is an 8x8 grid of 160x120 tiles in an orthographic view
// [scaledX, scaledX + 320) wide; the original draws the 3x3 tiles that cover
// it. RT64 keeps the projection's scale and widens the view, so the tiles
// only need to continue to each side. Draw as many 3x3 grids side by side as
// cover the window, with the original, into a display list of their own:
// init_skybox_display_list() only has room for one grid.
//
// The image repeats every 8 columns. Tiles are found by column number, so a
// grid that starts past either end uses the matching column within the image,
// and its vertices are then moved by whole image widths to where it's drawn.
extern "C" int sm64_widescreen_skybox_grid(uint8_t* rdram, recomp_context* ctx) {
    static bool inside = false;
    const float aspect = sm64_widescreen_aspect();
    if (inside || !widescreen(aspect)) {
        return false;
    }

    constexpr int tile_width = 160;
    constexpr int image_cols = 8;  // SKYBOX_WIDTH / tile_width
    constexpr int table_cols = 10; // SKYBOX_COLS
    constexpr int grid_cols = 3;
    constexpr int grid_tiles = 3 * 3;
    constexpr int gfx_per_tile = 7; // gLoadBlockTexture, gSPVertex, gSPDisplayList
    constexpr int skybox_size = 0x10; // struct Skybox

    const gpr dlist_ptr = ctx->r4;
    const int player = int8_t(ctx->r6);
    const gpr info = address(SM64_SYM_sSkyBoxInfo) + player * skybox_size;
    const int32_t scaled_x = MEM_W(0x4, info);
    const int32_t upper_left_tile = MEM_W(0xC, info);
    const int row = upper_left_tile / table_cols;

    // The columns the window shows: the 4:3 view plus half the extra width on
    // each side.
    const float extra = (240.0f * aspect - 320.0f) / 2.0f;
    const int first_col = int(std::floor((float(scaled_x) - extra) / tile_width));
    const int last_col = int(std::floor((float(scaled_x) + 320.0f + extra) / tile_width));
    const int grids = (last_col - first_col) / grid_cols + 1;

    // Room for every grid, plus the end of the list.
    gpr list = 0;
    call_preserving(rdram, ctx, [&] {
        ctx->r4 = (grids * grid_tiles * gfx_per_tile + 1) * gfx_size;
        alloc_display_list(rdram, ctx);
        list = ctx->r2;
    });
    if (list == 0) {
        return false; // Out of display list memory: draw the 4:3 grid.
    }

    const recomp_context saved = *ctx;
    const gpr caller_dlist = gpr(MEM_W(0, dlist_ptr));
    MEM_W(0, dlist_ptr) = int32_t(list);

    inside = true;
    for (int g = 0; g < grids; g++) {
        const int start_col = first_col + g * grid_cols;
        const int image_col = ((start_col % image_cols) + image_cols) % image_cols;
        const int16_t shift = int16_t((start_col - image_col) * tile_width);
        const gpr grid_start = gpr(MEM_W(0, dlist_ptr));

        MEM_W(0xC, info) = row * table_cols + image_col;
        *ctx = saved;
        draw_skybox_tile_grid(rdram, ctx);

        if (shift != 0) {
            const gpr grid_end = gpr(MEM_W(0, dlist_ptr));
            for (gpr cmd = grid_start; cmd < grid_end; cmd += gfx_size) {
                const uint32_t w0 = uint32_t(MEM_W(0, cmd));
                if ((w0 >> 24) != g_vtx) {
                    continue;
                }
                const gpr vertices = from_physical(uint32_t(MEM_W(4, cmd)));
                const uint32_t count = (w0 & 0xFFFF) / 16; // sizeof(Vtx)
                for (uint32_t v = 0; v < count; v++) {
                    MEM_H(v * 16, vertices) = int16_t(MEM_H(v * 16, vertices) + shift); // ob[0]
                }
            }
        }
    }
    inside = false;

    write_gfx(rdram, gpr(MEM_W(0, dlist_ptr)), g_enddl << 24, 0);
    MEM_W(0xC, info) = upper_left_tile;

    // Call the list from where the 4:3 grid would have gone.
    write_gfx(rdram, caller_dlist, g_dl << 24, to_physical(list));
    MEM_W(0, dlist_ptr) = int32_t(caller_dlist + gfx_size);

    *ctx = saved;
    return true;
}

// Hooked at the start of
// static s32 obj_is_in_view(struct GraphNodeObject *node, Mat4 matrix)
// (decomp/src/game/rendering_graph_node.c).
//
// Objects outside the view aren't drawn. The test takes the screen's half
// width from the camera's field of view (fov / 2 + 1 degrees) without the
// aspect ratio, so in widescreen objects would vanish well inside the edges.
// Run it with the field of view widened by the aspect ratio, as the decomp's
// WIDESCREEN build does.
extern "C" int sm64_widescreen_obj_is_in_view(uint8_t* rdram, recomp_context* ctx) {
    static bool inside = false;
    const float aspect = sm64_widescreen_aspect();
    if (inside || !widescreen(aspect)) {
        return false;
    }

    constexpr float deg = 3.14159265358979f / 180.0f;
    const gpr frustum = gpr(MEM_W(0, address(SM64_SYM_gCurGraphNodeCamFrustum)));
    const gpr fov_addr = frustum + 0x1C; // GraphNodePerspective.fov
    const float fov = read_float(rdram, fov_addr);
    const float half_width = std::atan(aspect * std::tan((fov / 2.0f + 1.0f) * deg)) / deg;
    write_float(rdram, fov_addr, 2.0f * (half_width - 1.0f));

    inside = true;
    call_preserving(rdram, ctx, [&] { obj_is_in_view(rdram, ctx); });
    inside = false;

    write_float(rdram, fov_addr, fov);
    return true;
}

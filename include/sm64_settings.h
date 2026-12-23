#ifndef SM64_SETTINGS_H
#define SM64_SETTINGS_H

#include <filesystem>

#include "ultramodern/config.hpp"

namespace sm64::settings {
    // Applies modern64.json from the data folder (written by `modern64 run`)
    // to the graphics config. Without the file, the config is left as it is;
    // anything in the file that can't be read keeps its current value.
    void load(const std::filesystem::path& data_dir, ultramodern::renderer::GraphicsConfig& graphics);
}

#endif

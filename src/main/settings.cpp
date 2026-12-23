// The settings Modern64 gives the game: modern64.json in the data folder,
// written by `modern64 run` before it starts the game. The values follow the
// runtime's graphics options:
//
//   {
//     "version": 1,
//     "graphics": {
//       "aspect_ratio": "original" | "expand",
//       "refresh_rate": "original" | "display" | "manual",
//       "refresh_rate_target": 60
//     }
//   }
//
// The file is optional (the game also runs on its own), and a bad value only
// costs that one setting, so a problem with it never stops the game.

#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <string>
#include <utility>

#include <json/json.hpp>

#include "sm64_settings.h"

namespace um = ultramodern::renderer;

namespace {
    // The newest layout of the file this build reads.
    constexpr int supported_version = 1;

    template <typename T>
    void read_enum(const nlohmann::json& graphics, const char* key,
                   std::initializer_list<std::pair<const char*, T>> values, T& out) {
        auto it = graphics.find(key);
        if (it == graphics.end()) {
            return;
        }
        if (it->is_string()) {
            const std::string& name = it->get_ref<const std::string&>();
            for (const auto& [value_name, value] : values) {
                if (name == value_name) {
                    out = value;
                    return;
                }
            }
        }
        fprintf(stderr, "modern64.json: ignoring unknown %s %s.\n", key, it->dump().c_str());
    }

    void read_positive_int(const nlohmann::json& graphics, const char* key, int& out) {
        auto it = graphics.find(key);
        if (it == graphics.end()) {
            return;
        }
        if (it->is_number_integer() && it->get<int64_t>() > 0 && it->get<int64_t>() <= 1000) {
            out = it->get<int>();
            return;
        }
        fprintf(stderr, "modern64.json: ignoring invalid %s %s.\n", key, it->dump().c_str());
    }
}

void sm64::settings::load(const std::filesystem::path& data_dir, um::GraphicsConfig& graphics) {
    const std::filesystem::path path = data_dir / "modern64.json";
    std::ifstream file{ path };
    if (!file) {
        // Not started through Modern64: keep the defaults.
        return;
    }

    const nlohmann::json json = nlohmann::json::parse(file, nullptr, /* allow_exceptions */ false);
    if (json.is_discarded() || !json.is_object()) {
        fprintf(stderr, "Ignoring %s: it isn't valid JSON.\n", path.string().c_str());
        return;
    }

    auto version = json.find("version");
    if (version == json.end() || !version->is_number_integer()) {
        fprintf(stderr, "Ignoring %s: it has no version.\n", path.string().c_str());
        return;
    }
    if (version->get<int64_t>() > supported_version) {
        fprintf(stderr, "Ignoring %s: it's from a newer Modern64 (version %s; this game reads up to %d). Update the game.\n",
            path.string().c_str(), version->dump().c_str(), supported_version);
        return;
    }

    auto section = json.find("graphics");
    if (section == json.end()) {
        return;
    }
    if (!section->is_object()) {
        fprintf(stderr, "modern64.json: ignoring graphics: it isn't an object.\n");
        return;
    }

    read_enum(*section, "aspect_ratio", {
        { "original", um::AspectRatio::Original },
        { "expand",   um::AspectRatio::Expand },
    }, graphics.ar_option);
    read_enum(*section, "refresh_rate", {
        { "original", um::RefreshRate::Original },
        { "display",  um::RefreshRate::Display },
        { "manual",   um::RefreshRate::Manual },
    }, graphics.rr_option);
    read_positive_int(*section, "refresh_rate_target", graphics.rr_manual_value);
}

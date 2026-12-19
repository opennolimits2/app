#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <span>

namespace nolimits {
struct Paths;

struct PathTextureSelection {
    float path_width;
    bool curved_mode;
    bool end_mode;
    bool adjust_terrain;
    bool change_width;
    std::uint8_t texture_index;
    std::uint8_t curb_style;
    void select_curb_style(Paths* paths, std::int32_t index);
    void set_adjust_terrain(Paths* paths, bool enabled);
    void set_end_mode(Paths* paths, bool enabled);
    void set_curved_mode(Paths* paths, bool enabled);
    void select_texture(Paths* paths, std::int32_t index);
    float width_in_meters() const;

    static float default_width(bool imperial);
    static std::int32_t width_option_count(bool imperial);
    static float width_option(bool imperial, std::int32_t index);
    static std::int32_t nearest_width_option(bool imperial, float width);

private:
    static std::span<float const> width_options(bool imperial);
};
}

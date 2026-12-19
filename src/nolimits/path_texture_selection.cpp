#include "nolimits/path_texture_selection.hpp"

#include "nolimits/editor.hpp"
#include "nolimits/editor_event.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/special_track.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace nolimits {
namespace {
void change_path_flag(bool& flag, Paths* paths, bool enabled) {
    if (flag == enabled) {
        return;
    }
    flag = enabled;
    if (paths != nullptr) {
        paths->clear_selection();
    }
}
}

void PathTextureSelection::select_curb_style(Paths* paths, std::int32_t index) {
    auto const requested = static_cast<std::uint8_t>(index);
    if (paths == nullptr) {
        Paths temporary;
        auto const resolved = temporary.resolve_curb_material_index(requested);
        if (resolved != curb_style) {
            curb_style = resolved;
        }
        return;
    }
    auto const resolved = paths->resolve_curb_material_index(requested);
    if (resolved == curb_style) {
        return;
    }
    curb_style = resolved;
    paths->clear_selection();
}

void PathTextureSelection::set_adjust_terrain(Paths* paths, bool enabled) {
    change_path_flag(adjust_terrain, paths, enabled);
}

void PathTextureSelection::set_curved_mode(Paths* paths, bool enabled) {
    change_path_flag(curved_mode, paths, enabled);
}

void PathTextureSelection::set_end_mode(Paths* paths, bool enabled) {
    change_path_flag(end_mode, paths, enabled);
}

void PathTextureSelection::select_texture(Paths* paths, std::int32_t index) {
    auto const requested = static_cast<std::uint8_t>(index);
    std::uint8_t resolved = UINT8_MAX;
    if (paths != nullptr) {
        resolved = paths->resolve_path_material_index(requested);
    } else {
        Paths temporary;
        resolved = temporary.resolve_path_material_index(requested);
    }
    auto& stored = texture_index;
    if (resolved != stored) {
        stored = resolved;
    }
}

namespace {
constexpr auto IMPERIAL_PATH_WIDTHS = std::to_array<float>({4, 5, 6, 8, 10, 12, 15, 18, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65});

constexpr auto METRIC_PATH_WIDTHS = std::to_array<float>({1, 1.5f, 2, 2.5f, 3, 3.5f, 4, 5, 6, 8, 10, 12.5f, 15, 17.5f, 20});
}

std::span<float const> PathTextureSelection::width_options(bool imperial) {
    if (imperial) {
        return IMPERIAL_PATH_WIDTHS;
    }
    return METRIC_PATH_WIDTHS;
}

float PathTextureSelection::default_width(bool imperial) {
    return imperial ? 5.0f : 2.0f;
}

std::int32_t PathTextureSelection::width_option_count(bool imperial) {
    return static_cast<std::int32_t>(width_options(imperial).size());
}

float PathTextureSelection::width_option(bool imperial, std::int32_t index) {
    auto const widths = width_options(imperial);
    auto const valid = index >= 0 && static_cast<std::size_t>(index) < widths.size();
    return widths[valid ? static_cast<std::size_t>(index) : 0];
}

std::int32_t PathTextureSelection::nearest_width_option(bool imperial, float width) {
    auto const widths = width_options(imperial);
    std::size_t nearest = 0;
    for (std::size_t index = 1; index != widths.size(); ++index) {
        if (std::fabs(width - widths[index]) < std::fabs(width - widths[nearest])) {
            nearest = index;
        }
    }
    return static_cast<std::int32_t>(nearest);
}

float PathTextureSelection::width_in_meters() const {
    auto* const units = unit_system().get();
    if (units == nullptr) {
        return 1.0f;
    }
    auto const imperial = units->imperial == 1;
    auto const width = path_width == 0.0f ? default_width(imperial) : path_width;
    return imperial ? static_cast<float>(width * 0.3048) : width;
}
}

#pragma once

#include "engine/flags.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
enum class PickPositionMode {
    surface = 0,
    terrain_tile = 1u << 0,
    closest_object = 1u << 2,
    snap = 1u << 3,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::PickPositionMode> = true;

namespace nolimits {
struct EditView;
struct Park;

struct EditorPickPosition {
    bool hit = false;
    bool on_terrain_tile = false;
    engine::Vector3<float> position;
    float distance = 0;
};

inline engine::Vector3<double> widened(engine::Vector3<float> const& vector) {
    return {.x = static_cast<double>(vector.x), .y = static_cast<double>(vector.y), .z = static_cast<double>(vector.z)};
}

EditorPickPosition pick_editor_position(Park const* park, EditView const* edit_view, PickPositionMode const* mode, engine::Vector3<float> const* point,
                                        float x, float y, float extra_distance);
}

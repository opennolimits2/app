#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct MainMenuHolder;

struct MainMenuTeleportArc {
    std::vector<engine::Vector3<float>> points;
    engine::Vector3<float> hit_position;
    engine::Vector3<float> marker_position;
    engine::Vector3<float> direction;
    bool hit = false;
    bool marker_valid = false;
};

void trace_teleport_arc(bool fly_view, engine::Vector3<float> const* forward, engine::Vector3<float> const* position, engine::Vector3<float> const* aim,
                        engine::Vector3<float> const* direction, MainMenuTeleportArc* arc, float floor_height);
MainMenuTeleportArc* update_teleport_arc(MainMenuHolder* menu, bool fly_view, engine::Vector3<float> const* forward,
                                         engine::Vector3<float> const* position, engine::Vector3<float> const* aim,
                                         engine::Vector3<float> const* direction, float floor_height, float yaw);
}

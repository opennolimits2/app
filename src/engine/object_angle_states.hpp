#pragma once

#include "engine/entity_message.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct GameObject;

struct ObjectAngleSettings {
    float view_count = 0;
    float step_fraction = 0;
    float top_view_elevation = 0;
    bool has_top_view = false;
};

struct ObjectAngleState {
    std::uint32_t last_frame = 0xffffffffu;
    float blend = 0;
    std::int8_t current_index = -1;
    std::int8_t previous_index = -1;
    std::uint16_t view_index = 0;
};

struct ObjectAngleStates {
    ObjectAngleSettings settings;
    std::vector<ObjectAngleState> entries;
};

struct EntityMessageGetObjectRotation : EntityMessage {
    float rotation = 0;

    EntityMessageGetObjectRotation(GameObjectMessageType type, float rotation) : EntityMessage(type), rotation(rotation) {
    }
};

std::int8_t object_angle_index(GameObject const* object, ObjectAngleSettings const* settings, std::int32_t previous_index);

}

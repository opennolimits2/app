#include "engine/autodesk/autodesk_model.hpp"

#include "engine/allege.hpp"
#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/scene_model_loading.hpp"

#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine {
double autodesk::Node_3DS::key_time(std::uint32_t frame, double frame_rate) {
    return static_cast<double>(static_cast<std::int32_t>(frame)) / frame_rate;
}

void autodesk::Node_3DS::convert_position_keys(Node* target, double frame_rate, float scale) const {
    auto const count = position_keys.size();
    ASSERT(count < std::size_t(INT32_MAX));

    target->resize_translation_keys(static_cast<std::int32_t>(count), true);
    if (position_keys.empty()) {
        return;
    }
    for (std::size_t index = 0; index < count; ++index) {
        auto const& key = position_keys[index];
        target->flags |= NodeFlag::translation_keys_invalid;
        auto& frame = target->translation_keys[index];
        frame.time = key_time(key.frame, frame_rate);
        frame.value = key.value;
        auto const x = frame.value.x;
        auto const y = frame.value.y;
        auto const z = frame.value.z;
        frame.value.x = x * scale;
        frame.value.y = z * scale;
        frame.value.z = -y * scale;
        frame.tension = key.spline.tension;
        frame.continuity = key.spline.continuity;
        frame.bias = key.spline.bias;
    }
}

void autodesk::Node_3DS::convert_scale_keys(Node* target, double frame_rate) const {
    auto const count = scale_keys.size();
    ASSERT(count < std::size_t(INT32_MAX));

    target->resize_scale_keys(static_cast<std::int32_t>(count), true);
    if (scale_keys.empty()) {
        return;
    }
    for (std::size_t index = 0; index < count; ++index) {
        auto const& key = scale_keys[index];
        target->flags |= NodeFlag::scale_keys_invalid;
        auto& frame = target->scale_keys[index];
        frame.value = key.value;
        auto const x = frame.value.x;
        auto const y = frame.value.y;
        auto const z = frame.value.z;
        auto const squared_length = z * z + (x * x + y * y);
        if (!(squared_length < FLT_MIN)) {
            frame.value.y = z;
            frame.value.z = y;
        } else {
            frame.value.z = 1.0f;
            frame.value.x = 1.0f;
            frame.value.y = 1.0f;
        }
        frame.time = key_time(key.frame, frame_rate);
        frame.tension = key.spline.tension;
        frame.continuity = key.spline.continuity;
        frame.bias = key.spline.bias;
    }
}
}

namespace engine::autodesk {
Node_3DS::~Node_3DS() = default;

Dummy_3DS const* Node_3DS::as_dummy() const {
    return nullptr;
}

Light_3DS const* Node_3DS::as_light() const {
    return nullptr;
}

Camera_3DS const* Node_3DS::as_camera() const {
    return nullptr;
}

Instance_3DS const* Node_3DS::as_instance() const {
    return nullptr;
}

void Node_3DS::set_name(std::string const& text) {
    name = text;
}
}

#include "engine/lightwave/node_lws3.hpp"

#include "engine/allege.hpp"
#include "engine/file_system.hpp"
#include "engine/light.hpp"
#include "engine/lightwave/envelope_lws3.hpp"
#include "engine/lightwave/lightwave_scene_conversion.hpp"
#include "engine/node.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace engine::lightwave {
Node_LWS3::~Node_LWS3() = default;

void Node_LWS3::add_envelope(std::unique_ptr<Envelope_LWS3> envelope) {
    envelopes.push_back(std::move(envelope));
}

namespace {
constexpr std::uint64_t MAXIMUM_KEY_COUNT = 0x7ffffffe;

constexpr std::size_t TRANSLATION_ENVELOPE = 0;

constexpr std::size_t ROTATION_ENVELOPE = 3;

constexpr std::size_t SCALE_ENVELOPE = 6;
}

Envelope_LWS3 const* Node_LWS3::envelope_at(std::size_t index) const {
    auto const count = static_cast<std::int32_t>(envelopes.size());
    if (static_cast<std::int32_t>(index) < count) {
        return envelopes[index].get();
    }
    return nullptr;
}

void Node_LWS3::convert_motion(Node* node) const {
    std::vector<Vector3<float>> values;
    std::vector<double> times;
    Vector3<float> parent_pivot;
    if (parent != nullptr) {
        parent_pivot = parent->pivot;
    }
    node->set_pivot({.x = pivot.x, .y = pivot.y, .z = -pivot.z});
    collect_keyed_values(nullptr, envelope_at(TRANSLATION_ENVELOPE), envelope_at(TRANSLATION_ENVELOPE + 1), envelope_at(TRANSLATION_ENVELOPE + 2), &values,
                         &times);
    if (!values.empty()) {
        auto const count = values.size();
        ASSERT(count <= MAXIMUM_KEY_COUNT);

        node->resize_translation_keys(static_cast<std::int32_t>(count), false);
        if (static_cast<std::uint32_t>(count) != 0) {
            auto const first = values[0];
            auto const initial_translation_value =
                Vector3<float>{.x = first.x - parent_pivot.x, .y = first.y - parent_pivot.y, .z = -(first.z - parent_pivot.z)};
            node->flags |= NodeFlag::translation_keys_invalid;
            auto& first_key = node->translation_keys[0];
            first_key.value = initial_translation_value;
            first_key.time = 0;
            if (count != 1) {
                double latest = 0;
                for (std::size_t index = 1; index != count; ++index) {
                    auto const& current = values[index];
                    auto const current_value =
                        Vector3<float>{.x = current.x - parent_pivot.x, .y = current.y - parent_pivot.y, .z = -(current.z - parent_pivot.z)};
                    auto const time = times[index];
                    latest = time <= latest ? latest : time;
                    node->flags |= NodeFlag::translation_keys_invalid;
                    auto& key = node->translation_keys[index];
                    key.value = current_value;
                    key.time = latest;
                }
            }
        }
    }
    collect_keyed_values(nullptr, envelope_at(ROTATION_ENVELOPE), envelope_at(ROTATION_ENVELOPE + 1), envelope_at(ROTATION_ENVELOPE + 2), &values, &times);
    if (!values.empty()) {
        auto const count = values.size();
        ASSERT(count <= MAXIMUM_KEY_COUNT);

        node->resize_rotation_keys(static_cast<std::int32_t>(count), false);
        if (static_cast<std::uint32_t>(count) != 0) {
            auto const first = values[0];
            auto about_x = -first.y;
            auto about_y = -first.x;
            auto about_z = first.z;
            node->flags |= NodeFlag::rotation_keys_invalid;
            auto& keys = node->rotation_keys;
            keys[0].time = 0;
            keys[0].key.set_rotation_from_axes(about_x, about_y, about_z);
            if (count != 1) {
                double latest = 0;
                for (std::size_t index = 1; index != count; ++index) {
                    auto const previous_x = about_x;
                    auto const previous_y = about_y;
                    auto const previous_z = about_z;
                    auto const& current = values[index];
                    about_x = -current.y;
                    about_y = -current.x;
                    about_z = current.z;
                    auto const time = times[index];
                    latest = time <= latest ? latest : time;
                    auto const delta_x = about_x - previous_x;
                    auto const delta_y = about_y - previous_y;
                    auto const delta_z = about_z - previous_z;
                    node->flags |= NodeFlag::rotation_keys_invalid;
                    keys[index].time = latest;
                    keys[index].key.set_rotation_from_axes(delta_x, delta_y, delta_z);
                }
            }
        }
    }
    collect_keyed_values(nullptr, envelope_at(SCALE_ENVELOPE), envelope_at(SCALE_ENVELOPE + 1), envelope_at(SCALE_ENVELOPE + 2), &values, &times);
    if (!values.empty()) {
        auto const count = values.size();
        ASSERT(count <= MAXIMUM_KEY_COUNT);

        auto const& first = values[0];
        if (static_cast<std::uint32_t>(count) == 1 && first.x == 1.0f && first.y == 1.0f && first.z == 1.0f) {
            return;
        }
        node->resize_scale_keys(static_cast<std::int32_t>(count), false);
        if (static_cast<std::uint32_t>(count) != 0) {
            node->flags |= NodeFlag::scale_keys_invalid;
            auto& first_key = node->scale_keys[0];
            first_key.value = values[0];
            first_key.time = 0;
            if (count != 1) {
                double latest = 0;
                for (std::size_t index = 1; index != count; ++index) {
                    auto const time = times[index];
                    latest = time <= latest ? latest : time;
                    node->flags |= NodeFlag::scale_keys_invalid;
                    auto& key = node->scale_keys[index];
                    key.value = values[index];
                    key.time = latest;
                }
            }
        }
    }
}
}

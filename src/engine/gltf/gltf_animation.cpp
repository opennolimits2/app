#include "engine/gltf_conversion.hpp"

#include "engine/allege.hpp"
#include "engine/gltf/accessor_exception.hpp"
#include "engine/gltf/value_accessor.hpp"
#include "engine/node.hpp"
#include "engine/string_tools.hpp"

#include <cstdint>
#include <vector>

namespace engine {
namespace {

template <typename Resize, typename Keys>
void store_vector_keys(Node* node, NodeFlag flag, Keys keys, Resize resize, std::vector<double> const& times,
                       std::vector<Vector3<float>> const& values, bool cubic, std::uint64_t count) {
    (node->*resize)(static_cast<std::int32_t>(count), false);
    auto const key_count = static_cast<std::uint32_t>(count);
    for (std::uint64_t index = 0; index < key_count; ++index) {
        node->flags |= flag;
        auto& key = (node->*keys)[index];
        key.time = times[index];
        auto const& value = values[cubic ? index * 3 + 1 : index];
        key.value = value;
    }
}
}

void convert_gltf_animation_channel(tinygltf::AnimationChannel const* channel, tinygltf::Animation const* animation,
                                    tinygltf::Model const* source, ConvertedNodes& nodes) {
    if (channel->target_node == -1) {
        return;
    }
    auto const found = nodes.find(channel->target_node);
    if (found == nodes.end()) {
        return;
    }
    auto* const node = found->second.reference.get();
    if (node == nullptr) {
        return;
    }
    if (channel->sampler < 0) {
        return;
    }
    if (animation->samplers.size() <= static_cast<std::uint64_t>(channel->sampler)) {
        return;
    }
    auto const& sampler = animation->samplers[channel->sampler];
    if (!is_valid_accessor_index(source->accessors, sampler.input)) {
        return;
    }
    if (!is_valid_accessor_index(source->accessors, sampler.output)) {
        return;
    }
    auto const cubic = string_equals(sampler.interpolation, "CUBICSPLINE");
    auto const& time_source = source->accessors[sampler.input];
    auto const& value_source = source->accessors[sampler.output];
    gltf::ValueAccessor time_accessor(*source, time_source);
    gltf::ValueAccessor value_accessor(*source, value_source);
    std::vector<double> times;
    if (!time_accessor.decode_time_values(time_source.count, times)) {
        return;
    }
    if (times.empty()) {
        return;
    }
    auto const count = times.size();
    ASSERT(count < INT32_MAX);
    auto const expected_values = cubic ? count * 3 : count;
    auto const& path = channel->target_path;
    if (string_equals(path, "rotation")) {
        std::vector<Vector4<float>> values;
        value_accessor.decode_vec4_values(value_source.count, values);
        if (values.size() != expected_values) {
            return;
        }
        node->resize_rotation_keys(static_cast<std::int32_t>(count), false);
        if (static_cast<std::int32_t>(count) < 1) {
            return;
        }
        node->flags |= NodeFlag::rotation_keys_invalid;
        auto& keys = node->rotation_keys;
        keys[0].time = times[0];
        Quaternion<float> current = {.x = values[cubic ? 1 : 0].x, .y = values[cubic ? 1 : 0].y, .z = values[cubic ? 1 : 0].z,
                                     .w = values[cubic ? 1 : 0].w};
        current.normalize();
        keys[0].key.set_from_rotation(current);
        auto const key_count = static_cast<std::uint32_t>(count);
        if (key_count == 1) {
            return;
        }
        auto previous = current;
        for (std::uint64_t index = 1; index != key_count; ++index) {
            node->flags |= NodeFlag::rotation_keys_invalid;
            keys[index].time = times[index];
            auto const& value = values[cubic ? index * 3 + 1 : index];
            current = {.x = value.x, .y = value.y, .z = value.z, .w = value.w};
            current.normalize();
            Quaternion<float> const conjugate = {.x = -previous.x, .y = -previous.y, .z = -previous.z, .w = previous.w};
            auto relative = current.product(conjugate);
            relative.normalize();
            if (relative.w < 0.0f) {
                relative = {.x = -relative.x, .y = -relative.y, .z = -relative.z, .w = -relative.w};
            }
            keys[index].key.set_from_rotation(relative);
            previous = current;
        }
        return;
    }
    if (string_equals(path, "translation")) {
        std::vector<Vector3<float>> values;
        value_accessor.decode_vec3_values(value_source.count, values);
        if (values.size() != expected_values) {
            return;
        }
        store_vector_keys(node, NodeFlag::translation_keys_invalid, &Node::translation_keys, &Node::resize_translation_keys, times, values, cubic, count);
        return;
    }
    if (string_equals(path, "scale")) {
        std::vector<Vector3<float>> values;
        value_accessor.decode_vec3_values(value_source.count, values);
        if (values.size() != expected_values) {
            return;
        }
        store_vector_keys(node, NodeFlag::scale_keys_invalid, &Node::scale_keys, &Node::resize_scale_keys, times, values, cubic, count);
        return;
    }
    string_equals(path, "weights");
}
}

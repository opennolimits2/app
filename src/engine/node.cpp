#include "engine/node.hpp"

#include "engine/allege.hpp"
#include "engine/light.hpp"
#include "engine/log_function.hpp"
#include "engine/node_owner.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/rotation_key_cache.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector_key_cache.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr auto INVALID_KEYS = NodeFlag::rotation_keys_invalid | NodeFlag::scale_keys_invalid | NodeFlag::translation_keys_invalid;

}

template <typename Key>
std::int32_t NodeRuntimeCacheNode::key_index(std::vector<Key> const& keys, double at_time) {
    auto const offset = std::ranges::lower_bound(keys, at_time, {}, &Key::time) - keys.begin();
    if (offset == 0) {
        return 0;
    }
    return static_cast<std::int32_t>(offset) - 1;
}

bool NodeRuntimeCacheNode::update(double new_time) {
    auto const* animated = node.get();
    if (animated == nullptr) {
        Tools::intern_error("invalid cacheNode");
    }
    auto const flags = animated->flags;
    if (has_flag(flags, NodeFlag::skinned)) {
        if (reset) {
            return false;
        }
        reset = false;
        world = Matrix4x3rm<float>::identity();
        hierarchy = Matrix4x3rm<float>::identity();
        local = Matrix4x3rm<float>::identity();
        parent_hierarchy = Matrix4x3rm<float>::identity();
        return true;
    }
    if (reset) {
        reset = false;
    }
    if (has_flag(flags, INVALID_KEYS)) {
        if (has_flag(flags, NodeFlag::rotation_keys_invalid)) {
            Tools::intern_error("Rot keys were not validated");
        }
        if (has_flag(flags, NodeFlag::scale_keys_invalid)) {
            Tools::intern_error("Scale keys were not validated");
        }
        Tools::intern_error("Trans keys were not validated");
    }
    Matrix4x3rm<float> const* parent_matrix = nullptr;
    auto parent_changed = false;
    if (parent != nullptr) {
        if (animated->parent != parent->node) {
            Tools::intern_error("invalid cacheNode");
        }
        if (parent->update(new_time) || parent->hierarchy != parent_hierarchy) {
            parent_hierarchy = parent->hierarchy;
            parent_changed = true;
        }
        parent_matrix = &parent->hierarchy;
    }
    auto const time_changed = static_cast<float>(new_time) != static_cast<float>(time);
    auto const was_dirty = dirty;
    if (!time_changed && !was_dirty) {
        if (!parent_changed) {
            return false;
        }
    } else {
        time = new_time;
        if (was_dirty) {
            dirty = false;
        } else {
            if (has_flag(animated->flags, INVALID_KEYS)) {
                Tools::intern_error("Animation Keys not validated");
            }
            if (animated->translation_cache.size() != animated->translation_keys.size()) {
                Tools::intern_error("Translation key cache was not updated correctly");
            }
            if (animated->rotation_cache.size() != animated->rotation_keys.size()) {
                Tools::intern_error("Rotation key cache was not updated correctly");
            }
            if (animated->scale_cache.size() != animated->scale_keys.size()) {
                Tools::intern_error("Scale key cache was not updated correctly");
            }
        }
        if (rotation_fixed) {
            local.rows[0] = {fixed_rotation.columns[0].x, fixed_rotation.columns[1].x, fixed_rotation.columns[2].x, 0};
            local.rows[1] = {fixed_rotation.columns[0].y, fixed_rotation.columns[1].y, fixed_rotation.columns[2].y, 0};
            local.rows[2] = {fixed_rotation.columns[0].z, fixed_rotation.columns[1].z, fixed_rotation.columns[2].z, 0};
        } else {
            auto const& keys = animated->rotation_keys;
            auto const& cache = animated->rotation_cache;
            if (keys.empty()) {
                local = Matrix4x3rm<float>::identity();
            } else if (static_cast<std::uint32_t>(keys.size()) == 1) {
                local = cache[0].matrix;
            } else {
                auto const index = key_index(keys, new_time);
                ASSERT_VECTOR_INDEX(static_cast<std::size_t>(static_cast<std::int64_t>(index)), cache.size());
                ASSERT_VECTOR_INDEX(static_cast<std::size_t>(static_cast<std::int64_t>(index)), keys.size());
                auto const& entry = cache[index];
                if (index + 1 >= static_cast<std::int32_t>(keys.size()) || keys[index].time == new_time) {
                    local = entry.matrix;
                } else if (keys[index + 1].time == new_time) {
                    local = cache[index + 1].matrix;
                } else {
                    auto const& next = cache[index + 1];
                    auto const rotation_flags = animated->flags;
                    Quaternion<float> rotation;
                    if (!has_flag(rotation_flags, NodeFlag::axis_rotation)) {
                        if (entry.time >= new_time || entry.inverse_duration == 0) {
                            rotation = entry.rotation;
                        } else if (next.time <= new_time) {
                            rotation = next.rotation;
                        } else {
                            auto const fraction = static_cast<float>((new_time - entry.time) * entry.inverse_duration);
                            if (has_flag(rotation_flags, NodeFlag::squad_rotation)) {
                                rotation.squad(fraction, entry.squad_from, entry.squad_from_control, entry.squad_to_control, entry.squad_to);
                            } else {
                                rotation.slerp(fraction, entry.rotation, next.rotation);
                            }
                        }
                    } else if (entry.time >= new_time || entry.inverse_duration == 0) {
                        rotation = entry.rotation;
                    } else if (next.time <= new_time) {
                        rotation = next.rotation;
                    } else {
                        auto const fraction = static_cast<float>((new_time - entry.time) * entry.inverse_duration);
                        auto const& next_key = keys[index + 1].key;
                        auto const half_angle = next_key.angle * fraction * 0.5f;
                        auto const sine = std::sin(half_angle);
                        auto const cosine = std::cos(half_angle);
                        auto const delta = Quaternion<float>{
                            .x = next_key.axis.x * sine,
                            .y = next_key.axis.y * sine,
                            .z = sine * next_key.axis.z,
                            .w = cosine,
                        };
                        rotation = delta.product(entry.rotation);
                    }
                    rotation.to_matrix(local);
                }
            }
        }
        if (translation_fixed) {
            local.set_translation(fixed_translation);
        } else {
            auto const& cache = animated->translation_cache;
            auto const count = animated->translation_keys.size();
            if (count != 0 && static_cast<std::uint32_t>(count) == 1) {
                local.set_translation(cache[0].value);
            } else if (count != 0) {
                auto const index = key_index(animated->translation_keys, new_time);
                ASSERT_VECTOR_INDEX(static_cast<std::size_t>(static_cast<std::int64_t>(index)), cache.size());
                auto const& entry = cache[index];
                if (entry.interpolates(index, count, new_time)) {
                    local.set_translation(interpolated_vector(cache, index, new_time, has_flag(animated->flags, NodeFlag::hermite_translation)));
                } else {
                    local.set_translation(entry.value);
                }
            }
        }
        auto scaled = true;
        Vector3<float> scale;
        if (scale_fixed) {
            scale = fixed_scale;
        } else {
            auto const& cache = animated->scale_cache;
            auto const count = animated->scale_keys.size();
            if (count == 0) {
                scaled = false;
            } else if (static_cast<std::uint32_t>(count) == 1) {
                scale = cache[0].value;
            } else {
                auto const index = key_index(animated->scale_keys, new_time);
                ASSERT_VECTOR_INDEX(static_cast<std::size_t>(static_cast<std::int64_t>(index)), cache.size());
                auto const& entry = cache[index];
                if (entry.interpolates(index, count, new_time)) {
                    scale = interpolated_vector(cache, index, new_time, has_flag(animated->flags, NodeFlag::hermite_scale));
                } else {
                    scale = entry.value;
                }
            }
        }
        if (scaled) {
            for (auto& row : local.rows) {
                row[0] = scale.x * row[0];
                row[1] = scale.y * row[1];
            }
            for (auto& row : local.rows) {
                row[2] = scale.z * row[2];
            }
        }
    }
    if (parent_matrix != nullptr) {
        hierarchy = *parent_matrix;
        hierarchy *= local;
    } else {
        hierarchy = local;
    }
    world = hierarchy;
    if (!has_flag(animated->flags, NodeFlag::without_pivot)) {
        world.translate_locally(-animated->pivot.x, -animated->pivot.y, -animated->pivot.z);
    }
    return true;
}

namespace {
constexpr double SMALLEST_KEY_DURATION = 0x1p-22;

}

template <typename Key>
void Node::verify_key_order(std::vector<Key> const& keys) {
    auto const count = keys.size();
    if (count < 2) {
        return;
    }
    for (std::size_t index = 1; index < count; ++index) {
        if (keys[index].time < keys[index - 1].time) {
            auto* const log = log_at_level(LogLevel::error);
            log("Keys not strictly weak ordered...\n");
            for (std::size_t listed = 0; listed < count; ++listed) {
                log("%g\n", keys[listed].time);
            }
            throw_runtime_exception("Keys not strictly weak ordered");
        }
    }
}

float Node::span_factor(double doubled_duration, double span, float tension) {
    return static_cast<float>(doubled_duration / span) * 0.5f * (1 - tension);
}

void Node::build_vector_key_cache(std::vector<VectorKeyFrame> const& keys, std::vector<VectorKeyCache>& cache, bool hermite) {
    auto const count = keys.size();
    cache.resize(count);
    if (count == 0) {
        return;
    }
    cache[0].value = keys[0].value;
    cache[0].inverse_duration = 0;
    cache[0].time = keys[0].time;
    for (std::size_t index = 0; index + 1 < count; ++index) {
        auto const& key = keys[index];
        auto const& next_key = keys[index + 1];
        auto& entry = cache[index];
        auto& next_entry = cache[index + 1];
        next_entry.value = next_key.value;
        next_entry.time = next_key.time;
        next_entry.inverse_duration = 0;
        auto const duration = next_key.time - key.time;
        if (duration > SMALLEST_KEY_DURATION) {
            entry.inverse_duration = 1.0 / duration;
        }
    }
    if (!hermite) {
        return;
    }
    auto const steps = count > 1 ? count : 1;
    for (std::size_t index = 0; index < steps; ++index) {
        auto const previous_index = index == 0 ? 0 : index - 1;
        auto const has_next = index + 1 < count;
        auto const& key = keys[index];
        auto const& next_key = has_next ? keys[index + 1] : key;
        auto& entry = cache[index];
        auto const& next = has_next ? cache[index + 1] : entry;
        auto const& after_next = index + 2 < count ? cache[index + 2] : next;
        auto const& previous = cache[previous_index];
        auto const outgoing_duration = next.time - entry.time;
        auto const previous_span = next.time - previous.time;
        auto const next_span = after_next.time - entry.time;
        if (outgoing_duration < SMALLEST_KEY_DURATION || previous_span < SMALLEST_KEY_DURATION || next_span < SMALLEST_KEY_DURATION) {
            entry.tangent_at_from = {};
            entry.tangent_at_to = {};
            continue;
        }
        auto const incoming = entry.value - previous.value;
        auto const outgoing = next.value - entry.value;
        auto const following = after_next.value - next.value;
        auto const doubled = outgoing_duration + outgoing_duration;
        auto const from_factor = span_factor(doubled, previous_span, key.tension);
        auto const from_incoming = from_factor * (key.continuity + 1) * (key.bias + 1);
        auto const from_outgoing = from_factor * (1 - key.continuity) * (1 - key.bias);
        entry.tangent_at_from = outgoing * from_outgoing + incoming * from_incoming;
        auto const to_factor = span_factor(doubled, next_span, next_key.tension);
        auto const to_outgoing = to_factor * (1 - next_key.continuity) * (next_key.bias + 1);
        auto const to_following = to_factor * (next_key.continuity + 1) * (1 - next_key.bias);
        entry.tangent_at_to = following * to_following + outgoing * to_outgoing;
    }
}

void Node::build_squad_controls(std::vector<RotationKeyFrame> const& keys, std::vector<RotationKeyCache>& cache, std::size_t count) {
    auto const steps = count > 1 ? count : 1;
    for (std::size_t index = 0; index < steps; ++index) {
        auto const previous_index = index == 0 ? 0 : index - 1;
        auto const has_next = index + 1 < count;
        auto const& key = keys[index];
        auto const& next_key = has_next ? keys[index + 1] : key;
        auto& entry = cache[index];
        auto const& next = has_next ? cache[index + 1] : entry;
        auto const& after_next = index + 2 < count ? cache[index + 2] : next;
        auto const outgoing_duration = next.time - entry.time;
        if (outgoing_duration < SMALLEST_KEY_DURATION) {
            entry.set_squad_controls_to_rotation();
            continue;
        }
        auto const& previous = cache[previous_index];
        auto const previous_span = next.time - previous.time;
        auto const next_span = after_next.time - entry.time;
        if (previous_span < SMALLEST_KEY_DURATION || next_span < SMALLEST_KEY_DURATION) {
            entry.set_squad_controls_to_rotation();
            continue;
        }
        auto const incoming = previous.rotation.conjugate().product(entry.rotation).log();
        auto const outgoing = entry.rotation.conjugate().product(next.rotation).log();
        auto const following = next.rotation.conjugate().product(after_next.rotation).log();
        auto const doubled = outgoing_duration + outgoing_duration;
        auto const from_factor = span_factor(doubled, previous_span, key.tension);
        auto const to_factor = span_factor(doubled, next_span, next_key.tension);
        auto const to_outgoing = to_factor * (1 - next_key.continuity) * (next_key.bias + 1);
        auto const to_following = to_factor * (next_key.continuity + 1) * (1 - next_key.bias);
        auto const to_tangent = following * to_following + outgoing * to_outgoing;
        entry.squad_from = entry.rotation;
        entry.squad_to = next.rotation;
        auto const from_incoming = (key.continuity + 1) * from_factor * (key.bias + 1);
        auto const from_outgoing = (1 - key.continuity) * from_factor * (1 - key.bias);
        auto const from_tangent = incoming * from_incoming + outgoing * from_outgoing;
        auto const from_control = ((from_tangent - outgoing) * 0.5f).exp();
        entry.squad_from_control = entry.rotation.product(from_control);
        auto const to_control = ((outgoing - to_tangent) * 0.5f).exp();
        entry.squad_to_control = next.rotation.product(to_control);
    }
}

Node::Node() = default;

Node::~Node() = default;

void Node::set_pivot(Vector3<float> const& value) {
    pivot = value;
    auto const centered = value.z == 0 && value.y == 0 && value.x == 0;
    flags = with_flag(flags, NodeFlag::without_pivot, centered);
}

void Node::build_key_caches() {
    if (has_flag(flags, NodeFlag::translation_keys_invalid)) {
        build_vector_key_cache(translation_keys, translation_cache, has_flag(flags, NodeFlag::hermite_translation));
        verify_key_order(translation_keys);
        flags &= ~NodeFlag::translation_keys_invalid;
    }
    if (has_flag(flags, NodeFlag::scale_keys_invalid)) {
        build_vector_key_cache(scale_keys, scale_cache, has_flag(flags, NodeFlag::hermite_scale));
        verify_key_order(scale_keys);
        flags &= ~NodeFlag::scale_keys_invalid;
    }
    if (!has_flag(flags, NodeFlag::rotation_keys_invalid)) {
        return;
    }
    flags &= ~NodeFlag::axis_rotation;
    auto const count = rotation_keys.size();
    rotation_cache.resize(count);
    if (count != 0) {
        auto accumulated = rotation_keys[0].key.rotation;
        auto& first = rotation_cache[0];
        first.rotation = accumulated;
        first.rotation.to_matrix(first.matrix);
        first.inverse_duration = 0;
        first.time = rotation_keys[0].time;
        for (std::size_t index = 0; index + 1 < count; ++index) {
            auto const& key = rotation_keys[index];
            auto const& next_key = rotation_keys[index + 1];
            if (next_key.key.angle >= engine::radians(180.0f)) {
                flags |= NodeFlag::axis_rotation;
            }
            accumulated = next_key.key.rotation.product(accumulated);
            auto& next_entry = rotation_cache[index + 1];
            next_entry.rotation = accumulated;
            next_entry.rotation.to_matrix(next_entry.matrix);
            next_entry.time = next_key.time;
            next_entry.inverse_duration = 0;
            auto const duration = next_key.time - key.time;
            if (duration > SMALLEST_KEY_DURATION) {
                rotation_cache[index].inverse_duration = 1.0 / duration;
            }
        }
        if ((flags & (NodeFlag::squad_rotation | NodeFlag::axis_rotation)) == NodeFlag::squad_rotation) {
            build_squad_controls(rotation_keys, rotation_cache, count);
        }
    }
    verify_key_order(rotation_keys);
    flags &= ~NodeFlag::rotation_keys_invalid;
}

template <typename Key>
void Node::merge_key_times(std::vector<Key> const& keys, bool valid, double* minimum, double* maximum) {
    std::int32_t const count = static_cast<std::int32_t>(keys.size());
    std::uint32_t first = 0;
    if (!valid) {
        *minimum = keys[0].time;
        *maximum = keys[0].time;
        first = 1;
    }
    for (std::uint32_t index = first; index != static_cast<std::uint32_t>(count); ++index) {
        auto const time = keys[index].time;
        if (time < *minimum) {
            *minimum = time;
            if (time > *maximum) {
                *maximum = time;
            }
        } else if (time > *maximum) {
            *maximum = time;
        }
    }
}

bool Node::time_range(double* minimum, double* maximum) const {
    *minimum = 0;
    *maximum = 0;
    bool valid = false;
    if (parent != nullptr) {
        double parent_minimum;
        double parent_maximum;
        valid = parent->time_range(&parent_minimum, &parent_maximum);
        if (valid) {
            *minimum = parent_minimum;
            *maximum = parent_maximum;
        }
    }
    if (static_cast<std::int32_t>(translation_keys.size()) > 0) {
        merge_key_times(translation_keys, valid, minimum, maximum);
        valid = true;
    }
    if (static_cast<std::int32_t>(rotation_keys.size()) > 0) {
        merge_key_times(rotation_keys, valid, minimum, maximum);
        valid = true;
    }
    return valid;
}

NodeOwnerReference create_node_owner() {
    return std::make_unique<NodeOwner>();
}

void Node::set_name(std::string const& value) {
    name = value;
}

void Node::set_name_text(char const* value) {
    name.assign(value);
}

void Node::set_parent(Node* new_parent) {
    if (new_parent != nullptr) {
        auto const* ancestor = new_parent;
        while (true) {
            if (ancestor == this) {
                return;
            }
            ancestor = ancestor->parent.get();
            if (ancestor == nullptr) {
                break;
            }
        }
    }
    if (new_parent != parent.get()) {
        parent = IntrusivePointer<Node>::retained(new_parent);
    }
}

void Node::assign_parent(Node* new_parent) {
    if (new_parent != parent.get()) {
        parent = IntrusivePointer<Node>::retained(new_parent);
    }
}

void Node::set_light(std::unique_ptr<Light>& replacement) {
    light = std::move(replacement);
}

void Node::set_owner(NodeOwnerReference& replacement) {
    owner = std::move(replacement);
}

void Node::resize_translation_keys(std::int32_t count, bool hermite) {
    auto const requested = static_cast<std::size_t>(static_cast<std::int64_t>(count));
    if (translation_keys.size() != requested) {
        flags |= NodeFlag::translation_keys_invalid;
        translation_keys.resize(requested);
    }
    if (hermite == has_flag(flags, NodeFlag::hermite_translation)) {
        return;
    }
    flags = with_flag(flags, NodeFlag::hermite_translation, hermite) | NodeFlag::translation_keys_invalid;
}

void Node::resize_rotation_keys(std::int32_t count, bool squad) {
    auto const requested = static_cast<std::size_t>(static_cast<std::int64_t>(count));
    if (rotation_keys.size() != requested) {
        flags |= NodeFlag::rotation_keys_invalid;
        rotation_keys.resize(requested);
    }
    if (squad == has_flag(flags, NodeFlag::squad_rotation)) {
        return;
    }
    flags = with_flag(flags, NodeFlag::squad_rotation, squad) | NodeFlag::rotation_keys_invalid;
}

void Node::resize_scale_keys(std::int32_t count, bool hermite) {
    auto const requested = static_cast<std::size_t>(static_cast<std::int64_t>(count));
    if (scale_keys.size() != requested) {
        flags |= NodeFlag::scale_keys_invalid;
        scale_keys.resize(requested);
    }
    if (hermite == has_flag(flags, NodeFlag::hermite_scale)) {
        return;
    }
    flags = with_flag(flags, NodeFlag::hermite_scale, hermite) | NodeFlag::scale_keys_invalid;
}

std::unique_ptr<Matrix4x3rm<float>> create_camera_transform() {
    auto transform = std::make_unique<Matrix4x3rm<float>>();
    transform->rows[0][0] = 1;
    transform->rows[1][1] = 1;
    transform->rows[2][2] = 1;
    return transform;
}

void Node::assign(Node const& source) {
    if (&source == this) {
        return;
    }
    auto const translation_count = static_cast<std::int32_t>(source.translation_keys.size());
    resize_translation_keys(translation_count, has_flag(source.flags, NodeFlag::hermite_translation));
    for (std::int32_t index = 0; index < translation_count; ++index) {
        flags |= NodeFlag::translation_keys_invalid;
        translation_keys[index] = source.translation_keys[index];
    }
    auto const rotation_count = static_cast<std::int32_t>(source.rotation_keys.size());
    resize_rotation_keys(rotation_count, has_flag(source.flags, NodeFlag::squad_rotation));
    for (std::int32_t index = 0; index < rotation_count; ++index) {
        flags |= NodeFlag::rotation_keys_invalid;
        rotation_keys[index] = source.rotation_keys[index];
    }
    auto const scale_count = static_cast<std::int32_t>(source.scale_keys.size());
    resize_scale_keys(scale_count, has_flag(source.flags, NodeFlag::hermite_scale));
    for (std::int32_t index = 0; index < scale_count; ++index) {
        flags |= NodeFlag::scale_keys_invalid;
        scale_keys[index] = source.scale_keys[index];
    }
    pivot = source.pivot;
    flags = source.flags | (flags & INVALID_KEYS);
    build_key_caches();
}

void Node::set_camera_transform(std::unique_ptr<Matrix4x3rm<float>>& source) {
    camera_transform = std::move(source);
}

void Node::clear_key_frames() {
    pivot = {};
    flags |= NodeFlag::without_pivot;
    if (!translation_keys.empty()) {
        flags |= NodeFlag::translation_keys_invalid;
        translation_keys.clear();
    }
    if (has_flag(flags, NodeFlag::hermite_translation)) {
        flags = (flags & ~NodeFlag::hermite_translation) | NodeFlag::translation_keys_invalid;
    }
    if (!rotation_keys.empty()) {
        flags |= NodeFlag::rotation_keys_invalid;
        rotation_keys.clear();
    }
    if (has_flag(flags, NodeFlag::squad_rotation)) {
        flags = (flags & ~NodeFlag::squad_rotation) | NodeFlag::rotation_keys_invalid;
    }
    if (!scale_keys.empty()) {
        flags |= NodeFlag::scale_keys_invalid;
        scale_keys.clear();
    }
    if (has_flag(flags, NodeFlag::hermite_scale)) {
        flags = (flags & ~NodeFlag::hermite_scale) | NodeFlag::scale_keys_invalid;
    }
    build_key_caches();
}
}

#include "engine/collada/animation_conversion.hpp"

#include "engine/collada/collada_conversion.hpp"
#include "engine/log_function.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
void NodeInstances::remove_invalid_channels() {
    for (auto count = channels.size(); count != 0; --count) {
        auto const* const problem = channels[count - 1]->time_line_problem();
        if (problem == nullptr) {
            continue;
        }
        log_leveled(LogLevel::warning, "%s\n", problem);
        channels.erase(channels.begin() + static_cast<std::ptrdiff_t>(count - 1));
    }
}

bool NodeInstances::next_time(double previous, double& next) const {
    auto found = false;
    next = 0.0;
    for (auto const& channel : channels) {
        for (auto const time : channel->times) {
            auto const greater = time > previous;
            auto const earlier = !found || time < next;
            found = greater || found;
            if (greater && earlier) {
                next = time;
            }
        }
    }
    return found;
}

void NodeInstances::apply_time(std::vector<std::unique_ptr<Transform>>& clones, engine::Node* node, double time) const {
    for (auto const& channel : channels) {
        Transform* clone = nullptr;
        for (auto const& candidate : clones) {
            if (candidate->sid == channel->name) {
                clone = candidate.get();
                break;
            }
        }
        if (clone == nullptr) {
            log_leveled(LogLevel::warning, "%s\n", "DAE Animation not matching any transforms");
            continue;
        }
        channel->apply(clone, time);
    }
    Matrix4x4<double> matrix;
    combined_transform(&clones, &matrix);
    set_key_frames_from_matrix(&matrix, node, time);
}

namespace {
using TransformReference = std::unique_ptr<Transform>;

template <typename Resize>
void collapse_constant_keys(std::vector<VectorKeyFrame> const& keys, float neutral, Resize resize) {
    auto const count = static_cast<std::int32_t>(keys.size());
    if (count == 0) {
        return;
    }
    auto const& first = keys[0].value;
    for (std::int32_t index = 1; index < count; ++index) {
        auto const& value = keys[index].value;
        if (value.x != first.x || value.y != first.y || value.z != first.z) {
            return;
        }
    }
    if (first.x != neutral || first.y != neutral) {
        if (count >= 2) {
            resize(1);
        }
        return;
    }
    auto const resized = first.z != neutral;
    if (!resized || count > 1) {
        resize(resized ? 1 : 0);
    }
}

void collapse_constant_rotation_keys(engine::Node* node) {
    auto const count = static_cast<std::int32_t>(node->rotation_keys.size());
    auto const* const elements = node->rotation_keys.data();
    if (count >= 2) {
        for (std::int32_t index = 1; index < count; ++index) {
            if (elements[index].key.angle != 0.0f) {
                return;
            }
        }
        node->resize_rotation_keys(elements[0].key.angle != 0.0f ? 1 : 0, false);
        return;
    }
    if (elements[0].key.angle != 0.0f) {
        return;
    }
    node->resize_rotation_keys(0, false);
}
}

void NodeInstances::convert_target(Node const* source, engine::Node* node) {
    remove_invalid_channels();
    std::vector<TransformReference> clones;
    clones.reserve(source->transforms.size());
    for (auto const& transform : source->transforms) {
        clones.push_back(transform->duplicate());
    }
    auto previous = -1.0;
    auto time = 0.0;
    while (next_time(previous, time)) {
        apply_time(clones, node, time);
        previous = time;
    }
    collapse_constant_keys(node->scale_keys, 1.0f, [&](std::int32_t count) { node->resize_scale_keys(count, false); });
    collapse_constant_keys(node->translation_keys, 0.0f, [&](std::int32_t count) { node->resize_translation_keys(count, false); });
    if (!source->transforms.empty()) {
        collapse_constant_rotation_keys(node);
    }
}
}

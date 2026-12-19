#pragma once

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/document.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/node.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
using AnimationChannelReference = std::unique_ptr<AnimationChannel>;

struct NodeInstances {
    std::vector<IntrusivePointer<engine::Node>> nodes;
    std::vector<AnimationChannelReference> channels;

    void remove_invalid_channels();
    bool next_time(double previous, double& next) const;
    void apply_time(std::vector<std::unique_ptr<Transform>>& clones, engine::Node* node, double time) const;
    void convert_target(Node const* source, engine::Node* node);
};

using NodeAnimationMap = std::map<Node const*, NodeInstances>;

bool read_source_times(Source const* source, std::vector<double>& times);
}

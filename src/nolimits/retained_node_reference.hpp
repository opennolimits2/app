#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "nolimits/model_post_processing.hpp"

namespace nolimits {
struct RetainedNodeReference {
    engine::Node* node;

    operator NodeReference() const {
        return NodeReference::retained(node);
    }
};
}

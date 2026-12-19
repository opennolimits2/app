#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "nolimits/model_post_processing.hpp"

namespace nolimits {
struct NodeParentLess {
    bool operator()(NodeReference const& left, NodeReference const& right) const {
        return left->parent.get() < right->parent.get();
    }
};
}

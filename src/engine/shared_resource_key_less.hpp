#pragma once

#include "engine/shared_resource_key.hpp"

namespace engine {
struct SharedResourceKeyLess {
    bool operator()(SharedResourceKey const& left, SharedResourceKey const& right) const {
        return left.less(right);
    }
};
}

#pragma once

#include "nolimits/scene_object_data.hpp"

#include <vector>

namespace nolimits {

struct SceneObjectLodNearer {
    bool operator()(SceneObjectLod const& left, SceneObjectLod const& right) const {
        return left.distance < right.distance;
    }
};

}

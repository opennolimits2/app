#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_face.hpp"

#include <functional>
#include <vector>

namespace engine {
struct StandardFaceMaterialLess {
    bool operator()(StandardFace const& left, StandardFace const& right) const {
        return std::less<RefObject const*>{}(left.material.get(), right.material.get());
    }
};
}

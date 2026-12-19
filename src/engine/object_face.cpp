#include "engine/object_face.hpp"

#include "engine/object_corner.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/wavefront_classes.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t INLINE_CORNER_CAPACITY = 4;
}

void ObjectFace::add_corner(ObjectCorner const& corner) {
    if (corner_count < INLINE_CORNER_CAPACITY) {
        inline_corners[corner_count] = corner;
    } else {
        extra_corners.push_back(corner);
    }
    ++corner_count;
}
}

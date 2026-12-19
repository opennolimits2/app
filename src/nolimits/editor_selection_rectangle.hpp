#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/edit_view.hpp"

namespace nolimits {
struct EditorSelectionRectangle {
    EditView* view;
    engine::Vector3<float> first_origin;
    engine::Vector3<float> first_direction;
    engine::Vector3<float> second_origin;
    engine::Vector3<float> second_direction;

    bool build_frustum(engine::Frustum* frustum) const;
};
}

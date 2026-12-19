#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct ScaleTransform;

struct ScaleTransform : Transform {
    std::array<double, 3> values;

    ScaleTransform()
        : Transform(TransformType::scale) {
    }
    std::unique_ptr<Transform> duplicate() const override;
    ScaleTransform* as_scale_transform() override;
};
}

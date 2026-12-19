#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct RotateTransform;

struct RotateTransform : Transform {
    std::array<double, 4> values;

    RotateTransform()
        : Transform(TransformType::rotate) {
    }
    std::unique_ptr<Transform> duplicate() const override;
    RotateTransform* as_rotate_transform() override;
};
}

#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct SkewTransform : Transform {
    std::array<double, 7> values;

    SkewTransform()
        : Transform(TransformType::skew) {
    }
    std::unique_ptr<Transform> duplicate() const override;
};
}

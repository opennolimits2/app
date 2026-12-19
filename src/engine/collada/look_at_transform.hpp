#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct LookAtTransform : Transform {
    std::array<double, 9> values;

    LookAtTransform()
        : Transform(TransformType::look_at) {
    }
    std::unique_ptr<Transform> duplicate() const override;
};
}

#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace engine {
struct XMLTagElement;
}

namespace engine::collada {
struct MatrixTransform;

struct MatrixTransform : Transform {
    std::array<double, 16> values = {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0};

    MatrixTransform()
        : Transform(TransformType::matrix) {
    }
    void write_to_tag(XMLTagElement* parent) const override;
    std::unique_ptr<Transform> duplicate() const override;
    MatrixTransform* as_matrix_transform() override;
};
}

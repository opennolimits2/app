#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct TranslateTransform;

struct TranslateTransform : Transform {
    std::array<double, 3> values;

    TranslateTransform()
        : Transform(TransformType::translate) {
    }
    std::unique_ptr<Transform> duplicate() const override;
    TranslateTransform* as_translate_transform() override;
};
}

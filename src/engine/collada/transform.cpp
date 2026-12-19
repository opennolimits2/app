#include "engine/collada/document.hpp"

#include "engine/collada/interpreter.hpp"
#include "engine/collada/matrix_transform.hpp"
#include "engine/collada/rotate_transform.hpp"
#include "engine/collada/scale_transform.hpp"
#include "engine/collada/translate_transform.hpp"

namespace engine::collada {
MatrixTransform* Transform::as_matrix_transform() {
    return nullptr;
}

ScaleTransform* Transform::as_scale_transform() {
    return nullptr;
}

TranslateTransform* Transform::as_translate_transform() {
    return nullptr;
}

RotateTransform* Transform::as_rotate_transform() {
    return nullptr;
}

void Transform::write_to_tag(XMLTagElement*) const {
}
}

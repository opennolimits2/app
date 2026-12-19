#include "engine/collada/rotate_transform.hpp"

#include "engine/collada/interpreter.hpp"

namespace engine::collada {
RotateTransform* RotateTransform::as_rotate_transform() {
    return this;
}
}

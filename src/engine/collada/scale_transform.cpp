#include "engine/collada/scale_transform.hpp"

#include "engine/collada/interpreter.hpp"

namespace engine::collada {
ScaleTransform* ScaleTransform::as_scale_transform() {
    return this;
}
}

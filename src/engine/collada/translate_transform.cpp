#include "engine/collada/translate_transform.hpp"

#include "engine/collada/interpreter.hpp"

namespace engine::collada {
TranslateTransform* TranslateTransform::as_translate_transform() {
    return this;
}
}

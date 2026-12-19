#include "engine/converted_triangle.hpp"

namespace engine {

void ConvertedTriangle::set_material(RefObject* replacement) {
    if (material.get() != replacement) {
        material = IntrusivePointer<RefObject>::retained(replacement);
    }
}

}

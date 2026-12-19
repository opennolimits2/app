#pragma once

#include "engine/nlvm/matrix4x4f_fields.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/ref_object.hpp"

#include <memory>
#include <new>

namespace engine::nlvm {

template <typename Fields>
void initialize_native_fields(Fields& fields) {
    fields.x.initialize();
    fields.y.initialize();
    fields.z.initialize();
    fields.owner_class = nullptr;
}

inline void initialize_native_fields(native::nlvm_::math3d::Matrix4x4fFields& fields) {
    fields.elements.initialize();
    fields.owner_class = nullptr;
    fields.constructor = nullptr;
}

}

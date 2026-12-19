#include "engine/nlvm/vector4f_fields.hpp"

#include "engine/nlvm/native_field_resolution.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
void Vector4fFields::initialize() {
    x.initialize();
    y.initialize();
    z.initialize();
    owner_class = nullptr;
    w.initialize();
}
}

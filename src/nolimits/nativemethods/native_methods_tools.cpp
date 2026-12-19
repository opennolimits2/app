#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/color.hpp"

#include <cmath>

namespace nolimits::nativemethods::com::nolimitscoaster {
using engine::nlvm::NativeContext;
using engine::nlvm::NativeField;

namespace {
void convert_vector_to_linear(VMState* state, NativeField const& first) {
    auto const scale = state->native_pop_float();
    auto const handle = state->native_pop_reference();
    if (handle == 0) {
        NativeContext const context{.state = state};
        throw_illegal_argument_exception(&context, "vec is null");
    }
    auto const converted = [scale](float value) {
        auto const limited = value > 0.0f ? std::fmin(value, 1.0f) : 0.0f;
        return scale * engine::srgb_to_linear(limited);
    };
    auto const components = state->object_field<engine::Vector3<float>>(handle, first.word);
    state->set_object_field(handle, first.word,
                            engine::Vector3<float>{.x = converted(components.x), .y = converted(components.y), .z = converted(components.z)});
}
}

template <>
void Tools_::ConvertToLinearFromSrgb<false>::run(VMState* state) {
    convert_vector_to_linear(state, vector3f_fields.x);
}

template <>
void Tools_::ConvertToLinearFromSrgb<true>::run(VMState* state) {
    convert_vector_to_linear(state, vector4f_fields.x);
}
}

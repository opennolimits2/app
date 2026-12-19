#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"
#include "nolimits/car.hpp"
#include "nolimits/final_render_model_loading.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::Train::Train() {
    coaster.initialize();
    train_index.initialize();
    onboard_sound.initialize();
    initialize_native_fields(matrix_fields);
    initialize_native_fields(vector3f_fields);
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
void Train::store_vector(VMState* state, std::uint32_t handle, float x, float y, float z) const {
    if (handle == 0) {
        return;
    }
    state->set_object_field(handle, vector3f_fields.x.word, engine::Vector3<float>{.x = x, .y = y, .z = z});
}

void Train::store_orientation_and_position(VMState* state, std::array<std::uint32_t, 4> const& handles, engine::Matrix4x3rm<double> const& frame) const {
    auto const& rows = frame.rows;
    store_vector(state, handles[0], -static_cast<float>(rows[0][2]), -static_cast<float>(rows[1][2]), -static_cast<float>(rows[2][2]));
    store_vector(state, handles[1], static_cast<float>(rows[0][1]), static_cast<float>(rows[1][1]), static_cast<float>(rows[2][1]));
    store_vector(state, handles[2], static_cast<float>(rows[0][0]), static_cast<float>(rows[1][0]), static_cast<float>(rows[2][0]));
    store_vector(state, handles[3], static_cast<float>(rows[0][3]), static_cast<float>(rows[1][3]), static_cast<float>(rows[2][3]));
}
}

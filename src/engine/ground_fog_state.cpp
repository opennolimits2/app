#include "engine/ground_fog_state.hpp"

#include "engine/bounding_volume.hpp"
#include "engine/fog.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/engine_option.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
void compute_ground_fog_state(Vector3<float> const* position, Plane<float> const* plane, float height, std::array<Vector4<float>, 3>* state) {
    auto request = MatrixStateBit::inverse_transposed;
    update_matrix_state(request);
    (*state)[0] = {.x = position->x, .y = position->y, .z = position->z, .w = scaled_fog_density(height)};
    (*state)[1] = {.x = plane->normal.x, .y = plane->normal.y, .z = plane->normal.z, .w = plane->offset};
    (*state)[2] = MatrixState::current()->inverse_model_view_transposed * (*state)[1];
}

void compute_water_depth_state(std::array<Vector4<float>, 3>* state) {
    auto const* const render_switch = water_cutout_switch.get();
    auto const position = Vector3<float>{.x = render_switch->water_light.x,
                                         .y = render_switch->water_light.y,
                                         .z = render_switch->water_light.z};
    compute_ground_fog_state(&position, &render_switch->plane, render_switch->water_light.w, state);
}

void push_water_depth_state(std::array<Vector4<float>, 3> const* state) {
    saved_ground_fog_parameters() = (*state)[0];
    ground_fog_plane_world() = (*state)[1];
    ground_fog_plane() = (*state)[2];
    render_target_attachment_bits |= RenderTargetAttachmentBit::ground_fog;
    ground_fog_parameters() = (*state)[0];
}

void pop_water_depth_state() {
    auto& bits = render_target_attachment_bits;
    if (!has_flag(bits, RenderTargetAttachmentBit::ground_fog)) {
        return;
    }
    bits &= ~RenderTargetAttachmentBit::ground_fog;
    ground_fog_parameters() = saved_ground_fog_parameters();
    ground_fog_parameters().w = 0.0f;
}
}

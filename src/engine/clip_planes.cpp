#include "engine/clip_planes.hpp"

#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"

#include <cstdint>

namespace engine {
ClipPlanes::ClipPlanes(ClipPlanes const& other) : count(other.count) {
    for (std::int32_t index = 0; index < count; ++index) {
        planes[index] = other.planes[index];
    }
}

ClipPlanes& ClipPlanes::operator=(ClipPlanes const& other) {
    if (this == &other) {
        return *this;
    }
    count = other.count;
    for (std::int32_t index = 0; index < count; ++index) {
        planes[index] = other.planes[index];
    }
    return *this;
}

void set_clip_plane(Plane<float> const* plane) {
    auto request = MatrixStateBit::inverse_transposed;
    update_matrix_state(request);
    auto const& matrix = MatrixState::current()->inverse_model_view_transposed;
    Vector4<float> const vector = {.x = plane->normal.x, .y = plane->normal.y, .z = plane->normal.z, .w = plane->offset};
    mutable_clip_plane_state() = matrix * vector;
    engine::renderer_state_bits() |= RendererStateBit::clip_plane;
    render_target_attachment_bits |= RenderTargetAttachmentBit::clip_plane;
}

void clear_clip_plane() {
    mutable_clip_plane_state() = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    engine::renderer_state_bits() |= RendererStateBit::clip_plane;
    render_target_attachment_bits &= ~RenderTargetAttachmentBit::clip_plane;
}
}

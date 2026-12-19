#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

#include <cstdint>

namespace nolimits {

inline constexpr engine::Vector3<float> UPWARD_VECTOR = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
inline constexpr engine::Vector3<float> DOWNWARD_VECTOR = {.x = 0.0f, .y = 0.0f, .z = -1.0f};

inline void TrackMeshContext::add_tie_frame_beam(BoxBeamOption const* beam_options, engine::Matrix4x3rm<float> const& inverse,
                                                 engine::Matrix4x3rm<float> const& from_frame, engine::Vector3<float> const& from_point,
                                                 engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& to_point,
                                                 engine::Vector3<float> const& start_up, engine::Vector3<float> const& end_up, float size, float roll) const {
    auto from = transformed_point(from_frame, from_point);
    auto to = transformed_point(to_frame, to_point);
    from = transformed_point(inverse, from);
    to = transformed_point(inverse, to);
    auto* const material = output->tie_material();
    auto const copied_options = *beam_options;
    add_context_box_beam_with_up_vectors(material, &copied_options, &from, &to, true, &start_up, true, &end_up, size, size, roll);
}

}

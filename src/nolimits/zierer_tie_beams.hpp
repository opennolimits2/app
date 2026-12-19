#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

inline constexpr engine::Vector3<float> BACKWARD_VECTOR = {.x = 0.0f, .y = -1.0f, .z = 0.0f};

constexpr engine::Vector3<float> frame_point(float x, float y, float z) {
    return {.x = x, .y = y, .z = z};
}

inline BoxBeamOption zierer_tie_options(TrackMeshLevel level) {
    if (level == TrackMeshLevel::highest) {
        return BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;
    }
    if (level == TrackMeshLevel::high) {
        return BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;
    }
    return BoxBeamOption::noisy_texture;
}

inline engine::Matrix4x3rm<float> TrackMeshContext::inverted_frame() const {
    auto inverse = frame;
    inverse.invert_rigid();
    return inverse;
}

inline void TrackMeshContext::add_zierer_tube(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& from_frame,
                                              engine::Vector3<float> const& from_point, engine::Matrix4x3rm<float> const& to_frame,
                                              engine::Vector3<float> const& to_point, engine::Vector3<float> const& start_up,
                                              engine::Vector3<float> const& end_up, float radius) const {
    auto from = transformed_point(from_frame, from_point);
    auto to = transformed_point(to_frame, to_point);
    from = transformed_point(inverse, from);
    to = transformed_point(inverse, to);
    auto* const material = output->tie_material();
    add_context_tube(material, &from, &to, true, &start_up, true, &end_up, radius);
}

inline void TrackMeshContext::add_zierer_box(BoxBeamOption beam_options, engine::Vector3<float> const& from, engine::Vector3<float> const& to, float width,
                                             float height) const {
    auto* const material = output->tie_material();
    add_context_box_beam(material, &beam_options, &from, &to, width, height, 0.0f);
}

inline void TrackMeshContext::add_zierer_framed_box(BoxBeamOption beam_options, engine::Matrix4x3rm<float> const& inverse,
                                                    engine::Matrix4x3rm<float> const& from_frame, engine::Vector3<float> const& from_point,
                                                    engine::Matrix4x3rm<float> const& to_frame, engine::Vector3<float> const& to_point, float size) const {
    auto from = transformed_point(from_frame, from_point);
    auto to = transformed_point(to_frame, to_point);
    from = transformed_point(inverse, from);
    to = transformed_point(inverse, to);
    auto* const material = output->tie_material();
    add_context_box_beam_with_up_vectors(material, &beam_options, &from, &to, true, &UPWARD_VECTOR, true, &DOWNWARD_VECTOR, size, size, 0.0f);
}

inline void TrackStyle::place_zierer_tie_model(TrackMeshContext const* context, bool places_bolts,
                                                 char const* best_path, char const* normal_path) const {
    ModelPlacementParameters parameters;
    parameters.places_bolts = places_bolts;
    engine::FilePath const path(context->level == TrackMeshLevel::highest ? best_path : normal_path);
    place_model(context, &path, &parameters);
}

}

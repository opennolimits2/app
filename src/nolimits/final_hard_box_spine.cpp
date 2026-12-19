#include "nolimits/final_hard_box_spine.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/box_spine_material.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_profiles.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/rail_profile.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_profile_sweep.hpp"

#include <cstdint>

namespace nolimits {
void FinalHardBoxSpine::build(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
                                TrackSegmentBuildContext const* context, HardBoxSpineSettings const* settings, double length,
                                double start_position, double end_position, double texture_length, double profile_length, float width,
                                float height, float lateral_offset, float vertical_offset, std::int32_t level, RailSweepOutput* observer) {
    auto const& box_settings = settings->settings;
    auto const local_space = box_settings.local_space;
    auto const secondary_mesh_flag = box_settings.with_secondary_mesh;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const start_cap = box_settings.start_cap;
    auto const end_cap = box_settings.end_cap;
    auto const smooth_texture = box_settings.smooth_texture;
    RailProfile profile;
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, static_cast<double>(lateral_offset));
    auto const half_height = height * 0.5F;
    auto const half_width = width * 0.5F;
    profile.add_point({.x = -half_width, .y = half_height}, {}, 0.0f);
    profile.add_point({.x = half_width, .y = half_height}, {}, 0.0f);
    profile.add_point({.x = half_width, .y = -half_height}, {}, 0.0f);
    profile.add_point({.x = -half_width, .y = -half_height}, {}, 0.0f);
    profile.translate({.x = lateral_offset, .y = vertical_offset});
    profile.add_quad(0, 3, 2, 1);
    auto perimeter = width + width;
    perimeter = height * 2.0F + perimeter;
    auto const texture_scale = static_cast<double>(perimeter) / texture_length;
    profile.assign_texture_coordinates(static_cast<float>(!smooth_texture ? texture_scale * 0.5 : texture_scale), 0);
    profile.prepare_edges(false, true);
    if (count == 0) {
        return;
    }
    if (!(sweep.length > 0.001)) {
        return;
    }
    auto const sky_light_varies = track_sky_light_varies(count, track, track_length, sweep.length, sweep.start_position, sweep.end_position);
    engine::IntrusivePointer<engine::RefObject> material;
    if (settings->material != nullptr) {
        material = settings->material;
    } else {
        auto const material_settings = box_settings;
        auto computed = material_settings.spine_material(first_source, second_source, track, context, SpineMaterialSource::main, sky_light_varies);
        material.reset(computed.release_ownership());
    }
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    profile.sweep(builder, material.get(), count, step_count, track, local_space, start_cap, end_cap,
                  !smooth_texture, observer, track_length, sweep.length, sweep.start_position, sweep.end_position,
                  sweep.first_offset, sweep.second_offset, profile_length);
    if (engine::EngineInitParameters::instance().vertex_cache_size >= 1) {
        builder->mesh->reorder_vertices_by_first_use();
    }
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        if (material.get() != nullptr) {
            model->add_material(material.get(), true);
        }
        engine::ShaderFlag attach_flags{};
        attach_model(static_cast<engine::JobState*>(first_source), static_cast<PathTable*>(second_source), model, &attach_flags, level,
                     !local_space);
    }
    if (builder->mesh == nullptr) {
        return;
    }
    if (!secondary_mesh_flag) {
        return;
    }
    auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
    set_mesh_reference(secondary_mesh.get());
}
}

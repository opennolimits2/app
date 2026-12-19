#include "nolimits/final_render_element.hpp"

#include "engine/engine_initialization.hpp"
#include "nolimits/band_m_ring_list.hpp"
#include "nolimits/box_spine_material.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/rail_profile.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_profile_sweep.hpp"
#include "nolimits/track_sky_light.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
SpineMaterialSource material_source_from_kind(std::uint8_t kind) {
    if ((kind & 0xfe) == 2) {
        return kind == 3 ? SpineMaterialSource::unpainted_tie : SpineMaterialSource::rail;
    }
    return kind == 1 ? SpineMaterialSource::tie : SpineMaterialSource::main;
}
}

void FinalBoxSpine::build(void* first_source, void* second_source, Track const* track, std::int32_t ring_mode,
                            TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, std::int32_t level, double length,
                            double start_position, double end_position, double segment_spacing, double width, double first_extent,
                            double second_extent, double third_extent) {
    auto const kind = settings->kind;
    auto const wants_second_material = kind == 1 ? false : settings->second_material;
    auto const local_space = settings->local_space;
    auto const with_secondary_mesh = settings->with_secondary_mesh;
    auto const track_length = track->trace_length(TrackTrace::center);
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    engine::IntrusivePointer<engine::RefObject> first_material;
    engine::IntrusivePointer<engine::RefObject> second_material;
    std::int32_t material_count = 0;
    auto const material_source = material_source_from_kind(kind);
    if (length > 0.001) {
        auto const count = segment_count(SegmentRounding::nearest, length, segment_spacing);
        if (count != 0) {
            BandMRingListScope list_scope;
            auto& list = list_scope.list;
            auto const chamfered_profile = settings->chamfered_profile;
            auto const unchamfered = !chamfered_profile;
            auto const box_texture = settings->box_texture;
            list.half_width = static_cast<float>(width) * 0.5f;
            list.texture_scale = 1.0f / (static_cast<float>(static_cast<std::uint32_t>(ring_mode)) *
                                         static_cast<float>(length / static_cast<double>(count)));
            list.sky_light_alpha = 0xff;
            list.previous_variant = -1;
            list.ring_mode = ring_mode;
            list.chamfered_profile = chamfered_profile;
            list.rounded_profile = unchamfered ? settings->rounded_profile : 0;
            list.mirrored = settings->mirrored;
            list.inverted = settings->inverted;
            list.smooth_normals = unchamfered ? !box_texture : true;
            list.alternate_texture_layout = unchamfered && box_texture;
            list.linear_texture = true;
            list.start_cap = settings->start_cap;
            list.end_cap = settings->end_cap;
            auto const options = track_sky_light_varies(count, track, track_length, length, start_position, end_position);
            {
                auto const settings_copy = *settings;
                first_material = settings_copy.spine_material(first_source, second_source, track, context, material_source, options);
            }
            material_count = 1;
            if (wants_second_material) {
                auto const settings_copy = *settings;
                second_material = settings_copy.spine_material(first_source, second_source, track, context, SpineMaterialSource::tie, options);
                material_count = 2;
            }
            if (count >= 0) {
                for (std::int32_t index = 0; index <= count; ++index) {
                    auto const position = segment_boundary_position(index, count, track_length, length, start_position, end_position);
                    engine::Matrix4x3rm<float> frame;
                    track->single_precision_frame_at_distance(TrackTrace::center, position, !local_space, frame);
                    auto const sky_light_factor = track->sky_light_factor_at(TrackTrace::center, position);
                    auto const clamped = std::fmin(sky_light_factor, 1.0f);
                    auto const scaled = clamped * 255.0f;
                    auto const selected = sky_light_factor > 0.0f ? scaled : 0.0f;
                    auto const rounding = selected < 0.0f ? -0.49999988f : 0.5f;
                    list.sky_light_alpha = static_cast<std::int32_t>(selected + rounding);
                    list.append_ring(&frame, static_cast<float>(second_extent), static_cast<float>(third_extent), static_cast<float>(first_extent));
                }
            }
            list.build_mesh(builder, first_material.get(), second_material.get());
            std::array<engine::RefObject*, 2> const materials = {first_material.get(), second_material.get()};
            engine::ShaderFlag const attach_flags{};
            attach_mesh_with_materials(static_cast<engine::JobState*>(first_source), static_cast<PathTable*>(second_source),
                                       builder->mesh.get(), material_count, materials.data(), &attach_flags, level,
                                       !local_space);
        }
    }
    if (builder->mesh != nullptr && with_secondary_mesh) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

void FinalBoxSpine::sweep_beam_profile(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
                                       TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, RailProfile& profile,
                                       ProfileSweep const& sweep, double track_length, double texture_length, std::int32_t level) {
    auto const sky_light_varies = track_sky_light_varies(count, track, track_length, sweep.length, sweep.start_position, sweep.end_position);
    auto const settings_copy = *settings;
    auto material = settings_copy.spine_material(first_source, second_source, track, context, SpineMaterialSource::main, sky_light_varies);
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    profile.sweep(builder, material.get(), count, step_count, track, settings->local_space, settings->start_cap, settings->end_cap, true, nullptr,
                  track_length, sweep.length, sweep.start_position, sweep.end_position, sweep.first_offset, sweep.second_offset, texture_length);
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
                     !settings->local_space);
    }
    if (builder->mesh == nullptr || !settings->with_secondary_mesh) {
        return;
    }
    auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
    set_mesh_reference(secondary_mesh.get());
}
}

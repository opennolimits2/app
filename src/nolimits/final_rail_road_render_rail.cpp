#include "nolimits/final_rail_road_render_rail.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_profiles.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/rail_profile.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"

#include <cstdint>

namespace nolimits {
void FinalRailRoadRenderRail::build(void* first_source, void* second_source, Track const* track, bool local_space, std::int32_t count,
                                      std::int32_t ring_count, WearType, double length, double start_position, double end_position,
                                      double first_offset, double second_offset, double width, double scale, TubeFlag const* flags,
                                      std::int32_t level, bool apply_instancing_flags) {
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const build_flags = *flags;
    std::uint32_t options = track_sky_light_varies(count, track, track_length, length, start_position, end_position) ? 1u : 0u;
    engine::IntrusivePointer<engine::RefObject> material;
    MaterialTexturePath texture;
    texture.color = ~std::uint32_t{0};
    texture.adjusted_color = ~std::uint32_t{0};
    texture.surface_type = 0;
    texture.wear_index = 0;
    texture.texture_group = 0;
    {
        engine::FilePath rail_path("base:data/experimental/railroad/rail");
        texture.path.assign_moved(rail_path);
    }
    texture.texture_group |= 5;
    texture.surface_type = 0;
    texture.wear_index = 0;
    texture.color = ~std::uint32_t{0};
    texture.adjusted_color = ~std::uint32_t{0};
    if (has_flag(build_flags, TubeFlag::textured_with_height_map | TubeFlag::textured)) {
        options = (options & ~8u) | (has_flag(build_flags, TubeFlag::textured_with_height_map) ? 8u : 0u);
        std::uint16_t const slot_options = static_cast<std::uint16_t>(options | 0x40);
        material = cached_file_material(second_source, first_source, nullptr, &texture, &slot_options);
    } else {
        std::uint16_t const material_options = static_cast<std::uint16_t>(options);
        material = cached_colored_material(second_source, first_source, 0, ~std::uint32_t{0}, &material_options);
    }
    RailProfile profile;
    profile.build_rail_road_render_rail(width, scale, has_flag(build_flags, TubeFlag::mirrors_profile));
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    profile.sweep(builder, material.get(), count, ring_count, track, local_space, has_flag(build_flags, TubeFlag::start_cap),
                  has_flag(build_flags, TubeFlag::end_cap), true, nullptr, track_length, length, start_position, end_position, first_offset,
                  second_offset, profile.closed_length());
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
        attach_model(static_cast<engine::JobState*>(first_source), static_cast<PathTable*>(second_source), model, &attach_flags, level, apply_instancing_flags);
    }
    if (builder->mesh == nullptr) {
        return;
    }
    if (!has_flag(build_flags, TubeFlag::secondary_mesh)) {
        return;
    }
    auto const secondary_mesh = builder->mesh->create_secondary_mesh(has_flag(build_flags, TubeFlag::non_solid_secondary_mesh));
    set_mesh_reference(secondary_mesh.get());
}
}

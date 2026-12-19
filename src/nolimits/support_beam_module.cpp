#include "nolimits/support_beams_build.hpp"

#include "engine/allege.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_module.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/supports.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr float MINIMUM_DIMENSION = 0.01f;
constexpr auto upper_flag_mask = static_cast<SupportFlag>(0x20000000);
constexpr auto render_layer_flag = static_cast<SupportFlag>(0x4000000);
constexpr std::uint32_t render_layers_without_flag = 0x1000;
constexpr std::uint32_t render_layers_with_flag = 0x10000;
constexpr std::int32_t HOLLOW_CACHE_INDEX = -1;

}

std::uint32_t Support::render_layers() const {
    return !has_flag(flags, render_layer_flag) ? render_layers_without_flag : render_layers_with_flag;
}

bool roll_mode_is_absolute(SupportFlag* flags) {
    *flags = *flags & SupportFlag::roll_mode;
    return *flags == SupportFlag::absolute_roll;
}

void Supports::build_beam_module(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                   CoasterStyleSettings* style_settings, SupportBeam* beam, FinalRenderModule* module, NLCoaster* owner) {
    SupportBeamFrames frames;
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    auto const delta_x = end.x - start.x;
    auto const delta_y = end.y - start.y;
    auto const delta_z = end.z - start.z;
    auto const squared_y = delta_y * delta_y;
    auto const squared_xy = delta_x * delta_x + squared_y;
    auto const squared_length = delta_z * delta_z + squared_xy;
    if (!(static_cast<double>(squared_length) >= 1e-6)) {
        return;
    }
    bool start_cap = false;
    bool end_cap = false;
    bool start_rounded = false;
    bool end_rounded = false;
    float start_angle = 0;
    float end_angle = 0;
    engine::Vector3<float> start_axis = {0, 0, 0};
    engine::Vector3<float> end_axis = {0, 0, 0};
    beam_joint(this, beam, beam->start_node, &start_cap, &start_angle, &start_axis, &start_rounded);
    beam_joint(this, beam, beam->end_node, &end_cap, &end_angle, &end_axis, &end_rounded);
    auto const joint_flags = beam->flags;
    if (has_flag(joint_flags, SupportFlag::open_start_cap)) {
        start_cap = false;
    }
    if (has_flag(joint_flags, SupportFlag::open_end_cap)) {
        end_cap = false;
    }
    SupportFooterColor color;
    color.tinted = false;
    color.color = static_cast<std::int32_t>(beam->resolved_color(style_settings, &color.tinted));
    color.wear_type = style_settings->wear_type;
    auto const marker_flags = beam->flags;
    if (module != nullptr && has_flag(marker_flags, SupportFlag::dims_tunnel)) {
        module->tinted = true;
    }
    auto const group = beam->group();
    auto const flags = beam->flags;
    auto const layers = beam->render_layers();
    auto const type = beam->type;
    auto const lower_flag = has_flag(joint_flags, SupportFlag::open_caps_for_lods);
    auto const upper_flag = has_flag(flags, upper_flag_mask);
    auto const tinted = has_flag(marker_flags, SupportFlag::dims_tunnel);
    float node_width = 0;
    float node_height = 0;
    bool levels_built = false;
    bool profile_beam = false;

    auto build_profile = [&](SupportProfileShape shape, float width, float height, float thickness, float length, std::int32_t cache_index,
                             std::uint32_t const* layers_pointer, engine::RefObject* pick_object) {
        auto roll_flags = beam->flags;
        auto const absolute_roll = roll_mode_is_absolute(&roll_flags);
        module->build_support_profile_levels(job_state, table, cache_index, shape, &color, &start_axis, start_rounded, start_angle, end_angle, width,
                                     height, thickness, beam->roll, length, &end_axis, end_rounded, &start, &end, start_cap, end_cap, lower_flag,
                                     absolute_roll, static_cast<std::uint8_t>(group), layers_pointer, pick_object);
    };

    switch (type) {
    case BeamType::pipe:
    case BeamType::steel_cable: {
        auto const cache_index = beam->cache_index;
        ASSERT(module != nullptr);
        auto const diameter = engine::clamped(beam->diameter(), MINIMUM_DIMENSION, 2.0f);
        std::uint32_t render_layers = layers;
        module->build_support_tube_levels(job_state, table, cache_index, type, &color, &start, &end, diameter, start_angle, end_angle, start_cap,
                                  end_cap, lower_flag, &start_axis, start_rounded, &end_axis, end_rounded, static_cast<std::uint8_t>(group),
                                  upper_flag, &render_layers);
        node_width = beam->diameter();
        levels_built = true;
        break;
    }
    case BeamType::looping_box_beam:
    case BeamType::box_beam: {
        auto const cache_index = beam->cache_index;
        ASSERT(module != nullptr);
        auto const dimensions = beam->dimensions();
        std::uint32_t render_layers = layers;
        build_profile(SupportProfileShape::box, engine::clamped(dimensions.x, MINIMUM_DIMENSION, 2.0f), engine::clamped(dimensions.y, MINIMUM_DIMENSION, 2.0f), 0, 0, cache_index, &render_layers, nullptr);
        auto const built = beam->dimensions();
        node_width = built.x;
        node_height = built.y;
        levels_built = true;
        profile_beam = true;
        break;
    }
    case BeamType::l_beam: {
        auto const cache_index = beam->cache_index;
        ASSERT(module != nullptr);
        auto const dimensions = beam->dimensions();
        auto const width = engine::clamped(dimensions.x, MINIMUM_DIMENSION, 2.0f);
        auto const height = engine::clamped(dimensions.y, MINIMUM_DIMENSION, 2.0f);
        auto const thickness = i_profile_flange_thickness(width, height);
        std::uint32_t render_layers = layers;
        build_profile(SupportProfileShape::l_beam, width, height, thickness, 0, cache_index, &render_layers, nullptr);
        auto const built = beam->dimensions();
        node_width = built.x;
        node_height = built.y;
        levels_built = true;
        profile_beam = true;
        break;
    }
    case BeamType::i_beam: {
        auto const cache_index = beam->cache_index;
        ASSERT(module != nullptr);
        auto const dimensions = beam->dimensions();
        auto const width = engine::clamped(dimensions.x, MINIMUM_DIMENSION, 2.0f);
        auto const height = engine::clamped(dimensions.y, MINIMUM_DIMENSION, 2.0f);
        auto const thickness = hollow_profile_wall_thickness(width, height);
        std::uint32_t render_layers = layers;
        build_profile(SupportProfileShape::i_beam, width, height, thickness, 0, cache_index, &render_layers, nullptr);
        auto const built = beam->dimensions();
        node_width = built.x;
        node_height = built.y;
        levels_built = true;
        profile_beam = true;
        break;
    }
    case BeamType::c_beam: {
        auto const cache_index = beam->cache_index;
        ASSERT(module != nullptr);
        auto const dimensions = beam->dimensions();
        auto const width = engine::clamped(dimensions.x, MINIMUM_DIMENSION, 2.0f);
        auto const height = engine::clamped(dimensions.y, MINIMUM_DIMENSION, 2.0f);
        auto const thickness = h_profile_flange_thickness(width, height);
        std::uint32_t render_layers = layers;
        build_profile(SupportProfileShape::c_beam, width, height, thickness, 0, cache_index, &render_layers, nullptr);
        auto const built = beam->dimensions();
        node_width = built.x;
        node_height = built.y;
        levels_built = true;
        profile_beam = true;
        break;
    }
    case BeamType::wooden_beam: {
        auto const cache_index = beam->cache_index;
        ASSERT(module != nullptr);
        auto const dimensions = beam->dimensions();
        std::uint32_t render_layers = layers;
        build_profile(SupportProfileShape::wooden, engine::clamped(dimensions.x, MINIMUM_DIMENSION, 2.0f), engine::clamped(dimensions.y, MINIMUM_DIMENSION, 2.0f), 0, 0, cache_index, &render_layers, nullptr);
        break;
    }
    case BeamType::wooden_catwalk:
    case BeamType::steel_spine: {
        auto roll_flags = beam->flags;
        auto const absolute_roll = roll_mode_is_absolute(&roll_flags);
        std::uint32_t render_layers = layers;
        create_support_profile_entity(render_entities, job_state, table, &color, &start, &end, start_cap, end_cap, beam->size.x, beam->size.y, start_angle,
                                      end_angle, beam->roll, beam->accumulated_length, lower_flag, &start_axis, start_rounded, &end_axis, end_rounded,
                                      absolute_roll, static_cast<std::uint8_t>(group), type == BeamType::steel_spine, &render_layers, tinted);
        break;
    }
    case BeamType::rounded_hollow_beam:
    case BeamType::hollow_beam: {
        ASSERT(module != nullptr);
        auto const dimensions = beam->dimensions();
        auto const rounded_thickness = dimensions.y * 0.23f + dimensions.x;
        auto const thickness = type == BeamType::hollow_beam ? dimensions.x : rounded_thickness;
        std::uint32_t render_layers = 0x40000;
        build_profile(type == BeamType::hollow_beam ? SupportProfileShape::hollow : SupportProfileShape::rounded_hollow, dimensions.x, dimensions.y, thickness, beam->accumulated_length, HOLLOW_CACHE_INDEX, &render_layers,
                      beam->second_pick_object.get());
        break;
    }
    default:
        break;
    }

    auto const node_count = beam->beam_nodes.size();
    if (node_count == 0) {
        return;
    }
    auto const* const nodes = beam->beam_nodes.data();
    for (std::size_t index = 0; index != node_count; ++index) {
        auto* const node = nodes[index].get();
        auto const node_type = node->node_type;
        if (is_bolted_beam_node(node_type)) {
            std::uint32_t render_layers = render_layers_without_flag;
            build_support_generated_node(render_entities, job_state, table, beam, node, tinted, &render_layers, owner);
            continue;
        }
        if (levels_built && node_type == BeamNodeType::flange) {
            create_support_beam_node_entity(render_entities, job_state, table, node_width, node_height, &color, profile_beam, beam, node, tinted, owner);
        }
    }
}
}

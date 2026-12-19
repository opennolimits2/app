#include "nolimits/support_footer_build.hpp"

#include "engine/allege.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_explicit_elements.hpp"
#include "nolimits/final_render_footer.hpp"
#include "nolimits/final_render_footer_instanced.hpp"
#include "nolimits/final_render_instanced_model.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_moveable_universal_lod_object3.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/final_render_static_lod_object2_create_interface.hpp"
#include "nolimits/final_render_static_lod_object3.hpp"
#include "nolimits/final_render_static_lod_object3_create_interface.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t MAXIMUM_LEVELS = 3;
constexpr auto MINIMUM_VISIBLE_DISTANCE = 140.0f;
constexpr auto MAXIMUM_VISIBLE_DISTANCE = 1000.0f;
constexpr auto NEAR_SQUARED_VISIBLE_DISTANCE = 1600.0f;
constexpr auto MIDDLE_SQUARED_VISIBLE_DISTANCE = 6400.0f;
constexpr auto CACHED_HEIGHT_STEP = 0.15f;

struct FooterDescriptionSource {
    FooterType type;
    SupportNodeMainBeam const* beam;
    float width;
    float height;
    FooterConnectionStyle connection_style;
    bool has_mount;
    bool has_bolt_ring;
    float mount_offset;
    engine::Vector3<float> direction;
    std::int32_t color;
    WearType wear_type;
    bool tinted;

    static FooterDescriptionSource describe(SupportFooterColor const* color, SupportNodeMainBeam const* beam, FooterType type,
                                            FooterConnectionStyle connection_style, float width, float height);
};

FooterDescriptionSource FooterDescriptionSource::describe(SupportFooterColor const* color, SupportNodeMainBeam const* beam, FooterType type,
                                                          FooterConnectionStyle connection_style, float width, float height) {
    auto const has_beam = beam->beam != nullptr;
    auto const rectangular = beam->rectangular;
    auto const uses_trailing_flags = type == FooterType::wood_square || type == FooterType::wood_round;
    auto const beam_extent = has_beam && beam->beam->type == BeamType::wooden_beam ? beam->beam->size.y : beam->size;
    FooterDescriptionSource source = {
        .type = type,
        .beam = beam,
        .width = width,
        .height = height,
        .connection_style = connection_style == FooterConnectionStyle::extended_a || connection_style == FooterConnectionStyle::extended_b
                                ? connection_style
                                : FooterConnectionStyle::simple,
        .has_mount = has_beam && uses_trailing_flags && rectangular && connection_style != FooterConnectionStyle::simple,
        .has_bolt_ring = has_beam && !uses_trailing_flags,
        .mount_offset = beam_extent * 0.5f,
        .direction = beam->direction,
        .color = color->color,
        .wear_type = color->wear_type,
        .tinted = color->tinted,
    };
    if (type == FooterType::wood_round) {
        auto const steps = std::floor(height / CACHED_HEIGHT_STEP) + 1.0f;
        auto const whole = engine::saturating_truncation(steps);
        source.height = static_cast<float>(whole) * CACHED_HEIGHT_STEP;
        source.direction = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        source.color = -1;
        source.tinted = false;
    }
    return source;
}

void describe_footer_level(SupportFooterDescription& description, FooterDescriptionSource const& source, std::int32_t level) {
    auto const nearest = level == 0;
    description.level_of_detail = level;
    description.type = source.type;
    description.width = source.width;
    description.height = source.height;
    description.connection_style = source.connection_style;
    description.has_mount = nearest && source.has_mount;
    description.has_bolt_ring = source.has_bolt_ring;
    description.has_detailed_beam = nearest && source.beam->beam != nullptr;
    switch (level) {
    case 0:
        description.model_color_detail = ModelColorDetail::full;
        break;
    case 1:
        description.model_color_detail = ModelColorDetail::without_color_map;
        break;
    default:
        description.model_color_detail = ModelColorDetail::flat_color;
        break;
    }
    description.mount_offset = source.mount_offset;
    description.beam_size = source.beam->size;
    description.beam_rectangular = source.beam->rectangular;
    description.beam_direction = source.direction;
    description.applies_instancing_flags = source.type != FooterType::wood_round;
    description.has_secondary_mesh = nearest;
    description.cached = source.type == FooterType::wood_round;
    description.color.color = source.color;
    description.color.wear_type = source.wear_type;
    description.color.tinted = source.tinted;
}

}

void FinalRenderFooterInstancedData::add_element(engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table,
                                                   SupportFooterDescription const* description, engine::Vector3<float> const* position, float rotation,
                                                   float value) {
    auto const index = element_count;
    ASSERT(index < MAXIMUM_LEVELS);
    element_count = index + 1;
    elements[static_cast<std::size_t>(index)].build_support_footer_element(context, target, table, description, position, rotation, value);
}

void FinalRenderStaticLODObject3::add_support_footer_level(float squared_visible_distance, engine::JobState* context, GameObjectRegistrationTarget* target,
                                                             PathTable* table, SupportFooterDescription const* description,
                                                             engine::Vector3<float> const* position, float rotation, float value) {
    std::int32_t const index = level_of_detail_count;
    ASSERT(index < MAXIMUM_LEVELS);
    level_of_detail_distances[static_cast<std::size_t>(index)] = squared_visible_distance;
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_support_footer_element(context, target, table, description, position, rotation, value);
}

std::shared_ptr<FinalRenderFooterInstancedData> find_or_create_footer_instanced_data(std::int32_t description_count,
                                                                                       SupportFooterDescription const* descriptions, bool* created) {
    ASSERT(static_cast<std::uint32_t>(description_count - 1) < 3);
    auto& entries = final_render_footer_instanced_data();
    for (auto const& entry : entries) {
        auto matches = true;
        for (std::int32_t index = 0; index != description_count; ++index) {
            auto const& first = entry->descriptions[static_cast<std::size_t>(index)];
            auto const& second = descriptions[index];
            auto const colors_differ =
                first.color.color != second.color.color || first.color.wear_type != second.color.wear_type || first.color.tinted != second.color.tinted;
            auto const same = first.level_of_detail == second.level_of_detail && first.type == second.type &&
                              first.connection_style == second.connection_style && first.width == second.width && first.height == second.height &&
                              first.has_mount == second.has_mount && first.has_bolt_ring == second.has_bolt_ring &&
                              first.has_detailed_beam == second.has_detailed_beam && first.model_color_detail == second.model_color_detail &&
                              first.mount_offset == second.mount_offset && first.beam_size == second.beam_size &&
                              first.beam_rectangular == second.beam_rectangular && first.beam_direction.x == second.beam_direction.x &&
                              first.beam_direction.y == second.beam_direction.y && first.beam_direction.z == second.beam_direction.z &&
                              first.applies_instancing_flags == second.applies_instancing_flags &&
                              first.has_secondary_mesh == second.has_secondary_mesh && first.cached == second.cached && !colors_differ;
            if (!same) {
                matches = false;
                break;
            }
        }
        if (matches) {
            *created = false;
            return entry;
        }
    }
    auto entry = std::make_shared<FinalRenderFooterInstancedData>();
    for (auto& description : entry->descriptions) {
        description.initialize_defaults();
    }
    if (description_count >= 1) {
        std::copy_n(descriptions, description_count, entry->descriptions.begin());
    }
    entries.push_back(entry);
    *created = true;
    return entry;
}

engine::IntrusivePointer<engine::Entity> create_support_footer_entity(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table,
                                                              engine::Vector3<float> const* position, SupportFooterColor const* color,
                                                              SupportNodeMainBeam const* beam, FooterType type, FooterConnectionStyle connection_style,
                                                              float rotation, float ground_height, float value, std::uint32_t const* size_flag) {
    auto* const context = job_state;
    engine::IntrusivePointer<engine::Entity> result;
    auto diameter = 0.0f;
    if (beam->beam == nullptr) {
        diameter = type == FooterType::wood_square || type == FooterType::wood_round ? 0.333375f : 0.8f;
    } else {
        auto const rectangular = beam->rectangular;
        auto factor = rectangular ? 1.75f : 2.0f;
        if (type == FooterType::steel_round || type == FooterType::wood_round) {
            factor = rectangular ? 2.5f : 1.75f;
        } else if (type == FooterType::wood_square) {
            factor = rectangular ? 2.5f : 2.0f;
        }
        diameter = engine::propagating_maximum(beam->size * factor, 0.25f);
    }
    auto const scaled_distance = diameter * 230.0f;
    auto visible_distance = scaled_distance;
    if (scaled_distance < MINIMUM_VISIBLE_DISTANCE) {
        visible_distance = MINIMUM_VISIBLE_DISTANCE;
    } else if (scaled_distance > MAXIMUM_VISIBLE_DISTANCE) {
        visible_distance = MAXIMUM_VISIBLE_DISTANCE;
    }
    auto const far_distance = visible_distance * visible_distance;
    auto const height = position->y - ground_height;
    auto const source = FooterDescriptionSource::describe(color, beam, type, connection_style, diameter, height);
    std::array<SupportFooterDescription, 3> descriptions;
    auto const level_count = type == FooterType::wood_round || type == FooterType::steel_round ? 3 : 2;
    for (std::int32_t level = 0; level != level_count; ++level) {
        describe_footer_level(descriptions[static_cast<std::size_t>(level)], source, level);
    }
    engine::GameObject* object = nullptr;
    if (type == FooterType::wood_round) {
        bool created = false;
        auto const data = find_or_create_footer_instanced_data(3, descriptions.data(), &created);
        if (created) {
            data->add_element(context, target, table, &descriptions[0], position, rotation, value);
            data->add_element(context, target, table, &descriptions[1], position, rotation, value);
            data->add_element(context, target, table, &descriptions[2], position, rotation, value);
            FinalRenderExplicitElements explicit_elements;
            for (std::int64_t index = 0; index < data->element_count; ++index) {
                explicit_elements.append(&data->elements[static_cast<std::size_t>(index)]);
            }
            data->model.build(context, &explicit_elements);
        }
        auto* const instanced = new FinalRenderFooterInstanced(data);
        result.reset(instanced);
        instanced->levels[0].elements = data->element(0);
        instanced->levels[0].squared_visible_distance = NEAR_SQUARED_VISIBLE_DISTANCE;
        instanced->levels[1].elements = data->element(1);
        instanced->levels[1].squared_visible_distance = MIDDLE_SQUARED_VISIBLE_DISTANCE;
        instanced->levels[2].elements = data->element(2);
        instanced->levels[2].squared_visible_distance = far_distance;
        instanced->apply_instanced_model(&data->model);
        object = static_cast<engine::GameObject*>(result.get());
    } else if (type == FooterType::steel_round) {
        auto* const lod_object = new FinalRenderStaticLODObject3();
        result.reset(lod_object);
        lod_object->level_of_detail_distances[0] = NEAR_SQUARED_VISIBLE_DISTANCE;
        lod_object->level_of_detail_count = 1;
        lod_object->elements[0].build_support_footer_element(context, target, table, &descriptions[0], position, rotation, value);
        lod_object->add_support_footer_level(MIDDLE_SQUARED_VISIBLE_DISTANCE, context, target, table, &descriptions[1], position, rotation, value);
        lod_object->add_support_footer_level(far_distance, context, target, table, &descriptions[2], position, rotation, value);
        FinalRenderStaticLODObject3CreateInterface create_interface(lod_object);
        lod_object->apply_instanced_model(context, &create_interface);
        object = lod_object;
    } else {
        auto* const lod_object = new FinalRenderStaticLODObject2();
        result.reset(lod_object);
        lod_object->level_of_detail_distances[0] = NEAR_SQUARED_VISIBLE_DISTANCE;
        lod_object->level_of_detail_count = 1;
        lod_object->elements[0].build_support_footer_element(context, target, table, &descriptions[0], position, rotation, value);
        std::int32_t const second_index = lod_object->level_of_detail_count;
        ASSERT(second_index < 2);
        lod_object->level_of_detail_distances[static_cast<std::size_t>(second_index)] = far_distance;
        lod_object->level_of_detail_count = static_cast<std::int8_t>(second_index + 1);
        lod_object->elements[static_cast<std::size_t>(second_index)].build_support_footer_element(context, target, table, &descriptions[1], position,
                                                                                                  rotation, value);
        FinalRenderStaticLODObject2CreateInterface create_interface(lod_object);
        lod_object->apply_instanced_model(context, &create_interface);
        object = lod_object;
    }
    auto* const moving = dynamic_cast<engine::MovingObject*>(object);
    if (moving != nullptr) {
        engine::Matrix4x3rm<float> frame = {
            .rows = {{{1.0f, 0.0f, 0.0f, position->x}, {0.0f, 1.0f, 0.0f, position->y}, {0.0f, 0.0f, 1.0f, position->z}}}};
        frame.rotate_locally_around_y(-rotation);
        moving->set_local_frame(&frame);
        moving->update_hierarchy(true, false, 0);
    }
    object->set_render_layers(*size_flag);
    return result;
}

}

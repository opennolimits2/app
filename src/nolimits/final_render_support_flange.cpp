#include "nolimits/final_render_support_flange.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_moveable_lod_object2_create_interface.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_static_lod_object2_create_interface.hpp"
#include "nolimits/final_render_support_flange_moveable.hpp"
#include "nolimits/final_render_support_flange_static.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/supports.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t STATIC_ELEMENT_COUNT_LINE = 0x128;
constexpr std::int32_t MOVEABLE_ELEMENT_COUNT_LINE = 0x16a;
constexpr std::int32_t MAXIMUM_LEVEL_COUNT = 2;
constexpr std::int32_t MAXIMUM_SIDES = 32;
constexpr std::int32_t MINIMUM_SIDES = 6;
constexpr auto large_flag = static_cast<SupportFlag>(0x4000000);
constexpr std::int32_t NO_CACHE_INDEX = -1;

std::int32_t flange_side_count(float width, bool profile_beam) {
    if (profile_beam) {
        return 0;
    }
    auto const scaled = width * 50.0f;
    auto const offset = scaled < 0.0f ? -0.49999988f : 0.5f;
    auto const rounded = static_cast<std::int32_t>(scaled + offset);
    auto const limited = rounded < MAXIMUM_SIDES ? rounded : MAXIMUM_SIDES;
    return limited > MINIMUM_SIDES ? limited : MINIMUM_SIDES;
}

std::int32_t far_side_count(std::int32_t sides) {
    auto const halved = static_cast<std::uint32_t>(sides) >> 1;
    return static_cast<std::int32_t>(halved > static_cast<std::uint32_t>(MINIMUM_SIDES) ? halved : static_cast<std::uint32_t>(MINIMUM_SIDES));
}

template <typename Object, std::int32_t count_line>
NLFinalRenderElement* begin_level(Object* object, float distance) {
    ASSERT(object->level_of_detail_count < MAXIMUM_LEVEL_COUNT);
    auto const index = static_cast<std::size_t>(object->level_of_detail_count);
    object->level_of_detail_distances[index] = distance;
    object->level_of_detail_count = static_cast<std::int8_t>(index + 1);
    return &object->elements[index];
}

template <typename Object, std::int32_t count_line>
void build_flange_levels(Object* object, engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table,
                         SupportFooterColor const* color, bool profile_beam, engine::Matrix4x3rm<float> const* frame, bool position_flag, float width,
                         float height, float sky_light_factor, bool before_end, bool is_static) {
    auto const sides = flange_side_count(width, profile_beam);
    auto const larger = width < height ? height : width;
    begin_level<Object, count_line>(object, larger * 1200.0f)->build_support_flange_element(job_state, target, table, color, profile_beam,
                                 frame, position_flag, width, height, sky_light_factor, before_end, false, sides, true, true, 0, is_static);
    begin_level<Object, count_line>(object, larger * 9000.0f)->build_support_flange_element(job_state, target, table, color, profile_beam,
                                 frame, position_flag, width, height, sky_light_factor, before_end, false, far_side_count(sides), false, false, 1,
                                 is_static);
}
}

void FinalRenderSupportFlangeStatic::build_flange(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table,
                                                    SupportFooterColor const* color, bool profile_beam, engine::Matrix4x3rm<float> const* frame,
                                                    bool position_flag, float width, float height, float sky_light_factor, bool before_end,
                                                    std::uint32_t const* layers) {
    build_flange_levels<FinalRenderSupportFlangeStatic, STATIC_ELEMENT_COUNT_LINE>(this, job_state, target, table, color, profile_beam, frame,
                                                                                     position_flag, width, height, sky_light_factor, before_end, true);
    {
        FinalRenderStaticLODObject2CreateInterface create_interface(this);
        apply_instanced_model(job_state, &create_interface);
    }
    set_render_layers(*layers);
}

void FinalRenderSupportFlangeMoveable::build_flange(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table,
                                                      SupportFooterColor const* color, bool profile_beam, engine::Matrix4x3rm<float> const* frame,
                                                      bool position_flag, float width, float height, float sky_light_factor, bool before_end,
                                                      std::uint32_t const* layers) {
    build_flange_levels<FinalRenderSupportFlangeMoveable, MOVEABLE_ELEMENT_COUNT_LINE>(this, job_state, target, table, color, profile_beam, frame,
                                                                                         position_flag, width, height, sky_light_factor, before_end,
                                                                                         false);
    {
        FinalRenderMoveableLODObject2CreateInterface create_interface(this);
        build_and_apply_instanced_model(job_state, &create_interface);
    }
    set_render_layers(*layers);
}

void create_support_beam_node_entity(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table, float width, float height,
                                     SupportFooterColor const* color, bool profile_beam, SupportBeam* beam, SupportBeamNode* node, bool tinted,
                                     NLCoaster* coaster) {
    auto const relative_position = node->relative_position;
    engine::Matrix4x3rm<float> frame;
    SupportBeamFrames frames;
    beam->frame_at(relative_position, frame, &frames);
    auto const render_layers = !has_flag(node->flags, large_flag) ? 0x1000 : 0x10000;
    auto const cache_index = beam->cache_index;
    auto const position_flag = relative_position > 0.0f;
    auto const before_end = relative_position < 1.0f;
    if (coaster != nullptr && cache_index != NO_CACHE_INDEX) {
        auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(cache_index));
        auto const& tracks = coaster->tracks;
        ASSERT_VECTOR_INDEX(index, tracks.size());
        engine::IntrusivePointer<FinalRenderSupportFlangeMoveable> const object{new FinalRenderSupportFlangeMoveable};
        GameObjectRegistrationTarget target = {.track_host = tracks.data() +index};
        auto sky_light_factor = 1.0f;
        if (tinted) {
            sky_light_factor = engine::srgb_to_linear(0.135f);
        }
        std::uint32_t const layers = render_layers;
        object->build_flange(job_state, &target, table, color, profile_beam, &frame, position_flag, width, height, sky_light_factor,
                             before_end, &layers);
        object->update_hierarchy(true, false, 0);
        (tracks.data() +index)->host_object(object.get());
        if (tinted) {
            apply_support_tint(object.get());
        }
        return;
    }
    engine::IntrusivePointer<FinalRenderSupportFlangeStatic> const object{new FinalRenderSupportFlangeStatic};
    GameObjectRegistrationTarget target = {.render_entities = &render_entities};
    auto sky_light_factor = 1.0f;
    if (tinted) {
        sky_light_factor = engine::srgb_to_linear(0.135f);
    }
    std::uint32_t const layers = render_layers;
    object->build_flange(job_state, &target, table, color, profile_beam, &frame, position_flag, width, height, sky_light_factor,
                         before_end, &layers);
    append_to_render_entities(render_entities, object.get());
    if (tinted) {
        apply_support_tint(object.get());
    }
}
}

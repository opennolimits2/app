#include "nolimits/final_render_catwalk_support.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_lod_object3_create_interface.hpp"
#include "nolimits/support_beams_build.hpp"

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t MAXIMUM_LEVEL_COUNT = 3;
constexpr auto MINIMUM_SIZE = 0.01f;
}

void FinalRenderCatwalkSupport::build_support(engine::JobState* job_state, PathTable* table, SupportFooterColor const* color, engine::Vector3<float> const* start,
                                                engine::Vector3<float> const* end, bool start_cap, bool end_cap, float start_size, float end_size,
                                                float unused_thickness, float start_angle, float end_angle, float unused_roll, float length, bool lower_flag,
                                                engine::Vector3<float> const* start_axis, bool start_rounded, engine::Vector3<float> const* end_axis,
                                                bool end_rounded, bool, std::uint8_t, bool is_type_ten, std::uint32_t const* layers) {
    auto const add_level = [this](float distance) {
        ASSERT(level_of_detail_count < MAXIMUM_LEVEL_COUNT);
        auto const index = static_cast<std::size_t>(level_of_detail_count);
        level_of_detail_distances[index] = distance;
        level_of_detail_count = static_cast<std::int8_t>(index + 1);
        return &elements[index];
    };
    if (is_type_ten) {
        add_level(FLT_MAX)->build_catwalk_support_element(job_state, table, CatwalkSupportMaterialLevel::near_view, true, color, start, end,
                                      start_size, end_size, unused_thickness, start_angle, end_angle, unused_roll, length, start_cap, end_cap,
                                      start_axis, start_rounded, end_axis, end_rounded, false, true, 0, 0, true);
    } else {
        add_level(900.0f)->build_catwalk_support_element(job_state, table, CatwalkSupportMaterialLevel::near_view, true, color, start, end,
                                      start_size, end_size, unused_thickness, start_angle, end_angle, unused_roll, length, start_cap, end_cap,
                                      start_axis, start_rounded, end_axis, end_rounded, false, false, 0, 0, true);
        auto const lower_enabled = !lower_flag;
        auto const lower_start_cap = lower_enabled && start_cap;
        auto const lower_end_cap = lower_enabled && end_cap;
        add_level(5625.0f)->build_catwalk_support_element(job_state, table, CatwalkSupportMaterialLevel::far_view, false, color, start, end,
                                      start_size, end_size, unused_thickness, start_angle, end_angle, unused_roll, length, lower_start_cap,
                                      lower_end_cap, start_axis, start_rounded, end_axis, end_rounded, false, false, 1, 1, true);
        add_level(FLT_MAX)->build_catwalk_support_element(job_state, table, CatwalkSupportMaterialLevel::far_view, false, color, start, end,
                                      start_size, end_size, unused_thickness, start_angle, end_angle, unused_roll, length, lower_start_cap,
                                      lower_end_cap, start_axis, start_rounded, end_axis, end_rounded, false, false, 2, 2, true);
    }
    {
        FinalRenderStaticLODObject3CreateInterface create_interface(this);
        apply_instanced_model(job_state, &create_interface);
    }
    set_render_layers(*layers);
}

void create_support_profile_entity(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table, SupportFooterColor const* color,
                                   engine::Vector3<float> const* start, engine::Vector3<float> const* end, bool start_cap, bool end_cap, float size_x,
                                   float size_y, float start_angle, float end_angle, float roll, float accumulated_length, bool lower_flag,
                                   engine::Vector3<float> const* start_axis, bool start_rounded, engine::Vector3<float> const* end_axis,
                                   bool end_rounded, bool absolute_roll, std::uint8_t group, bool is_type_ten, std::uint32_t const* layers,
                                   bool tinted) {
    engine::IntrusivePointer<FinalRenderCatwalkSupport> const object{new FinalRenderCatwalkSupport()};
    auto const end_size = engine::clamped(size_y, MINIMUM_SIZE, 2.0f);
    auto const start_size = engine::clamped(size_x, MINIMUM_SIZE, 2.0f);
    std::uint32_t const render_layers = *layers;
    object->build_support(job_state, table, color, start, end, start_cap, end_cap, start_size, end_size, 0.0f, start_angle, end_angle, roll,
                          accumulated_length, lower_flag, start_axis, start_rounded, end_axis, end_rounded, absolute_roll, group, is_type_ten, &render_layers);
    append_to_render_entities(render_entities, object.get());
    if (tinted) {
        apply_support_tint(object.get());
    }
}
}

#pragma once

#include "engine/game_object.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/final_render_static_lod_object3.hpp"
#include "nolimits/support_footer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct CoasterIntern;
struct PathTable;

struct FinalRenderCatwalkSupport : FinalRenderStaticLODObject3 {
    void build_support(engine::JobState* job_state, PathTable* table, SupportFooterColor const* color, engine::Vector3<float> const* start,
                       engine::Vector3<float> const* end, bool start_cap, bool end_cap, float start_size, float end_size, float unused_thickness,
                       float start_angle, float end_angle, float unused_roll, float length, bool lower_flag, engine::Vector3<float> const* start_axis,
                       bool start_rounded, engine::Vector3<float> const* end_axis, bool end_rounded, bool absolute_roll, std::uint8_t group, bool is_type_ten,
                       std::uint32_t const* layers);
};

enum class CatwalkSupportMaterialLevel {
    far_view = 1,
    near_view = 2,
};


}

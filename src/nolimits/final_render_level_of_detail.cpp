#include "nolimits/final_render_moveable_from_module.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_moveable_lod_object2.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/final_render_static_from_module.hpp"
#include "nolimits/final_render_static_lod_object1.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/final_render_static_lod_object3.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

void const* final_render_chain_advance_identifier() {
    static std::byte identifier{};
    return &identifier;
}
namespace {

template <typename Object>
std::int32_t select_by_box_distance(Object const& object, engine::ViewState const& view) {
    auto const squared_distance = object.bounding_box.squared_distance_to(view.level_of_detail_position);
    std::int32_t const count = object.level_of_detail_count;
    if (count < 1) {
        return -1;
    }
    auto const distance = view.level_of_detail_distance_scale * squared_distance + view.level_of_detail_distance_bias;
    auto const limit = static_cast<std::uint64_t>(static_cast<std::uint8_t>(count));
    std::uint64_t index = 0;
    do {
        if (distance < object.level_of_detail_distances.data()[index]) {
            return static_cast<std::int32_t>(index);
        }
        ++index;
    } while (index != limit);
    return -1;
}
}

std::int32_t FinalRenderStaticLODObject1::select_level_of_detail(engine::ViewState const& view) const {
    return select_by_box_distance(*this, view);
}

std::int32_t FinalRenderStaticLODObject2::select_level_of_detail(engine::ViewState const& view) const {
    return select_by_box_distance(*this, view);
}

std::int32_t FinalRenderStaticLODObject3::select_level_of_detail(engine::ViewState const& view) const {
    return select_by_box_distance(*this, view);
}

std::int32_t FinalRenderStaticFromModule::select_level_of_detail(engine::ViewState const& view) const {
    return select_by_box_distance(*this, view);
}

std::int32_t FinalRenderMoveableLODObject2::select_level_of_detail(engine::ViewState const& view) const {
    return select_by_box_distance(*this, view);
}

std::int32_t FinalRenderMoveableFromModule::select_level_of_detail(engine::ViewState const& view) const {
    return select_by_box_distance(*this, view);
}
}

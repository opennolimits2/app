#include "nolimits/final_render_station_gate_object.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/final_render_static_lod_object2_create_interface.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto FAR_SQUARED_VISIBLE_DISTANCE = 40000.0f;

constexpr std::int8_t MAXIMUM_LEVEL_OF_DETAIL_COUNT = 2;
}

void FinalRenderStationGateObject::build(engine::JobState* job_state, PathTable* table, CoasterStyleSettings* settings, CreationMesh* first,
                                           CreationMesh* second) {
    ASSERT(level_of_detail_count < MAXIMUM_LEVEL_OF_DETAIL_COUNT);
    auto index = static_cast<std::int64_t>(level_of_detail_count);
    level_of_detail_distances[static_cast<std::size_t>(index)] = second == nullptr ? FAR_SQUARED_VISIBLE_DISTANCE : 49.0f;
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_gate_lod_element(job_state, table, ModelColorDetail::full, settings, first, 0, true, true);
    if (second != nullptr) {
        ASSERT(level_of_detail_count < MAXIMUM_LEVEL_OF_DETAIL_COUNT);
        index = static_cast<std::int64_t>(level_of_detail_count);
        level_of_detail_distances[static_cast<std::size_t>(index)] = FAR_SQUARED_VISIBLE_DISTANCE;
        level_of_detail_count = static_cast<std::int8_t>(index + 1);
        elements[static_cast<std::size_t>(index)].build_gate_lod_element(job_state, table, ModelColorDetail::without_color_map, settings, second, 1, false, true);
    }
    {
        FinalRenderStaticLODObject2CreateInterface create_interface(this);
        apply_instanced_model(job_state, &create_interface);
    }
    set_render_layers(0x10000);
}
}

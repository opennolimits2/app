#include "nolimits/compute_detail_levels_task.hpp"

#include "engine/game_object.hpp"
#include "nolimits/park.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/scene_object.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint8_t raised_minimum_flag = 0x8;
}

void ComputeDetailLevelsTask::compute(std::int32_t const& begin, std::int32_t const& end) const {
    auto const last = end;
    for (auto index = begin; index < last; ++index) {
        auto const* tile = terrain->tiles[index].get();
        auto const raised = static_cast<std::uint8_t>(tile->resolution_flags & raised_minimum_flag);
        float level = 0;
        if (tile->is_intersect_mode() || (terrain->owner_park != nullptr && terrain->owner_park->paths->tile_hidden(index))) {
            level = raised == 0 ? 0.0f : 1.0f;
        } else {
            level = tile->detail_level(view, maximum_level, raised != 0);
        }
        auto& result = levels[index];
        result.level = level;
        result.raised_minimum = raised != 0;
    }
}
}

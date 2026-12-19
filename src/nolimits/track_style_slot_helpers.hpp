#pragma once

#include "engine/file_path.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

inline std::int32_t clamped_slot(std::int32_t requested, std::int32_t limit) {
    auto const limited = requested < limit ? requested : limit;
    return limited > 0 ? limited : 0;
}

template <typename Style>
engine::Vector2<float> const* rail_position_up_to(Style const* style, std::uint32_t index, std::uint32_t last_index) {
    if (index > last_index) {
        return nullptr;
    }
    return &style->rail_points[index];
}

inline engine::Vector3<double> constant_center_offset(double offset) {
    return {.x = 0, .y = offset, .z = 0};
}

inline engine::Vector3<float> local_point(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& frame, engine::Vector3<float> const& point) {
    return engine::transformed_point(inverse, engine::transformed_point(frame, point));
}

inline bool Segment::has_special_track() const {
    return track()->special_track() != nullptr;
}

}

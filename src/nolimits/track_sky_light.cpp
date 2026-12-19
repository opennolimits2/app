#include "nolimits/track_sky_light.hpp"

#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr auto NEGATIVE_ROUNDING_OFFSET = -0.49999988f;
}

std::uint32_t sky_light_color(float sky_light) {
    std::int32_t alpha;
    if (!(sky_light > 0.0f)) {
        alpha = 0;
    } else if (!(sky_light < 1.0f)) {
        alpha = 0xff;
    } else {
        auto const scaled = sky_light * 255.0f;
        auto const rounding = scaled < 0.0f ? NEGATIVE_ROUNDING_OFFSET : 0.5f;
        alpha = static_cast<std::int32_t>(scaled + rounding);
    }
    return 0xffffffU | ((static_cast<std::uint32_t>(alpha) & 0xffU) << 24);
}

bool track_sky_light_varies(std::int32_t count, Track const* track, double track_length, double range_length, double from, double to) {
    if (count < 1) {
        return false;
    }
    auto const limit = count + 1;
    for (std::int32_t index = 0; index != limit; ++index) {
        auto const distance = segment_boundary_position(index, count, track_length, range_length, from, to);
        if (track->sky_light_factor_at(TrackTrace::center, distance) != 1.0F) {
            return true;
        }
    }
    return false;
}

bool CreationMeshBuilder::apply_track_sky_light(Track const* track, TrackTrace trace_index, double distance, float* sky_light_factor) {
    auto const factor = track->sky_light_factor_at(trace_index, distance);
    if (sky_light_factor != nullptr) {
        *sky_light_factor = factor;
    }
    auto const scaled = factor * 255.0F;
    auto const rounding = !(scaled >= 0.0F) ? NEGATIVE_ROUNDING_OFFSET : 0.5F;
    auto const alpha = static_cast<std::int32_t>(scaled + rounding);
    color = 0xffffffU | (static_cast<std::uint32_t>(alpha) << 24);
    return factor != 1.0F;
}
}

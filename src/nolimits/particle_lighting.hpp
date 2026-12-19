#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_loaded_listener.hpp"
#include "nolimits/renderer_objects.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct AxisAlignedBoundingBox;
}

namespace nolimits {
struct ParticleLighting {
    std::int32_t sampled_frame = -1;
    bool samples_stale = true;
    std::uint16_t light_count = 0;
    engine::Vector3<float> directional_sum;
    engine::Vector3<float> secondary_color_sum;
    engine::Vector3<float> directional_color;
    engine::Vector4<float> directional_direction;
    std::vector<EngineOwnedLightSample> samples;
    std::array<EngineOwnedLightEntry, 8> entries;

    std::uint32_t lit_color(engine::Vector3<float> const* position, float exposure, std::int32_t alpha) const;
    void rebuild_light_samples(engine::ViewState* view_state);
    void queue_bounds(engine::ViewState* view_state, engine::AxisAlignedBoundingBox const* bounds);
    void add_directional_light(engine::LightEntity const& light);
};
}

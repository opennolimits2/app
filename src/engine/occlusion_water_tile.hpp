#pragma once

#include <cstdint>

namespace engine {

struct AxisAlignedBoundingBox;

struct OcclusionWaterTile {
    std::int32_t id = 0;

    OcclusionWaterTile() = default;
    explicit OcclusionWaterTile(std::int32_t initial_id) : id(initial_id) {}
    OcclusionWaterTile(OcclusionWaterTile const&) = delete;
    OcclusionWaterTile& operator=(OcclusionWaterTile const&) = delete;
    ~OcclusionWaterTile();

    static OcclusionWaterTile create(AxisAlignedBoundingBox const& box);
    void update(AxisAlignedBoundingBox const& box);
};

void release_occlusion_water_tile(std::int32_t& id);

}

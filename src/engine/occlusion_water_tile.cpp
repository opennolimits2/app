#include "engine/occlusion_water_tile.hpp"

#include "engine/allege.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/occlusion_culling.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
struct OcclusionTestBoxesGuard {
    OcclusionTestBoxesGuard() {
        lock_occlusion_test_boxes();
    }

    OcclusionTestBoxesGuard(OcclusionTestBoxesGuard const&) = delete;
    OcclusionTestBoxesGuard& operator=(OcclusionTestBoxesGuard const&) = delete;

    ~OcclusionTestBoxesGuard() {
        unlock_occlusion_test_boxes();
    }
};
}

OcclusionWaterTile OcclusionWaterTile::create(AxisAlignedBoundingBox const& box) {
    OcclusionTestBoxesGuard guard;
    auto& boxes = registered_occlusion_test_boxes();
    for (auto entry = boxes.begin(); entry != boxes.end(); ++entry) {
        if (entry->enabled == 0) {
            auto const claimed_id = static_cast<std::int32_t>(static_cast<std::uint32_t>(entry - boxes.begin()) + 1);
            entry->enabled = static_cast<std::uint32_t>(claimed_id);
            entry->box = box;
            return OcclusionWaterTile(claimed_id);
        }
    }
    auto const claimed_id = static_cast<std::int32_t>(boxes.size() + 1);
    boxes.push_back({.enabled = static_cast<std::uint32_t>(claimed_id), .box = box});
    return OcclusionWaterTile(claimed_id);
}

void release_occlusion_water_tile(std::int32_t& id) {
    if (id == 0) {
        return;
    }
    auto const index = static_cast<std::uint32_t>(id) - 1;
    id = 0;
    OcclusionTestBoxesGuard guard;
    auto& boxes = registered_occlusion_test_boxes();
    ASSERT(boxes.size() > index);
    boxes[index].enabled = 0;
}

void OcclusionWaterTile::update(AxisAlignedBoundingBox const& box) {
    if (id == 0) {
        return;
    }
    auto const index = static_cast<std::uint32_t>(id) - 1;
    OcclusionTestBoxesGuard guard;
    auto& boxes = registered_occlusion_test_boxes();
    ASSERT(boxes.size() > index);
    boxes[index].box = box;
}

OcclusionWaterTile::~OcclusionWaterTile() {
    if (id != 0) {
        release_occlusion_water_tile(id);
    }
}
}

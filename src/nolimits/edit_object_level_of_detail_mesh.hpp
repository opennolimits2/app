#pragma once

#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_object_draw_view.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct EditObjectLevelOfDetailMesh : engine::RefObject {
    ~EditObjectLevelOfDetailMesh() override;

    engine::AxisAlignedBoundingBox bounds = {};
    std::array<engine::IntrusivePointer<engine::StandardMesh>, 3> levels;
    std::array<float, 3> level_distances = {};
    std::int32_t forced_level = -1;

    void add_level(std::uint32_t index, float distance, engine::StandardMesh* mesh, bool forced);
};
}

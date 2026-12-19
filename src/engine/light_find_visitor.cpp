#include "engine/light_find_visitor.hpp"

#include "engine/dynamic_bit_set.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/light_game_object.hpp"

#include <cstddef>
#include <cstdint>
#include <new>

namespace engine {
LightFindVisitor::LightFindVisitor(OrientedBoundingBox const* box, DynamicBitSet* result) : box(box), result(result) {}

void LightFindVisitor::apply(GameObject*) {}

bool LightFindVisitor::accepts(GameObject* object) {
    auto* const light = static_cast<LightGameObject const*>(object)->light.get();
    if (!light->shadow_receivers_collected) {
        return false;
    }
    bool contained = false;
    if (!light->bounding_object.intersects_oriented_box(box, &contained)) {
        return false;
    }
    auto const bit = light->index;
    if (!(result->bit_count > bit)) {
        result->resize(bit + 1);
    }
    result->words[bit >> 6] |= std::uint64_t{1} << (bit & 63);
    return false;
}
}

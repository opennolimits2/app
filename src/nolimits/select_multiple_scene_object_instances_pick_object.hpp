#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/dummy_pick_object.hpp"
#include "nolimits/pick_move_type.hpp"

#include <cstdint>

namespace nolimits {
struct SelectMultipleSceneObjectInstancesPickObject : DummyPickObject {
    bool supports_move_type(PickMoveType type, std::uint64_t index) const override;
};
}

#include "nolimits/supports_owning_multi_object_pick_object.hpp"

#include "nolimits/supports.hpp"

namespace nolimits {
SupportsOwningMultiObjectPickObject::~SupportsOwningMultiObjectPickObject() {
    owner_supports = nullptr;
}
}

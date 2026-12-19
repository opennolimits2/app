#include "nolimits/prefab_support_component.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <cstdint>

namespace nolimits {
PrefabSupportComponent::~PrefabSupportComponent() = default;

void PrefabSupportComponent::set_prefab_index(std::int32_t index) {
    prefab_index = index;
}

void PrefabSupportComponent::clear_prefab_index() {
    prefab_index = -1;
}
}

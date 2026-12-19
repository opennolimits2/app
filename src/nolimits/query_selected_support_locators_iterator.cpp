#include "nolimits/query_selected_support_locators_iterator.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

QuerySelectedSupportLocatorsPickObjectIterator::QuerySelectedSupportLocatorsPickObjectIterator(NLCoaster* new_coaster)
    : coaster(new_coaster) {
}

QuerySelectedSupportLocatorsPickObjectIterator::~QuerySelectedSupportLocatorsPickObjectIterator() = default;

bool QuerySelectedSupportLocatorsPickObjectIterator::scene_objects_enabled() const {
    return false;
}

bool QuerySelectedSupportLocatorsPickObjectIterator::numbering_enabled() const {
    return false;
}

NLCoaster* QuerySelectedSupportLocatorsPickObjectIterator::restricted_coaster() const {
    return coaster;
}

std::size_t QuerySelectedSupportLocatorsPickObjectIterator::locator_count() const {
    return locators.size();
}

SupportHandle const* QuerySelectedSupportLocatorsPickObjectIterator::locator_at(std::size_t index) const {
    ASSERT_VECTOR_INDEX(index, locators.size());
    return locators.data() + index;
}

void QuerySelectedSupportLocatorsPickObjectIterator::visit(void* visited_object, std::int64_t, std::uint64_t sub) {
    auto* const pick = static_cast<PickObject*>(visited_object)->pick_at(sub);
    if (pick == nullptr) {
        return;
    }
    auto const* const component = pick->query_selectable_component();
    if (!component->selected) {
        return;
    }
    auto* const supports = coaster->supports.get();
    if (supports == nullptr) {
        return;
    }
    auto const* const identity = component->as_support();
    auto const locator = supports->to_handle(identity);
    if (locator.type == SupportHandleType::none) {
        return;
    }
    for (auto const& existing : locators) {
        if (existing.type == locator.type && existing.index == locator.index && existing.sub_index == locator.sub_index &&
            existing.rail_index == locator.rail_index) {
            return;
        }
    }
    locators.emplace_back(locator);
}
}

#include "nolimits/registered_object.hpp"

#include "nolimits/edit_object_draw_object.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

namespace nolimits {

std::vector<engine::IntrusivePointer<EditObjectDrawObject>>& unordered_object_registry() {
    static std::vector<engine::IntrusivePointer<EditObjectDrawObject>> registry;
    return registry;
}

std::vector<engine::IntrusivePointer<EditObjectDrawObject>>& ordered_object_registry() {
    static std::vector<engine::IntrusivePointer<EditObjectDrawObject>> registry;
    return registry;
}

void release_unordered_registered_object(EditObjectDrawObject* object) {
    auto& registry = unordered_object_registry();
    auto const position = std::ranges::find(registry, object, &engine::IntrusivePointer<EditObjectDrawObject>::get);
    if (position == registry.end()) {
        return;
    }
    auto const removed = std::move(*position);
    *position = std::move(registry.back());
    registry.pop_back();
}

void release_ordered_registered_object(EditObjectDrawObject* object) {
    auto& registry = ordered_object_registry();
    auto const position = std::find_if(registry.rbegin(), registry.rend(), [object](auto const& entry) { return entry.get() == object; });
    if (position == registry.rend()) {
        return;
    }
    auto const removed = std::move(*position);
    registry.erase(std::next(position).base());
}

}

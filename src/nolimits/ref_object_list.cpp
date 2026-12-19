#include "nolimits/ref_object_list.hpp"

#include "engine/allege.hpp"
#include "engine/entity.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
void RefObjectList::append(engine::RefObject* object) {
    elements.push_back(engine::IntrusivePointer<engine::RefObject>::retained(object));
}

void RefObjectList::merge(RefObjectList const& other) {
    if (&other == this) {
        return;
    }
    for (auto const& element : other.elements) {
        if (element != nullptr && !contains(element.get())) {
            elements.push_back(element);
        }
    }
}

void RefObjectList::remove(engine::RefObject* object) {
    auto const found = std::ranges::find_if(elements, [object](auto const& element) { return element.get() == object; });
    if (found != elements.end()) {
        elements.erase(found);
    }
}

bool RefObjectList::contains(engine::RefObject const* object) const {
    return std::ranges::any_of(elements, [object](auto const& element) { return element.get() == object; });
}

bool RefObjectList::empty() const {
    return elements.empty();
}

std::size_t RefObjectList::size() const {
    return elements.size();
}

engine::RefObject* RefObjectList::at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = elements.size();
    ASSERT_VECTOR_INDEX(position, count);
    return elements[position].get();
}
}

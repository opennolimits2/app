#include "engine/xml_tag_iterator.hpp"

#include "engine/xml.hpp"
#include "engine/xml_element.hpp"

namespace engine {
XMLTagElement* XMLTagIterator::next() {
    while (position != end) {
        auto const* child = position->get();
        ++position;
        auto* tag = child->as_tag_element();
        if (tag == nullptr) {
            continue;
        }
        if (name == nullptr || tag->name == *name) {
            return tag;
        }
    }
    return nullptr;
}

bool XMLTagIterator::has_next() const {
    auto copy = *this;
    return copy.next() != nullptr;
}
}

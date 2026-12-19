#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"

#include <cstddef>

namespace engine {
struct XMLTagElement;
struct XMLTextElement;
struct XMLCDataElement;

struct XMLElement {
    virtual ~XMLElement() = default;
    virtual void print(std::size_t depth) const = 0;
    virtual XMLTagElement* as_tag_element() const;
    virtual XMLTextElement* as_text_element() const;
    virtual XMLCDataElement* as_cdata_element() const;

};
}

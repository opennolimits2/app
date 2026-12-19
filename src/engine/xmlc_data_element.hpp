#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "engine/xml_element.hpp"

#include <cstddef>
#include <memory>
#include <string>

namespace engine {
struct XMLCDataElement;

struct XMLCDataElement : XMLElement {
    XMLCDataElement(std::string const& text) : text(text) {
    }

    std::string text;

    static std::unique_ptr<XMLCDataElement> create_copied(std::string const& text);

    void print(std::size_t depth) const override;
    XMLCDataElement* as_cdata_element() const override;
};
}

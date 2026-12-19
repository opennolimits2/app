#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "engine/xml.hpp"
#include "engine/xml_element.hpp"

#include <memory>
#include <string>

namespace engine {
struct XMLTagElement;

struct XMLTagIterator {
    std::unique_ptr<XMLElement> const* position = nullptr;
    std::unique_ptr<XMLElement> const* end = nullptr;
    std::string const* name = nullptr;

    XMLTagElement* next();
    bool has_next() const;
};
}

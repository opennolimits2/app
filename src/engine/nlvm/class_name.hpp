#pragma once

#include "engine/nlvm/nlvm_references.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace engine::nlvm {
struct ClassName {
    char const* text = nullptr;
    std::size_t length = 0;
    std::string cached_name;
    std::size_t name_hash = 0;

    ClassName() = default;
    explicit ClassName(ClassNameText const& name);
    ClassName(char const* source, std::size_t source_length);
    ClassName(std::string const& source, bool copy);
    ClassName* assign(ClassName const& other);
    bool equals(ClassName const& other) const;
    bool equals_string(std::string const& other) const;
    std::string to_string() const;
};

void slashes_to_dots(std::string& text);
void dots_to_slashes(std::string& text);
}

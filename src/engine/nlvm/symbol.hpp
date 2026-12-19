#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <string>
#include <unordered_set>

namespace engine::nlvm {
struct Symbol : RefObject {
    explicit Symbol(char const* text);
    explicit Symbol(std::string const& text);

    std::size_t hash = 0;
    std::string name;
};
}

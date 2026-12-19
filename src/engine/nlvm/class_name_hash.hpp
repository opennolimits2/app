#pragma once

#include "engine/nlvm/class_name.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace engine::nlvm {
struct ClassNameHash {
    using is_transparent = void;

    std::size_t operator()(std::string const& name) const;
    std::size_t operator()(ClassName const& name) const;
};
}

#pragma once

#include "engine/nlvm/class_name.hpp"

#include <array>
#include <string>
#include <vector>

namespace engine::nlvm {
struct ClassNameEqual {
    using is_transparent = void;

    bool operator()(std::string const& left, std::string const& right) const;
    bool operator()(std::string const& left, ClassName const& right) const;
    bool operator()(ClassName const& left, std::string const& right) const;
};
}

#pragma once

#include "engine/file_path.hpp"

#include <string>

namespace engine::nlvm {
struct ClassNameLess {
    bool operator()(std::string const& left, std::string const& right) const;
};
}

#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"

namespace nolimits {
struct PackageBuilderPathPair {
    engine::FilePath first_path;
    engine::FilePath second_path;

    PackageBuilderPathPair(engine::FilePath const& first, engine::FilePath const& second) : first_path(first), second_path(second) {}
};
}

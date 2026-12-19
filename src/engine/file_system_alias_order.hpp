#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"

#include <string>

namespace engine {
struct FileSystemAliasOrder {
    bool operator()(FilePath const& left, FilePath const& right) const {
        return left.text < right.text;
    }
};
}

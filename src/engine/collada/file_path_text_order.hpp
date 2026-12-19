#pragma once

#include "engine/collada/collada_export.hpp"
#include "engine/file_path.hpp"

#include <string>

namespace engine::collada {
struct FilePathTextOrder {
    bool operator()(FilePath const& left, FilePath const& right) const {
        return left.text < right.text;
    }
};
}

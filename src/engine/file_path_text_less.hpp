#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"

#include <string>

namespace engine {
struct FilePathTextLess {
    bool operator()(FilePath const& left, FilePath const& right) const {
        return left.text < right.text;
    }
};
}

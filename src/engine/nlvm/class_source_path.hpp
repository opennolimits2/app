#pragma once

#include "engine/file_path.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ClassSourcePath {
    FilePath path;
    bool is_class_root = false;
};
}

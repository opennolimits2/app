#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"

namespace engine {
struct FileNotFoundError : ErrorObject {
    explicit FileNotFoundError(FilePath const& file_path);
};
}

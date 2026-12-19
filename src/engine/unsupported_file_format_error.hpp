#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"

namespace engine {
struct UnsupportedFileFormatError : ErrorObject {
    UnsupportedFileFormatError(FilePath const& file_path, char const* text);
};
}

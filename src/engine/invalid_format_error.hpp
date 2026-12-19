#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"

#include <cstdint>

namespace engine {
struct InvalidFormatError : ErrorObject {
    InvalidFormatError(FilePath const& file_path, char const* text, std::int32_t code);
};
}

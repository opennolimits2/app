#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"

namespace engine {
ErrorObjectReference create_chunked_file_invalid_data_error(char const* message);
}

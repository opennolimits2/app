#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"

namespace engine {
struct ChunkedFileFileError : ErrorObject {
    ChunkedFileFileError(FilePath const& path, ErrorObject const& cause);
};
}

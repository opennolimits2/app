#include "engine/chunked_file_file_error.hpp"

namespace engine {
ChunkedFileFileError::ChunkedFileFileError(FilePath const& path, ErrorObject const& cause) {
    set_path(path);
    format_error_message("%s", cause.what());
}
}

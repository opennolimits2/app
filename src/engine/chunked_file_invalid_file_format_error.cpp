#include "engine/chunked_file_invalid_file_format_error.hpp"

namespace engine {
ChunkedFileInvalidFileFormatError::ChunkedFileInvalidFileFormatError(char const* message) {
    if (message != nullptr) {
        format_error_message("Invalid file format: %s", message);
        return;
    }
    format_error_message("Invalid file format");
}
}

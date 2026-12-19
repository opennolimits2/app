#include "engine/chunked_file_invalid_data_error.hpp"

namespace engine {
ChunkedFileInvalidDataError::ChunkedFileInvalidDataError(char const* message) {
    if (message != nullptr) {
        format_error_message("Invalid data: %s", message);
        return;
    }
    format_error_message("Invalid data");
}
}

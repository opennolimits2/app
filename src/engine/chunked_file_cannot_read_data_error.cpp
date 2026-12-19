#include "engine/chunked_file_cannot_read_data_error.hpp"

namespace engine {
ChunkedFileCannotReadDataError::ChunkedFileCannotReadDataError(char const* message) {
    if (message != nullptr) {
        format_error_message("Cannot read data: %s", message);
        return;
    }
    format_error_message("Cannot read data");
}
}

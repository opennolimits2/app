#include "engine/chunked_file_cannot_write_data_error.hpp"

namespace engine {
ChunkedFileCannotWriteDataError::ChunkedFileCannotWriteDataError(char const* message) {
    if (message != nullptr) {
        format_error_message("Cannot write data: %s", message);
        return;
    }
    format_error_message("Cannot write data");
}
}

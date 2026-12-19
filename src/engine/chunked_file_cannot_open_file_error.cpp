#include "engine/chunked_file_cannot_open_file_error.hpp"

namespace engine {
ChunkedFileCannotOpenFileError::ChunkedFileCannotOpenFileError(char const* message) {
    if (message != nullptr && message[0] != 0) {
        format_error_message("%s", message);
        return;
    }
    format_error_message("Cannot open file");
}
}

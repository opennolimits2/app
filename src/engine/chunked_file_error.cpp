#include "engine/chunked_file_invalid_data_error.hpp"

namespace engine {

ErrorObjectReference create_chunked_file_invalid_data_error(char const* message) {
    return created_error<ChunkedFileInvalidDataError>(message);
}

}

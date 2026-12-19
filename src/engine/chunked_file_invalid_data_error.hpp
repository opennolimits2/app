#pragma once

#include "engine/error_object.hpp"

namespace engine {
struct ChunkedFileInvalidDataError : ErrorObject {
    explicit ChunkedFileInvalidDataError(char const* message);
};
}

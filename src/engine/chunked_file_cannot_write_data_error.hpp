#pragma once

#include "engine/error_object.hpp"

namespace engine {
struct ChunkedFileCannotWriteDataError : ErrorObject {
    explicit ChunkedFileCannotWriteDataError(char const* message);
};
}

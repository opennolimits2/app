#pragma once

#include "engine/error_object.hpp"

namespace engine {
struct ChunkedFileCannotOpenFileError : ErrorObject {
    explicit ChunkedFileCannotOpenFileError(char const* message);
};
}

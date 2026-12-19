#pragma once

#include "engine/error_object.hpp"

namespace engine {
struct ChunkedFileCannotReadDataError : ErrorObject {
    explicit ChunkedFileCannotReadDataError(char const* message);
};
}

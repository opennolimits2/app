#pragma once

#include "engine/file_decode_exception.hpp"

namespace engine::autodesk {
struct Exception3DSLoader : FileDecodeException {
    using FileDecodeException::FileDecodeException;
};
}

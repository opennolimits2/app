#pragma once

#include <memory>

namespace engine::opengl {
struct GLReadColorPixelsCache;

using OwnedReadColorPixelsCache = std::unique_ptr<GLReadColorPixelsCache>;
}

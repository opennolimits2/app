#include "engine/texture_key.hpp"

#include "engine/engine_shutdown.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstring>
#include <vector>

namespace engine {
bool TextureKey::equals(TextureKey const& other) const {
    if (file_request != other.file_request) {
        return false;
    }
    if (placeholder.get() != other.placeholder.get()) {
        return false;
    }
    if (path.text != other.path.text) {
        return false;
    }
    if (format != other.format) {
        return false;
    }
    if (flags != other.flags) {
        return false;
    }
    return std::memcmp(options.values.data(), other.options.values.data(), options.values.size()) == 0;
}
}

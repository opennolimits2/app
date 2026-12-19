#include "engine/shared_resource_key.hpp"

#include "engine/allege.hpp"
#include "engine/job_state.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace engine {
void SharedResourceKey::append(std::size_t count, void const* data, bool separated) {
    if (count == 0) {
        return;
    }
    if (separated && !bytes.empty()) {
        bytes.push_back(0);
    }
    bytes.reserve(bytes.size() + count);
    auto const* const source = static_cast<std::uint8_t const*>(data);
    for (std::size_t index = 0; index < count; ++index) {
        bytes.push_back(source[index]);
    }
}

void SharedResourceKey::append_text(char const* text, bool separated) {
    append(std::strlen(text), text, separated);
}

bool SharedResourceKey::less(SharedResourceKey const& other) const {
    auto const size = bytes.size();
    auto const other_size = other.bytes.size();
    if (size < other_size) {
        return true;
    }
    if (size != other_size) {
        return false;
    }
    for (std::size_t index = 0; index < size; ++index) {
        if (bytes[index] < other.bytes[index]) {
            return true;
        }
        if (other.bytes[index] < bytes[index]) {
            return false;
        }
    }
    return false;
}
}

#pragma once

#include "engine/allege.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace engine {
struct SharedResourceKey {
    std::vector<std::uint8_t> bytes;

    bool less(SharedResourceKey const& other) const;
    void append(std::size_t count, void const* data, bool separated);
    void append_text(char const* text, bool separated);
};
}

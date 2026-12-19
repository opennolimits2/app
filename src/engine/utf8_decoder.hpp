#pragma once

#include <cstdint>
#include <vector>

namespace engine {
struct Utf8Decoder {
    char const* cursor = nullptr;
    bool invalid = false;

    std::uint32_t next();
};
}

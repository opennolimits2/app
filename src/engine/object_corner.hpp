#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct File;

struct ObjectCorner {
    std::int32_t position;
    std::int32_t normal;
    std::int32_t texture;

    void write(File* file, std::string& text) const;

private:
    static std::size_t as_index(std::int32_t value);
};
}

#pragma once

#include "engine/file_path.hpp"
#include "engine/shader_defines.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace engine::preprocessor {
struct SourceEntry {
    FilePath path;
    std::vector<char> buffer;
    std::uint64_t length = 0;
    std::uint64_t position = 0;
    std::int32_t line = 0;

    void unget(char character);
};
}

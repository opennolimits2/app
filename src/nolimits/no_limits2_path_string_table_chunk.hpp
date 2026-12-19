#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2PathStringTableChunk : ChunkedFileChunk {
    std::vector<std::string> strings;

    std::int32_t add_string(std::string const& text);

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    std::string const* path_string_at(std::uint32_t index);
};
}

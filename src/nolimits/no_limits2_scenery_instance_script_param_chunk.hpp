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

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::FilePath;

struct NoLimits2SceneryInstanceScriptParamChunk : ChunkedFileChunk {
    std::uint32_t type = 0;
    std::string name;
    bool bool_value = false;
    std::uint32_t integer_value = 0;
    double double_value = 0;
    std::string string_value;
    FilePath path_value;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}

#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

struct ParkFileSummary {
    std::string name;
    std::string description;
    engine::FilePath preview_image_path;
    bool loading_panel_at_bottom = true;
    std::array<std::uint8_t, 0x5> reserved_flags = {};

    bool read(engine::File* file);
};

}

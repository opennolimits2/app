#pragma once

#include <cstdint>
#include <ctime>

namespace engine {

struct FilePath;

}

namespace nolimits {

inline std::uint32_t swapped_red_and_blue(std::uint32_t value) {
    return (value & 0xff00ff00) | ((value & 0xff) << 16) | ((value >> 16) & 0xff);
}

void build_capture_path(std::int32_t kind, char const* base_name, bool with_timestamp, engine::FilePath* result);
void recover_screenshot_pixel(std::uint32_t& black_pixel, std::uint32_t white_pixel, bool swapped_channels);

}

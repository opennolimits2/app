#pragma once

#include <cstdint>

namespace engine {

void scale_float_image(std::int32_t source_width, std::int32_t source_height, float const* source, std::int32_t destination_width,
                       std::int32_t destination_height, float* destination, bool parallel);

}

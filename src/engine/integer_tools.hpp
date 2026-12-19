#pragma once

#include <cstdint>

namespace engine::Tools {

std::int32_t significant_bits(std::uint32_t value);
bool product_fits_in_32_bits(std::uint32_t first, std::uint32_t second);

}

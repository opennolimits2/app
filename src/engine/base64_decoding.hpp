#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

bool decode_base64(char const* text, std::vector<std::uint8_t>& bytes);
void encode_base64(std::uint8_t const* data, std::size_t size, std::string& text);

}

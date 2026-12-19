#pragma once

#include <cstdint>
#include <string>

namespace engine::nlvm {

char const* intermediate_opcode_name(std::uint32_t opcode, std::string* number_text);

}

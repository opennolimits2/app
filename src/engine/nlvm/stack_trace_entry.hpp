#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::nlvm {
struct StackTraceEntry {
    std::string class_name;
    std::string method_name;
    std::string signature;
    std::string source_file;
    std::uint32_t flags = 0;
    std::int32_t line = -1;
    bool is_public = false;
    bool system_class = false;
    bool flag_bit_fourteen = false;
};
}

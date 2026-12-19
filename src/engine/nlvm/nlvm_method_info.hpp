#pragma once

#include "engine/flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct File;
struct FilePath;
}

namespace engine::nlvm {
struct ClassFile;

enum class ApiDocumentationFlag : std::uint16_t {
    deprecated = 0x0001,
    deprecation_mask = 0x00ff,
    no_documentation = 0x0100,
    documentation_mask = 0xff00,
};
}

template <>
inline constexpr bool is_flag_enum<engine::nlvm::ApiDocumentationFlag> = true;

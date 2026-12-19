#pragma once

#include "engine/lowlevelshader/low_level_shader_instruction.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::lowlevelshader {
struct Operand;
struct ResolvedRegister;

struct Register {
    std::int32_t sign = 0;
    std::string identifier;
    std::array<std::uint8_t, 4> swizzle{};
    std::string index_identifier;
    std::string index_component;
    std::int32_t index_offset = 0;
    std::int32_t index = 0;
    RegisterType type{};
    bool indexed = false;

    Register positive_copy() const;
    void load_operand(Operand const& operand);
    void store_resolved(ResolvedRegister const& resolved);
};
}

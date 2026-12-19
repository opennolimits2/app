#pragma once

#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"

#include <cstdint>
#include <set>
#include <vector>

namespace engine::lowlevelshader {
struct LocalFrame {
    std::vector<LocalRegister> local_regs;
    std::int32_t temporary_count = 0;
    std::int32_t address_count = 0;

    void push_frame();
    void add_register(char const* const& name, std::int32_t address);
    void add_constant(char const* const& name, double value);
};
}

#pragma once

#include "engine/lowlevelshader/low_level_shader_instruction.hpp"

#include <array>
#include <cstdarg>
#include <cstdint>
#include <string>

namespace engine::lowlevelshader {
struct LowLevelShaderProgramCodeGenerator {
    std::string error_message;
    bool has_error = false;

    virtual ~LowLevelShaderProgramCodeGenerator() = default;
    void clear_error();
    void report_error_message(char const* message);
    void report_error_arguments(char const* format, std::va_list arguments);
    void report_error(char const* format, ...);
};
}

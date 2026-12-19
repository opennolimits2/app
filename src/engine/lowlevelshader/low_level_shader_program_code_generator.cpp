#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"

#include "engine/text_format.hpp"

#include <algorithm>
#include <cstdarg>

namespace engine::lowlevelshader {
void LowLevelShaderProgramCodeGenerator::clear_error() {
    has_error = false;
    error_message.clear();
}

void LowLevelShaderProgramCodeGenerator::report_error_message(char const* message) {
    if (has_error) {
        return;
    }
    has_error = true;
    error_message.assign(message);
}

void LowLevelShaderProgramCodeGenerator::report_error_arguments(char const* format, std::va_list arguments) {
    if (has_error) {
        return;
    }
    format_text_arguments(error_message, format, arguments);
    has_error = true;
}

void LowLevelShaderProgramCodeGenerator::report_error(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    report_error_arguments(format, arguments);
    va_end(arguments);
}
}

#pragma once

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/ly_preprocessor_scanner.hpp"
#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>

namespace engine {
struct LYPreprocessorParserInterface {
    virtual ~LYPreprocessorParserInterface() = default;
    virtual void report_error(std::int32_t line, char const* message) = 0;
    virtual LYPreprocessorScanner* scanner() const = 0;
    virtual void set_result(lypreprocessor::Expression const* expression) = 0;
    virtual lypreprocessor::Expression* create_const_int(std::int32_t value) = 0;
    virtual lypreprocessor::Expression* create_boolean_or(lypreprocessor::Expression const* left, lypreprocessor::Expression const* right) = 0;
    virtual lypreprocessor::Expression* create_boolean_and(lypreprocessor::Expression const* left, lypreprocessor::Expression const* right) = 0;
    virtual lypreprocessor::Expression* create_binary_alu(lypreprocessor::Expression const* left, char const* operation,
                                                          lypreprocessor::Expression const* right) = 0;
    virtual lypreprocessor::Expression* create_unary(char operation, lypreprocessor::Expression const* operand) = 0;
};
}

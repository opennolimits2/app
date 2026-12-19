#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"

namespace engine::lowlevelshader::parser {
void ConstantEvaluationContext::report_evaluation_error(ParserLocation const* location, char const* message) {
    auto copied_location = *location;
    parser->record_error(&copied_location, message);
}
}

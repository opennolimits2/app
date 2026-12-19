#pragma once

#include "engine/file_path.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/simple_parser.hpp"
#include "engine/shader_defines.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::preprocessor {

using Token = ShaderDefineToken;
using TokenType = ShaderDefineTokenType;
using TokenList = std::vector<Token>;
using Location = lowlevelshader::parser::ParserLocation;

enum class ConditionState {
    inactive,
    active,
    branch_taken,
};

struct Condition {
    ConditionState enabled = ConditionState::active;
    bool else_seen = false;
};

struct StringNode {
    std::string text;
};

struct Evaluation {
    std::int32_t value = 0;
    std::string error;
};

void tokens_to_text(TokenList const& tokens, std::string& text);
std::int32_t evaluate_expression(char const* text, FilePath const& path, std::string& error);

}

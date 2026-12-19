#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <memory>
#include <string>

namespace engine::pixelprocessor {
struct ParserImpl;

struct ParserReference {
    std::unique_ptr<ParserImpl> object = std::make_unique<ParserImpl>();

    std::string const& error_message() const;
    bool parse(JobState& job, char const* text, Program& program);
};
}

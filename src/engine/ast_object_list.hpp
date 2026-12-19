#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine::pixelprocessor {
struct ParserImpl;
struct AstStmt;

struct AstObjectList {
    AstStmt* statements = nullptr;
    std::vector<std::unique_ptr<AstObject>> objects;

    bool compile_pixel_program(ParserImpl* parser, Program* program);
    template <typename Node>
    void link_node(Node* node);
};
}

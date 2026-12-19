#pragma once

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct Compiler;
struct CodeBlockDeclaration;
struct InitializerBlock;

struct InitializerBlock : CodeBlockDeclaration {
    InitializerBlock(SourceLocation const& location, bool static_flag, ASTObject* body_value, MethodExtras const* method_extras);
    ~InitializerBlock() override;

    ASTObject* body = nullptr;
    MethodExtras extras;

    InitializerBlock const* query_initializer_block() const override;
    bool check(Compiler* compiler) override;
    bool resolve(Compiler* compiler) override;
};
}

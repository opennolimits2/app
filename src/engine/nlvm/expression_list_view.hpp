#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"

#include <vector>

namespace engine::nlvm {
struct ExpressionListView : ASTObject {
    ~ExpressionListView() override;

    std::vector<ExpressionView*> elements;

    void prepend(ExpressionView* argument);
};
}

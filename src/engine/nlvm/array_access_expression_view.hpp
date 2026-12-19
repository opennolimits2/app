#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct ArrayAccessExpressionView : ExpressionView {
    ArrayAccessExpressionView(SourceLocation const& location, ExpressionView* array_value, ExpressionView* index_value);

    ExpressionView* array = nullptr;
    ExpressionView* index = nullptr;

    bool check_rvalue(Compiler* compiler) override;
    bool check_lvalue(Compiler* compiler) override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    void assign_element_type(Compiler* compiler);

private:
    struct ElementAccess {
        IntermediateOpCode load_opcode;
        IntermediateOpCode store_opcode;
        bool wide;
    };

    static bool find_element_access(TypeInfo const& type, ElementAccess& access);
};
}

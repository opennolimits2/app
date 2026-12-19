#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>
#include <vector>

namespace engine::nlvm {
struct ArrayInitializerExpressionView : ExpressionView {
    ArrayInitializerExpressionView(SourceLocation const& location, ExpressionView* first_element);
    ~ArrayInitializerExpressionView() override;

    std::vector<ExpressionView*> elements;
    TypeInfo element_type;

    void append(ExpressionView* element);
    bool resolve_with_type(Compiler* compiler, TypeInfo const* type) override;
    bool requires_this() const override;
    bool generate_push_converted_value_code(Compiler* compiler, Assembler* assembler) const override;

private:
    struct PrimitiveArray {
        NlvmArrayElementType array_type;
        IntermediateOpCode store_opcode;
    };

    static bool find_primitive_array(TypeInfo const& type, PrimitiveArray* array);
    static bool push_element(ExpressionView* element, Compiler* compiler, Assembler* assembler);
    static bool push_array_element(ExpressionView* element, Compiler* compiler, Assembler* assembler);
};
}

#include "engine/nlvm/unary_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/constant_int_expression_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
UnaryExpressionView::UnaryExpressionView(SourceLocation const& location, UnaryOperation operation_value, ExpressionView* operand_value)
    : ExpressionView(location), operand(operand_value), operation(operation_value) {
    if (operation_value == UnaryOperation::minus && operand_value != nullptr) {
        auto* const constant = dynamic_cast<ConstantIntExpressionView*>(operand_value);
        if (constant != nullptr) {
            constant->negated = true;
        }
    }
}

bool UnaryExpressionView::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    return operand->assigns_definitely(compiler, variable);
}

bool UnaryExpressionView::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    return operand->assigns_possibly(compiler, variable);
}

bool UnaryExpressionView::requires_this() const {
    return operand->requires_this();
}

bool UnaryExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                         std::int32_t const* true_label) const {
    if (!is_value) {
        return false;
    }
    if (generate_constant_jump_code(compiler, assembler, false_label, true_label)) {
        return true;
    }
    return operand->generate_conditional_jump_code(compiler, assembler, true_label, false_label);
}

bool UnaryExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const location = this->location;
    if (operation > UnaryOperation::complement) {
        return true;
    }
    if (operation == UnaryOperation::plus) {
        return operand->generate_push_value_code(compiler, assembler);
    }
    auto const type = operand->single_character_type();
    if (operation == UnaryOperation::minus) {
        IntermediateOpCode negation = IntermediateOpCode::removed;
        if (type == 'F') {
            negation = IntermediateOpCode::negate_float;
        } else if (type == 'J') {
            negation = IntermediateOpCode::negate_long;
        } else if (type == 'I') {
            negation = IntermediateOpCode::negate_int;
        } else if (type == 'D') {
            negation = IntermediateOpCode::negate_double;
        } else {
            return true;
        }
        auto const pushed = operand->generate_push_value_code(compiler, assembler);
        assembler->append_command(negation, nullptr, location);
        return pushed;
    }
    if (operation == UnaryOperation::logical_not) {
        auto const pushed = operand->generate_push_value_code(compiler, assembler);
        assembler->add_push_int(1, location);
        assembler->append_command(IntermediateOpCode::exclusive_or_int, nullptr, location);
        return pushed;
    }
    auto const pushed = operand->generate_push_value_code(compiler, assembler);
    if (type == 'I') {
        assembler->add_push_int(-1, location);
        assembler->append_command(IntermediateOpCode::exclusive_or_int, nullptr, location);
        return pushed;
    }
    assembler->add_push_long(-1, location);
    assembler->append_command(IntermediateOpCode::exclusive_or_long, nullptr, location);
    return pushed;
}

void UnaryExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    operand->compute_constant_value(compiler, constant);
    auto const type = operand->single_character_type();
    if (operation == UnaryOperation::complement) {
        if (type == 'I') {
            constant->number.integer = ~constant->number.integer;
            return;
        }
        constant->number.long_integer = ~constant->number.long_integer;
        return;
    }
    if (operation == UnaryOperation::logical_not) {
        constant->number.integer = constant->number.boolean() ^ 1;
        return;
    }
    if (operation != UnaryOperation::minus) {
        return;
    }
    if (type == 'F') {
        constant->number.single = -constant->number.single;
    } else if (type == 'J') {
        constant->number.long_integer = static_cast<std::int64_t>(0 - static_cast<std::uint64_t>(constant->number.long_integer));
    } else if (type == 'I') {
        constant->number.integer = static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(constant->number.integer));
    } else if (type == 'D') {
        constant->number.wide = -constant->number.wide;
    }
}

bool UnaryExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!operand->check_rvalue(compiler) || operation > UnaryOperation::complement) {
        return is_value;
    }
    auto const& operand_type = operand->value_type;
    auto const report = [&](char const* prefix) {
        std::string text(prefix);
        text.append(operand_type.to_string(true));
        compiler->add_error(CompilerMessageCode::incompatible_types, text.c_str(), location);
    };
    auto const promote = [&] {
        if (!compiler->promote_unary_operand(&location, &operand)) {
            return;
        }
        checked = operand->checked;
        value_type.assign(operand->value_type);
        is_value = true;
    };
    switch (operation) {
    case UnaryOperation::plus:
    case UnaryOperation::minus:
        if (operand->value_type.is_integral_type() || operand_type.has_descriptor_character('D') || operand_type.has_descriptor_character('F') || operand_type.has_descriptor_character('J')) {
            promote();
        } else {
            report(operation == UnaryOperation::plus ? "operator + cannot be applied to " : "operator - cannot be applied to ");
        }
        break;
    case UnaryOperation::logical_not:
        if (operand_type.has_descriptor_character('Z')) {
            checked = operand->checked;
            value_type.set_descriptor(compiler->boolean_type_name);
            is_value = true;
        } else {
            report("operator ! cannot be applied to ");
        }
        break;
    case UnaryOperation::complement:
        if (operand->value_type.is_integral_type() || operand_type.has_descriptor_character('J')) {
            promote();
        } else {
            report("operator ~ cannot be applied to ");
        }
        break;
    }
    return is_value;
}
}

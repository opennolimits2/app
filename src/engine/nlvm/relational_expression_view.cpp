#include "engine/nlvm/relational_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace engine::nlvm {
RelationalExpressionView::RelationalExpressionView(SourceLocation const& location, RelationalOperation operation_value, ExpressionView* left_value, ExpressionView* right_value)
    : BinaryExpressionView(location, left_value, right_value), operation(operation_value) {
}

bool RelationalExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (operation > RelationalOperation::greater_equal) {
        compiler->add_internal_error("unkown relational operator", location);
        return is_value;
    }
    auto* left = this->left;
    auto* right = this->right;
    auto const left_checked = left->check_rvalue(compiler);
    auto const right_checked = right->check_rvalue(compiler);
    if (!(left_checked & right_checked)) {
        return is_value;
    }
    checked = left->checked ? right->checked : left->checked;
    if (left->value_type.is_numeric_type() && right->value_type.is_numeric_type()) {
        if (!compiler->promote_binary_operands(&location, &this->left, &this->right)) {
            return is_value;
        }
        is_value = true;
        value_type.set_descriptor(compiler->boolean_type_name);
        return is_value;
    }
    std::string message = "operator ";
    switch (operation) {
    case RelationalOperation::less:
        message.push_back('<');
        break;
    case RelationalOperation::greater:
        message.push_back('>');
        break;
    case RelationalOperation::less_equal:
        message.append("<=");
        break;
    case RelationalOperation::greater_equal:
        message.append(">=");
        break;
    default:
        break;
    }
    message.append(" cannot be applied to ");
    message.append(left->value_type.to_string(true));
    message.push_back(',');
    message.append(right->value_type.to_string(true));
    compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
    return is_value;
}

void RelationalExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    ConstantValue left_value;
    ConstantValue right_value;
    auto const* left = this->left;
    auto const* right = this->right;
    left->compute_constant_value(compiler, &left_value);
    right->compute_constant_value(compiler, &right_value);
    constant->references_field = left_value.references_field || right_value.references_field;
    auto const type = left->single_character_type();
    auto const operation = this->operation;
    if (type == 'D') {
        auto const first = left_value.number.wide;
        auto const second = right_value.number.wide;
        if (std::isnan(first) || std::isnan(second)) {
            constant->number.integer = 0;
            return;
        }
        switch (operation) {
        case RelationalOperation::less:
            constant->number.integer = first < second;
            break;
        case RelationalOperation::greater:
            constant->number.integer = first > second;
            break;
        case RelationalOperation::less_equal:
            constant->number.integer = first <= second;
            break;
        case RelationalOperation::greater_equal:
            constant->number.integer = first >= second;
            break;
        default:
            break;
        }
        return;
    }
    if (type == 'F') {
        auto const first = left_value.number.single;
        auto const second = right_value.number.single;
        if (std::isnan(first) || std::isnan(second)) {
            constant->number.integer = 0;
            return;
        }
        switch (operation) {
        case RelationalOperation::less:
            constant->number.integer = first < second;
            break;
        case RelationalOperation::greater:
            constant->number.integer = first > second;
            break;
        case RelationalOperation::less_equal:
            constant->number.integer = first <= second;
            break;
        case RelationalOperation::greater_equal:
            constant->number.integer = first >= second;
            break;
        default:
            break;
        }
        return;
    }
    if (type == 'I') {
        auto const first = left_value.number.integer;
        auto const second = right_value.number.integer;
        switch (operation) {
        case RelationalOperation::less:
            constant->number.integer = first < second;
            break;
        case RelationalOperation::greater:
            constant->number.integer = first > second;
            break;
        case RelationalOperation::less_equal:
            constant->number.integer = first <= second;
            break;
        case RelationalOperation::greater_equal:
            constant->number.integer = first >= second;
            break;
        default:
            break;
        }
        return;
    }
    if (type == 'J') {
        auto const first = left_value.number.long_integer;
        auto const second = right_value.number.long_integer;
        switch (operation) {
        case RelationalOperation::less:
            constant->number.integer = first < second;
            break;
        case RelationalOperation::greater:
            constant->number.integer = first > second;
            break;
        case RelationalOperation::less_equal:
            constant->number.integer = first <= second;
            break;
        case RelationalOperation::greater_equal:
            constant->number.integer = first >= second;
            break;
        default:
            break;
        }
        return;
    }
    compiler->add_internal_error("unknown type in nl3d::nlvm::RelationalExpression::computeConstRValue", location);
}

namespace {
constexpr std::array<IntermediateOpCode, 4> INTEGER_COMPARE_JUMPS = {IntermediateOpCode::if_int_less, IntermediateOpCode::if_int_greater,
                                                                    IntermediateOpCode::if_int_less_equal, IntermediateOpCode::if_int_greater_equal};

constexpr std::array<IntermediateOpCode, 4> INTEGER_COMPARE_INVERSE_JUMPS = {IntermediateOpCode::if_int_greater_equal,
                                                                            IntermediateOpCode::if_int_less_equal, IntermediateOpCode::if_int_greater,
                                                                            IntermediateOpCode::if_int_less};

constexpr std::array<IntermediateOpCode, 4> SIGN_COMPARE_JUMPS = {IntermediateOpCode::if_less, IntermediateOpCode::if_greater,
                                                                 IntermediateOpCode::if_less_equal, IntermediateOpCode::if_greater_equal};

constexpr std::array<IntermediateOpCode, 4> SIGN_COMPARE_INVERSE_JUMPS = {IntermediateOpCode::if_greater_equal, IntermediateOpCode::if_less_equal,
                                                                         IntermediateOpCode::if_greater, IntermediateOpCode::if_less};

constexpr std::array<IntermediateOpCode, 4> ZERO_ON_LEFT_JUMPS = {IntermediateOpCode::if_greater, IntermediateOpCode::if_less,
                                                                 IntermediateOpCode::if_greater_equal, IntermediateOpCode::if_less_equal};

constexpr std::array<IntermediateOpCode, 4> ZERO_ON_LEFT_INVERSE_JUMPS = {IntermediateOpCode::if_less_equal, IntermediateOpCode::if_greater_equal,
                                                                         IntermediateOpCode::if_less, IntermediateOpCode::if_greater};

constexpr std::array<IntermediateOpCode, 4> DOUBLE_COMPARES = {IntermediateOpCode::compare_double_greater, IntermediateOpCode::compare_double_less,
                                                              IntermediateOpCode::compare_double_greater, IntermediateOpCode::compare_double_less};

constexpr std::array<IntermediateOpCode, 4> FLOAT_COMPARES = {IntermediateOpCode::compare_float_greater, IntermediateOpCode::compare_float_less,
                                                             IntermediateOpCode::compare_float_greater, IntermediateOpCode::compare_float_less};
}

bool RelationalExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const location = this->location;
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const* left = this->left;
    auto const* right = this->right;
    auto const type = left->single_character_type();
    auto const operation = this->operation;
    if (type == 'I') {
        auto const operands = left->classify_integer_operands(right, compiler);
        bool result;
        if (operands == IntegerOperands::zero_on_left) {
            result = right->generate_push_value_code(compiler, assembler);
        } else if (operands == IntegerOperands::zero_on_right) {
            result = left->generate_push_value_code(compiler, assembler);
        } else {
            auto const left_pushed = left->generate_push_value_code(compiler, assembler);
            auto const right_pushed = right->generate_push_value_code(compiler, assembler);
            result = right_pushed & left_pushed;
        }
        if (operation > RelationalOperation::greater_equal) {
            return result;
        }
        auto const labels = assembler->allocate_comparison_labels();
        if (operands == IntegerOperands::zero_on_left) {
            assembler->emit_comparison_value(location, labels, ZERO_ON_LEFT_JUMPS[static_cast<std::size_t>(operation)]);
        } else if (operands == IntegerOperands::zero_on_right) {
            assembler->emit_comparison_value(location, labels, SIGN_COMPARE_JUMPS[static_cast<std::size_t>(operation)]);
        } else {
            assembler->emit_comparison_value(location, labels, INTEGER_COMPARE_JUMPS[static_cast<std::size_t>(operation)]);
        }
        return result;
    }
    if (type != 'D' && type != 'F' && type != 'J') {
        return true;
    }
    auto const left_pushed = left->generate_push_value_code(compiler, assembler);
    auto const right_pushed = right->generate_push_value_code(compiler, assembler);
    bool const result = right_pushed & left_pushed;
    if (operation > RelationalOperation::greater_equal) {
        return result;
    }
    if (type == 'J') {
        auto const labels = assembler->allocate_comparison_labels();
        assembler->add_command(IntermediateOpCode::compare_long, nullptr, location);
        assembler->emit_comparison_value(location, labels, SIGN_COMPARE_JUMPS[static_cast<std::size_t>(operation)]);
        return result;
    }
    auto const compare = type == 'D' ? DOUBLE_COMPARES[static_cast<std::size_t>(operation)] : FLOAT_COMPARES[static_cast<std::size_t>(operation)];
    if (operation == RelationalOperation::less) {
        assembler->add_command(compare, nullptr, location);
        assembler->add_push_int(31, location);
        assembler->add_command(IntermediateOpCode::unsigned_shift_right_int, nullptr, location);
        return result;
    }
    auto const labels = assembler->allocate_comparison_labels();
    assembler->add_command(compare, nullptr, location);
    assembler->emit_comparison_value(location, labels, SIGN_COMPARE_JUMPS[static_cast<std::size_t>(operation)]);
    return result;
}

bool RelationalExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                              std::int32_t const* true_label) const {
    if (!is_value) {
        return false;
    }
    auto const location = this->location;
    if (generate_constant_jump_code(compiler, assembler, false_label, true_label)) {
        return true;
    }
    auto const* left = this->left;
    auto const* right = this->right;
    auto const type = left->single_character_type();
    auto const operation = this->operation;
    if (type == 'I') {
        auto const operands = left->classify_integer_operands(right, compiler);
        bool result;
        if (operands == IntegerOperands::zero_on_left) {
            result = right->generate_push_value_code(compiler, assembler);
        } else if (operands == IntegerOperands::zero_on_right) {
            result = left->generate_push_value_code(compiler, assembler);
        } else {
            auto const left_pushed = left->generate_push_value_code(compiler, assembler);
            auto const right_pushed = right->generate_push_value_code(compiler, assembler);
            result = right_pushed & left_pushed;
        }
        if (operation > RelationalOperation::greater_equal) {
            return result;
        }
        if (operands == IntegerOperands::zero_on_left) {
            assembler->emit_comparison_jumps(location, false_label, true_label,
                                  {.compare = std::nullopt,
                                   .true_jump = ZERO_ON_LEFT_JUMPS[static_cast<std::size_t>(operation)],
                                   .false_jump = ZERO_ON_LEFT_INVERSE_JUMPS[static_cast<std::size_t>(operation)],
                                   .pop = IntermediateOpCode::pop,
                                   .pop_count = 1});
        } else if (operands == IntegerOperands::zero_on_right) {
            assembler->emit_comparison_jumps(location, false_label, true_label,
                                  {.compare = std::nullopt,
                                   .true_jump = SIGN_COMPARE_JUMPS[static_cast<std::size_t>(operation)],
                                   .false_jump = SIGN_COMPARE_INVERSE_JUMPS[static_cast<std::size_t>(operation)],
                                   .pop = IntermediateOpCode::pop,
                                   .pop_count = 1});
        } else {
            assembler->emit_comparison_jumps(location, false_label, true_label,
                                  {.compare = std::nullopt,
                                   .true_jump = INTEGER_COMPARE_JUMPS[static_cast<std::size_t>(operation)],
                                   .false_jump = INTEGER_COMPARE_INVERSE_JUMPS[static_cast<std::size_t>(operation)],
                                   .pop = IntermediateOpCode::pop_wide,
                                   .pop_count = 1});
        }
        return result;
    }
    if (type != 'D' && type != 'F' && type != 'J') {
        return true;
    }
    auto const left_pushed = left->generate_push_value_code(compiler, assembler);
    auto const right_pushed = right->generate_push_value_code(compiler, assembler);
    bool const result = right_pushed & left_pushed;
    if (operation > RelationalOperation::greater_equal) {
        return result;
    }
    auto const compare = type == 'D' ? DOUBLE_COMPARES[static_cast<std::size_t>(operation)] : type == 'F' ? FLOAT_COMPARES[static_cast<std::size_t>(operation)] : IntermediateOpCode::compare_long;
    assembler->emit_comparison_jumps(location, false_label, true_label,
                          {.compare = compare,
                           .true_jump = SIGN_COMPARE_JUMPS[static_cast<std::size_t>(operation)],
                           .false_jump = SIGN_COMPARE_INVERSE_JUMPS[static_cast<std::size_t>(operation)],
                           .pop = IntermediateOpCode::pop_wide,
                           .pop_count = type == 'F' ? 1 : 2});
    return result;
}
}

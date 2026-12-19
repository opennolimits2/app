#include "engine/nlvm/nlvm_expressions.hpp"

#include "engine/locale_scope.hpp"
#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/bitwise_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/constant_float_expression_view.hpp"
#include "engine/nlvm/constant_int_expression_view.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/method_call_expression_view.hpp"
#include "engine/nlvm/multiplicative_expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/new_expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/shift_expression_view.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine::nlvm {

bool same_name(NameView const* first, NameView const* second) {
    if (second == first) {
        return true;
    }
    if (first->hash != second->hash) {
        return false;
    }
    return first->name == second->name;
}

namespace {

constexpr std::uint8_t LONG_SUFFIX = 0x4c;
constexpr std::uint8_t UPPERCASE_MASK = 0xdf;

}

bool ConstantIntExpressionView::is_suffix(std::uint8_t character) {
    return (character & UPPERCASE_MASK) == LONG_SUFFIX;
}

bool ConstantIntExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    std::string negated_text;
    auto const& literal = symbol->name;
    if (literal.empty()) {
        compiler->add_internal_error("zero length string", location);
        return false;
    }
    auto const* text = literal.c_str();
    auto const long_literal = (static_cast<std::uint8_t>(literal.back()) & UPPERCASE_MASK) == LONG_SUFFIX;
    std::uint64_t accumulated = 0;
    auto parsed = true;
    auto decimal = false;
    if (base == 8) {
        parsed = parse_octal_literal(text, long_literal ? 0x1fffffffffffffff : 0x1fffffff, accumulated);
    } else if (base == 10) {
        decimal = true;
        parsed = parse_decimal_literal(text, long_literal ? 0x0ccccccccccccccc : 0x0ccccccc, negated, accumulated);
    } else if (base == 16) {
        parsed = parse_hexadecimal_literal(text, long_literal ? 0x0fffffffffffffff : 0x0fffffff, accumulated);
    } else {
        compiler->add_internal_error("unknown base", location);
        return is_value;
    }
    if (!parsed) {
        if (decimal && negated) {
            negated_text.assign("-");
            negated_text.append(text);
            compiler->add_error(CompilerMessageCode::constant_too_small, negated_text.c_str(), location);
        } else {
            compiler->add_error(CompilerMessageCode::constant_too_large, text, location);
        }
        return is_value;
    }
    value = static_cast<std::int64_t>(accumulated);
    is_value = true;
    value_type.set_descriptor(long_literal ? compiler->long_type_name : compiler->int_type_name);
    checked = true;
    return is_value;
}

bool ConstantFloatExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    std::string text = symbol->name;
    if (text.empty()) {
        return is_value;
    }
    auto const single = (static_cast<std::uint8_t>(text.back()) & UPPERCASE_MASK) == 0x46;
    single_precision = single;
    if (single) {
        text.resize(text.size() - 1, '\0');
    }
    value_type.set_descriptor(single ? compiler->float_type_name : compiler->double_type_name);
    {
        ClassicLocaleScope const scope;
        if (std::sscanf(text.c_str(), "%lf", &value) != 1) {
            value = 0;
        }
        checked = true;
        is_value = true;
    }
    return is_value;
}

template <typename Operation, typename Select>
bool BinaryExpressionView::generate_arithmetic_code(Operation operation, Compiler* compiler, Assembler* assembler, Select select) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const left_pushed = left->generate_push_value_code(compiler, assembler);
    auto const right_pushed = right->generate_push_value_code(compiler, assembler);
    bool const result = right_pushed & left_pushed;
    auto const code_location = location;
    auto const opcode = static_cast<IntermediateOpCode>(select(left->single_character_type(), operation));
    if (opcode == IntermediateOpCode::removed) {
        return result;
    }
    assembler->append_command(opcode, nullptr, code_location);
    return result;
}

bool ShiftExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    return generate_arithmetic_code(operation, compiler, assembler, [](char type, ShiftOperation operation) -> std::int32_t {
        if (operation > ShiftOperation::unsigned_shift_right) {
            return 0;
        }
        if (type == 'I') {
            return 0x78 | (static_cast<std::int32_t>(operation) << 1);
        }
        if (type == 'J') {
            return 0x79 | (static_cast<std::int32_t>(operation) << 1);
        }
        return 0;
    });
}

bool BitwiseExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    static constexpr std::array<std::int32_t, 3> INTEGER_OPCODES = {0x80, 0x7e, 0x82};
    static constexpr std::array<std::int32_t, 3> LONG_OPCODES = {0x81, 0x7f, 0x83};
    return generate_arithmetic_code(operation, compiler, assembler, [](char type, BitwiseOperation operation) -> std::int32_t {
        if (operation > BitwiseOperation::bitwise_xor) {
            return 0;
        }
        if (type == 'I') {
            return INTEGER_OPCODES[static_cast<std::size_t>(operation)];
        }
        if (type == 'J') {
            return LONG_OPCODES[static_cast<std::size_t>(operation)];
        }
        return 0;
    });
}

bool MultiplicativeExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    return generate_arithmetic_code(operation, compiler, assembler, [](char type, MultiplicativeOperation operation) -> std::int32_t {
        if (operation > MultiplicativeOperation::modulo) {
            return 0;
        }
        auto const step = static_cast<std::int32_t>(operation) << 2;
        if (type == 'I') {
            return 0x68 + step;
        }
        if (type == 'J') {
            return 0x69 + step;
        }
        if (type == 'F') {
            return 0x6a + step;
        }
        if (type == 'D') {
            return 0x6b + step;
        }
        return 0;
    });
}

template <typename Operation, typename Combine>
void BinaryExpressionView::compute_arithmetic_constant(Operation operation, Compiler* compiler, ConstantValue* constant, char const* error,
                                                       Combine combine) const {
    ConstantValue left_value;
    ConstantValue right_value;
    left->compute_constant_value(compiler, &left_value);
    right->compute_constant_value(compiler, &right_value);
    constant->references_field = left_value.references_field || right_value.references_field;
    auto const type = left->single_character_type();
    if (type != 'I' && type != 'J') {
        compiler->add_internal_error(error, location);
        return;
    }
    combine(type, operation, left_value.number, right_value.number, constant->number);
}

void ShiftExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    compute_arithmetic_constant(operation, compiler, constant, "unknown type in nl3d::nlvm::ShiftExpression::computeConstRValue",
                                [](char type, ShiftOperation operation, ConstantNumber const& left, ConstantNumber const& right, ConstantNumber& result) {
                                    if (type == 'I') {
                                        auto const amount = static_cast<std::uint32_t>(right.integer) & 31;
                                        switch (operation) {
                                        case ShiftOperation::shift_left:
                                            result.integer = static_cast<std::int32_t>(static_cast<std::uint32_t>(left.integer) << amount);
                                            break;
                                        case ShiftOperation::shift_right:
                                            result.integer = left.integer >> amount;
                                            break;
                                        case ShiftOperation::unsigned_shift_right:
                                            result.integer = static_cast<std::int32_t>(static_cast<std::uint32_t>(left.integer) >> amount);
                                            break;
                                        }
                                        return;
                                    }
                                    auto const amount = static_cast<std::uint64_t>(right.long_integer) & 63;
                                    switch (operation) {
                                    case ShiftOperation::shift_left:
                                        result.long_integer = static_cast<std::int64_t>(static_cast<std::uint64_t>(left.long_integer) << amount);
                                        break;
                                    case ShiftOperation::shift_right:
                                        result.long_integer = shift_right_long(left.long_integer, right.long_integer);
                                        break;
                                    case ShiftOperation::unsigned_shift_right:
                                        result.long_integer = static_cast<std::int64_t>(static_cast<std::uint64_t>(left.long_integer) >> amount);
                                        break;
                                    }
                                });
}

void BitwiseExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    compute_arithmetic_constant(operation, compiler, constant, "unknown type in nl3d::nlvm::BitwiseExpression::computeConstRValue",
                                [](char type, BitwiseOperation operation, ConstantNumber const& left, ConstantNumber const& right, ConstantNumber& result) {
                                    if (type == 'I') {
                                        switch (operation) {
                                        case BitwiseOperation::bitwise_or:
                                            result.integer = right.integer | left.integer;
                                            break;
                                        case BitwiseOperation::bitwise_and:
                                            result.integer = right.integer & left.integer;
                                            break;
                                        case BitwiseOperation::bitwise_xor:
                                            result.integer = right.integer ^ left.integer;
                                            break;
                                        }
                                        return;
                                    }
                                    switch (operation) {
                                    case BitwiseOperation::bitwise_or:
                                        result.long_integer = right.long_integer | left.long_integer;
                                        break;
                                    case BitwiseOperation::bitwise_and:
                                        result.long_integer = right.long_integer & left.long_integer;
                                        break;
                                    case BitwiseOperation::bitwise_xor:
                                        result.long_integer = right.long_integer ^ left.long_integer;
                                        break;
                                    }
                                });
}

namespace {

constexpr std::uint32_t abstract_class_modifier = 0x400;

}

namespace {

bool check_arguments(ExpressionListView const* arguments, Compiler* compiler, bool& is_value) {
    if (arguments == nullptr) {
        return true;
    }
    for (auto* const element : arguments->elements) {
        is_value = element->check_rvalue(compiler) && is_value;
    }
    return is_value;
}

}

bool NewExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    is_value = true;
    if (!check_arguments(arguments, compiler, is_value)) {
        return false;
    }
    is_value = false;
    if (!type->check_type(compiler)) {
        return false;
    }
    if (type->value_type.type != TypeInfoType::class_name) {
        auto const text = type->value_type.to_string(true);
        compiler->add_error(CompilerMessageCode::not_a_class, text.c_str(), location);
        return is_value;
    }
    if (!compiler->check_get_class_declaration(location, type->value_type, &class_declaration)) {
        return false;
    }
    value_type.assign(compiler->generate_reference_value_type_for_class_name(class_declaration->type_info).info);
    if ((static_cast<std::uint32_t>(class_declaration->modifiers) & abstract_class_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::abstract_instantiation, nullptr, location);
        return is_value;
    }
    auto* const constructor_name = compiler->intern_name("<init>");
    ClassDeclaration const* declared_in = nullptr;
    constructor = class_declaration->find_method(compiler, compiler->class_definition, constructor_name, arguments, &declared_in, nullptr,
                                                 &location, true);
    if (constructor == nullptr) {
        return is_value;
    }
    if (class_declaration != declared_in) {
        auto const text = call_signature_text(nullptr, constructor_name, arguments);
        compiler->add_error(CompilerMessageCode::unknown_constructor, text.c_str(), location);
        return is_value;
    }
    is_value = true;
    return is_value;
}

bool MethodCallExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    is_value = true;
    if (!check_arguments(arguments, compiler, is_value)) {
        return false;
    }
    is_value = target->check_method(compiler, arguments);
    if (!is_value) {
        return false;
    }
    auto const calls_constructor = target->is_this() || target->is_super();
    if (calls_constructor && arguments != nullptr) {
        for (auto const* element : arguments->elements) {
            if (element->requires_this()) {
                compiler->add_error(CompilerMessageCode::this_before_super_constructor, nullptr, element->location);
                is_value = false;
                break;
            }
        }
    }
    value_type.assign(target->value_type);
    if (!is_value) {
        return false;
    }
    if (!target->checked) {
        return true;
    }
    ConstantValue constant;
    target->compute_constant_value(compiler, &constant);
    checked = true;
    return is_value;
}

}

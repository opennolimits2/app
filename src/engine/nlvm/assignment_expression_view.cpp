#include "engine/nlvm/assignment_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace engine::nlvm {
AssignmentExpressionView::AssignmentExpressionView(SourceLocation const& location, AssignmentOperation operation_value, ExpressionView* target_value, ExpressionView* value_value)
    : BinaryExpressionView(location, target_value, value_value), operation(operation_value) {
}

bool AssignmentExpressionView::assigns_definitely(Compiler const* compiler, Declaration const* variable) const {
    if (right->assigns_definitely(compiler, variable)) {
        return true;
    }
    return left->refers_to(compiler, variable);
}

bool AssignmentExpressionView::assigns_possibly(Compiler const* compiler, Declaration const* variable) const {
    if (right->assigns_possibly(compiler, variable)) {
        return true;
    }
    return left->refers_to(compiler, variable);
}

namespace {
std::uint8_t operation_offset(AssignmentOperation operation, AssignmentOperation first) {
    return static_cast<std::uint8_t>(static_cast<std::uint8_t>(operation) - static_cast<std::uint8_t>(first));
}

std::array<char const*, 5> const arithmetic_assignment_texts = {"*=", "/=", "%=", nullptr, "-="};

std::array<char const*, 5> const bitwise_assignment_texts = {"<<=", ">>=", ">>>=", "&=", "|="};
}

bool AssignmentExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto* const right = this->right;
    auto* const left = this->left;
    auto const right_checked = right->check_rvalue(compiler);
    auto const left_checked = left->check_lvalue(compiler);
    if (!(right_checked & left_checked)) {
        return is_value;
    }
    if (operation > AssignmentOperation::bitwise_xor) {
        compiler->add_internal_error("unknown assignment operator", location);
        return is_value;
    }
    auto const accept = [&]() {
        is_value = true;
        value_type.assign(left->value_type);
    };
    auto const reject = [&]() {
        char const* operator_text = "=";
        if (operation == AssignmentOperation::add) {
            operator_text = "+=";
        } else if (operation >= AssignmentOperation::shift_left) {
            auto const index = operation_offset(operation, AssignmentOperation::shift_left);
            operator_text = index < bitwise_assignment_texts.size() ? bitwise_assignment_texts[index] : "^=";
        } else if (operation != AssignmentOperation::assign) {
            operator_text = arithmetic_assignment_texts[operation_offset(operation, AssignmentOperation::multiply)];
        }
        std::string message = "operator ";
        message.append(operator_text);
        message.append(" cannot be applied to ");
        message.append(left->value_type.to_string(true));
        message.push_back(',');
        message.append(right->value_type.to_string(true));
        compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
        return is_value;
    };
    if (operation == AssignmentOperation::assign) {
        if (left->value_type.type != TypeInfoType::descriptor || right->value_type.type != TypeInfoType::descriptor) {
            return reject();
        }
        if (!compiler->convert_for_assignment(&location, &this->right, &left->value_type)) {
            return is_value;
        }
        accept();
        compiler->register_flow_object(static_cast<ASTObject*>(this));
        return is_value;
    }
    if (operation >= AssignmentOperation::shift_left) {
        if (!left->is_character_in("BCISJ") || !right->is_character_in("BCISJ")) {
            return reject();
        }
        if (left->check_rvalue(compiler)) {
            accept();
        }
        return is_value;
    }
    if (operation != AssignmentOperation::add) {
        if (!left->is_character_in("BCDFISJ") || !right->is_character_in("BCDFISJ")) {
            return reject();
        }
        if (left->check_rvalue(compiler)) {
            accept();
        }
        return is_value;
    }
    auto numeric = true;
    if (!left->value_type.is_integral_type()) {
        if (left->value_type.type != TypeInfoType::descriptor) {
            return reject();
        }
        numeric = left->is_character_in("DFJ");
    }
    if (numeric && !right->value_type.is_integral_type()) {
        numeric = right->value_type.type == TypeInfoType::descriptor && right->is_character_in("DFJ");
    }
    if (!numeric) {
        if (left->value_type.type != TypeInfoType::descriptor) {
            return reject();
        }
        auto const* const left_symbol = left->value_type.descriptor.get();
        auto const* const right_symbol = right->value_type.descriptor.get();
        auto acceptable = false;
        if (same_name(left_symbol, compiler->string_class_name)) {
            if (right->value_type.is_null_type()) {
                acceptable = true;
            } else if (right->value_type.type == TypeInfoType::descriptor) {
                acceptable = same_name(right_symbol, compiler->string_class_name) || right->is_character_in("BCISZJFD");
            }
        } else if (same_name(left_symbol, compiler->object_descriptor_name)) {
            acceptable = right->value_type.type == TypeInfoType::descriptor && same_name(right_symbol, compiler->string_class_name);
        }
        if (!acceptable) {
            return reject();
        }
        TypeInfo builder_type;
        builder_type.set_class_name(compiler->intern_name("nlvm/lang/StringBuilder"));
        ClassDeclaration* builder_class = nullptr;
        if (!compiler->check_get_class_declaration(location, builder_type, &builder_class)) {
            return reject();
        }
    }
    if (left->check_rvalue(compiler)) {
        accept();
    }
    return is_value;
}

bool AssignmentExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const* const left = this->left;
    auto const* const right = this->right;
    auto const location = this->location;
    if (operation > AssignmentOperation::bitwise_xor) {
        return false;
    }
    if (operation == AssignmentOperation::assign) {
        auto const prepared = left->generate_pre_store_code(compiler, assembler, false);
        auto const right_pushed = right->generate_push_value_code(compiler, assembler);
        auto const stored = left->generate_store_code(compiler, assembler, true);
        return stored & right_pushed & prepared;
    }
    if (operation >= AssignmentOperation::shift_left) {
        auto const flow = left->is_character_in("J") || right->is_character_in("J") ? CompoundFlow::long_integer : CompoundFlow::integer;
        auto const offset = static_cast<std::int32_t>(operation_offset(operation, AssignmentOperation::shift_left)) * 2;
        auto const bitwise_opcode = static_cast<IntermediateOpCode>((flow == CompoundFlow::long_integer ? 0x79 : 0x78) + offset);
        return left->generate_compound_code(right, compiler, assembler, location, flow, bitwise_opcode);
    }
    if (operation == AssignmentOperation::add && left->value_type.type == TypeInfoType::descriptor) {
        auto const* const left_symbol = left->value_type.descriptor.get();
        if (same_name(left_symbol, compiler->string_class_name)) {
            return left->generate_string_target_append_code(right, compiler, assembler, location);
        }
        if (same_name(left_symbol, compiler->object_descriptor_name)) {
            return left->generate_object_target_append_code(right, compiler, assembler, location);
        }
    }
    auto flow = CompoundFlow::integer;
    if (left->is_character_in("D") || right->is_character_in("D")) {
        flow = CompoundFlow::wide;
    } else if (left->is_character_in("F") || right->is_character_in("F")) {
        flow = CompoundFlow::single;
    } else if (left->is_character_in("J") || right->is_character_in("J")) {
        flow = CompoundFlow::long_integer;
    }
    static constexpr std::array<std::int32_t, 5> INTEGER_OPCODES = {0x68, 0x6c, 0x70, 0x60, 0x64};
    static constexpr std::array<std::int32_t, 5> LONG_OPCODES = {0x69, 0x6d, 0x71, 0x61, 0x65};
    static constexpr std::array<std::int32_t, 5> SINGLE_OPCODES = {0x6a, 0x6e, 0x72, 0x62, 0x66};
    static constexpr std::array<std::int32_t, 5> WIDE_OPCODES = {0x6b, 0x6f, 0x73, 0x63, 0x67};
    auto const index = static_cast<std::size_t>(operation_offset(operation, AssignmentOperation::multiply));
    auto operator_opcode = IntermediateOpCode::removed;
    switch (flow) {
    case CompoundFlow::integer:
        operator_opcode = static_cast<IntermediateOpCode>(INTEGER_OPCODES[index]);
        break;
    case CompoundFlow::long_integer:
        operator_opcode = static_cast<IntermediateOpCode>(LONG_OPCODES[index]);
        break;
    case CompoundFlow::single:
        operator_opcode = static_cast<IntermediateOpCode>(SINGLE_OPCODES[index]);
        break;
    case CompoundFlow::wide:
        operator_opcode = static_cast<IntermediateOpCode>(WIDE_OPCODES[index]);
        break;
    }
    return left->generate_compound_code(right, compiler, assembler, location, flow, operator_opcode);
}
}

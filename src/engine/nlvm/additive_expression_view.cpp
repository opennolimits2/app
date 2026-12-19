#include "engine/nlvm/additive_expression_view.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::nlvm {
AdditiveExpressionView::AdditiveExpressionView(SourceLocation const& location, AdditiveOperation operation_value, ExpressionView* left_value, ExpressionView* right_value)
    : BinaryExpressionView(location, left_value, right_value), operation(operation_value) {
}

bool AdditiveExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto* left = this->left;
    auto* right = this->right;
    auto const left_checked = left->check_rvalue(compiler);
    auto const right_checked = right->check_rvalue(compiler);
    if (!(left_checked & right_checked)) {
        return is_value;
    }
    if (left->value_type.is_numeric_type() && right->value_type.is_numeric_type()) {
        if (!compiler->promote_binary_operands(&location, &this->left, &this->right)) {
            return is_value;
        }
        auto* const promoted_left = this->left;
        auto const* promoted_right = this->right;
        checked = promoted_left->checked ? promoted_right->checked : promoted_left->checked;
        value_type.assign(promoted_left->value_type);
        is_value = true;
        return is_value;
    }
    if (operation == AdditiveOperation::add && (left->value_type.is_string_type(compiler) || right->value_type.is_string_type(compiler))) {
        TypeInfo builder_type;
        builder_type.set_class_name(compiler->intern_name("nlvm/lang/StringBuilder"));
        ClassDeclaration* builder_class = nullptr;
        if (!compiler->check_get_class_declaration(location, builder_type, &builder_class)) {
            return is_value;
        }
        if (left->value_type.is_string_type(compiler) && right->value_type.is_string_type(compiler)) {
            checked = left->checked ? right->checked : left->checked;
        }
        value_type.set_descriptor(compiler->string_class_name);
        is_value = true;
        return is_value;
    }
    std::string message = "operator ";
    message.push_back(operation == AdditiveOperation::add ? '+' : '-');
    message.append(" cannot be applied to ");
    message.append(left->value_type.to_string(true));
    message.push_back(',');
    message.append(right->value_type.to_string(true));
    compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
    return is_value;
}

void AdditiveExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    ConstantValue left_value;
    ConstantValue right_value;
    auto const* left = this->left;
    auto const* right = this->right;
    left->compute_constant_value(compiler, &left_value);
    right->compute_constant_value(compiler, &right_value);
    constant->references_field = left_value.references_field || right_value.references_field;
    auto const operation = this->operation;
    auto const type = left->single_character_type();
    auto const right_type = right->single_character_type();
    if (left->value_type.type == TypeInfoType::descriptor && type == 'I' && right_type == 'I') {
        if (operation == AdditiveOperation::add) {
            constant->number.integer = right_value.number.integer + left_value.number.integer;
        } else if (operation == AdditiveOperation::subtract) {
            constant->number.integer = left_value.number.integer - right_value.number.integer;
        }
        return;
    }
    if (left->value_type.type == TypeInfoType::descriptor && type == 'D' && right_type == 'D') {
        if (operation == AdditiveOperation::subtract) {
            constant->number.wide = left_value.number.wide - right_value.number.wide;
        } else if (operation == AdditiveOperation::add) {
            constant->number.wide = left_value.number.wide + right_value.number.wide;
        }
        return;
    }
    if (left->value_type.type == TypeInfoType::descriptor && type == 'F' && right_type == 'F') {
        if (operation == AdditiveOperation::subtract) {
            constant->number.single = left_value.number.single - right_value.number.single;
        } else if (operation == AdditiveOperation::add) {
            constant->number.single = left_value.number.single + right_value.number.single;
        }
        return;
    }
    if (left->value_type.type == TypeInfoType::descriptor && type == 'J' && right_type == 'J') {
        if (operation == AdditiveOperation::subtract) {
            constant->number.long_integer = left_value.number.long_integer - right_value.number.long_integer;
        } else if (operation == AdditiveOperation::add) {
            constant->number.long_integer = right_value.number.long_integer + left_value.number.long_integer;
        }
        return;
    }
    if (left->value_type.type == TypeInfoType::descriptor && left->value_type.is_string_type(compiler) && right->value_type.is_string_type(compiler)) {
        ASSERT(operation == AdditiveOperation::add);
        constant->text = left_value.text + right_value.text;
        return;
    }
    compiler->add_internal_error("unknown type in nl3d::nlvm::AdditiveExpression::computeConstRValue", location);
}

bool AdditiveExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const location = this->location;
    auto const* left = this->left;
    auto const* right = this->right;
    if (value_type.is_string_type(compiler)) {
        std::uint16_t class_index;
        {
            std::string const builder_class = "nlvm/lang/StringBuilder";
            class_index = assembler->class_constant_index(location, builder_class);
        }
        std::uint16_t constructor_index;
        {
            std::string const builder_class = "nlvm/lang/StringBuilder";
            std::string const constructor_name = "<init>";
            std::string const constructor_descriptor = "()V";
            constructor_index = assembler->special_method_constant_index(location, builder_class, constructor_name, constructor_descriptor);
        }
        if (class_index == 0) {
            return false;
        }
        if (constructor_index == 0) {
            return false;
        }
        assembler->add_index_command(class_index, IntermediateOpCode::new_object, nullptr, location);
        assembler->add_command(IntermediateOpCode::duplicate, nullptr, location);
        assembler->add_method_command(IntermediateOpCode::invoke_special, constructor_index, 1, 0, location, "StringBuilder()");
        if (generate_string_append_code(compiler, assembler) != StringAppendResult::appended) {
            return false;
        }
        std::uint16_t to_string_index;
        {
            std::string const object_class = "nlvm/lang/Object";
            std::string const to_string_name = "toString";
            std::string const to_string_descriptor = "()Lnlvm/lang/String;";
            to_string_index = assembler->virtual_method_constant_index(location, object_class, to_string_name, to_string_descriptor);
        }
        assembler->add_method_command(IntermediateOpCode::invoke_virtual, to_string_index, 1, 1, location, "String Object.toString()");
        return true;
    }
    auto const left_pushed = left->generate_push_value_code(compiler, assembler);
    auto const right_pushed = right->generate_push_value_code(compiler, assembler);
    bool const result = right_pushed & left_pushed;
    if (left->value_type.type != TypeInfoType::descriptor) {
        return result;
    }
    auto const type = left->single_character_type();
    auto const operation = this->operation;
    IntermediateOpCode add;
    IntermediateOpCode subtract;
    switch (type) {
    case 'I':
        add = IntermediateOpCode::add_int;
        subtract = IntermediateOpCode::subtract_int;
        break;
    case 'D':
        add = IntermediateOpCode::add_double;
        subtract = IntermediateOpCode::subtract_double;
        break;
    case 'F':
        add = IntermediateOpCode::add_float;
        subtract = IntermediateOpCode::subtract_float;
        break;
    case 'J':
        add = IntermediateOpCode::add_long;
        subtract = IntermediateOpCode::subtract_long;
        break;
    default:
        return result;
    }
    if (operation == AdditiveOperation::subtract) {
        assembler->add_command(subtract, nullptr, location);
    } else if (operation == AdditiveOperation::add) {
        assembler->add_command(add, nullptr, location);
    }
    return result;
}

StringAppendResult AdditiveExpressionView::generate_string_append_code(Compiler* compiler, Assembler* assembler) const {
    std::array<ExpressionView*, 2> const operands = {left, right};
    auto const location = this->location;
    for (auto* const operand : operands) {
        auto const appended = operand->generate_string_append_code(compiler, assembler);
        if (appended != StringAppendResult::not_applicable) {
            if (appended == StringAppendResult::failed) {
                return StringAppendResult::failed;
            }
            continue;
        }
        char const* signature = nullptr;
        if (operand->value_type.type == TypeInfoType::descriptor) {
            signature = operand->append_signature(compiler);
        }
        if (signature == nullptr) {
            std::string text = "String concatenation with + operator (";
            text.append(operand->value_type.to_string(true));
            text.push_back(')');
            compiler->add_error(CompilerMessageCode::feature_not_implemented, text.c_str(), location);
            return StringAppendResult::failed;
        }
        std::uint16_t append_index;
        {
            std::string const builder_class = "nlvm/lang/StringBuilder";
            std::string const append_name = "append";
            std::string const append_descriptor = signature;
            append_index = assembler->virtual_method_constant_index(location, builder_class, append_name, append_descriptor);
        }
        if (append_index == 0) {
            return StringAppendResult::failed;
        }
        auto const& descriptor = operand->value_type.descriptor->name;
        auto const wide = descriptor.size() == 1 && (descriptor[0] == 'D' || descriptor[0] == 'J');
        if (!operand->generate_push_value_code(compiler, assembler)) {
            return StringAppendResult::failed;
        }
        assembler->add_method_command(IntermediateOpCode::invoke_virtual, append_index, wide ? 3 : 2, 1, location, "StringBuilder StringBuilder.append(...)");
    }
    return StringAppendResult::appended;
}
}

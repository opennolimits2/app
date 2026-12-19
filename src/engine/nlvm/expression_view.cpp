#include "engine/nlvm/expression_view.hpp"

#include "engine/nlvm/array_initializer_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <typeinfo>
#include <vector>

namespace engine::nlvm {
char const* ExpressionView::dynamic_type_name() const {
    return typeid(*this).name();
}

bool ExpressionView::report_not_implemented(Compiler* compiler, char const* suffix) const {
    std::string text("Not implemented yet: ");
    text.append(dynamic_type_name());
    text.append(suffix);
    compiler->add_internal_error(text.c_str(), location);
    return false;
}

bool ExpressionView::check_type(Compiler* compiler) {
    compiler->add_error(CompilerMessageCode::syntax_error_with_text, "type expected", location);
    return false;
}

bool ExpressionView::check_rvalue(Compiler* compiler) {
    NestingScope scope(compiler);
    if (scope.within_limit(&location)) {
        if (is_variable) {
            compiler->add_value_required_error(&value_type, location);
        } else if (dynamic_cast<ArrayInitializerExpressionView*>(this) != nullptr) {
            compiler->add_error(CompilerMessageCode::incompatible_types, "required: value, found: array initializer", location);
        } else {
            compiler->add_value_required_error(nullptr, location);
        }
    }
    return false;
}

bool ExpressionView::check_lvalue(Compiler* compiler) {
    if (!is_value) {
        compiler->add_error(CompilerMessageCode::incompatible_types, "required: variable", location);
        return false;
    }
    std::string text;
    text.assign("required: variable, found: ");
    text.append(value_type.to_string(true));
    compiler->add_error(CompilerMessageCode::incompatible_types, text.c_str(), location);
    return false;
}

bool ExpressionView::check_method(Compiler* compiler, ExpressionListView const*) {
    if (is_value) {
        compiler->add_error(CompilerMessageCode::not_a_valid_method, "value", location);
        return false;
    }
    if (is_variable) {
        compiler->add_error(CompilerMessageCode::not_a_valid_method, "variable", location);
        return false;
    }
    compiler->add_error(CompilerMessageCode::not_a_valid_method, "expression", location);
    return false;
}

bool ExpressionView::resolve_with_type(Compiler* compiler, TypeInfo const* type) {
    if (converted) {
        return true;
    }
    if (check_rvalue(compiler)) {
        conversion = this;
        if (compiler->convert_for_assignment(&location, &conversion, type)) {
            converted = true;
        }
    }
    return converted;
}

void ExpressionView::compute_constant_value(Compiler* compiler, ConstantValue*) const {
    std::string text("expression is not constant: ");
    text.append(dynamic_type_name());
    text.append("::computeConstRValue");
    compiler->add_internal_error(text.c_str(), location);
}

bool ExpressionView::generate_push_value_code(Compiler* compiler, Assembler*) const {
    return report_not_implemented(compiler, "::generatePushRValueCode");
}

bool ExpressionView::generate_pre_store_code(Compiler* compiler, Assembler*, bool) const {
    return report_not_implemented(compiler, "::generatePreStoreLValueCode");
}

bool ExpressionView::generate_store_code(Compiler* compiler, Assembler*, bool) const {
    return report_not_implemented(compiler, "::generateStoreLValueCode");
}

bool ExpressionView::generate_pre_method_call_code(Compiler* compiler, Assembler*) const {
    return report_not_implemented(compiler, "::generatePreMethodCallCode");
}

bool ExpressionView::generate_method_call_code(Compiler* compiler, Assembler*) const {
    return report_not_implemented(compiler, "::generateMethodCallCode");
}

ExpressionView::ExpressionView(SourceLocation const& location_value) : ASTObjectWithLocation(location_value) {
}

ExpressionView::~ExpressionView() = default;

bool ExpressionView::any_requires_this(std::vector<ExpressionView*> const& elements) {
    for (auto const* element : elements) {
        if (element->requires_this()) {
            return true;
        }
    }
    return false;
}

bool ExpressionView::generate_constant_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                 std::int32_t const* true_label) const {
    if (!checked || !is_value || !compiler->optimize) {
        return false;
    }
    ConstantValue constant;
    compute_constant_value(compiler, &constant);
    auto const* label = constant.number.boolean() != 0 ? true_label : false_label;
    if (*label != 0) {
        assembler->add_jump_command(*label, IntermediateOpCode::jump, nullptr, location);
    }
    return true;
}

std::int32_t ExpressionView::integral_constant_value(ConstantValue const& constant) const {
    if (value_type.type != TypeInfoType::descriptor) {
        return 0;
    }
    auto const& descriptor = value_type.descriptor->name;
    if (descriptor.size() != 1) {
        return 0;
    }
    switch (descriptor[0]) {
    case 'I':
        return constant.number.integer;
    case 'S':
        return static_cast<std::int16_t>(constant.number.integer);
    case 'B':
        return static_cast<std::int8_t>(constant.number.integer);
    case 'C':
        return constant.number.character();
    case 'Z':
        return constant.number.boolean();
    default:
        return 0;
    }
}

bool ExpressionView::generate_push_constant_code(Compiler* compiler, Assembler* assembler) const {
    if (!checked) {
        return false;
    }
    if (!is_value || !compiler->optimize) {
        return false;
    }
    auto const location = this->location;
    if (value_type.type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& descriptor = value_type.descriptor->name;
    auto const single = descriptor.size() == 1 ? descriptor[0] : '\0';
    if (single == 'B' || single == 'C' || single == 'I' || single == 'S' || single == 'Z') {
        ConstantValue constant;
        compute_constant_value(compiler, &constant);
        auto const value = integral_constant_value(constant);
        return assembler->add_push_int(value, location);
    }
    if (single == 'J') {
        ConstantValue constant;
        compute_constant_value(compiler, &constant);
        return assembler->add_push_long(constant.number.long_integer, location);
    }
    if (single == 'F') {
        ConstantValue constant;
        compute_constant_value(compiler, &constant);
        return assembler->add_push_float(constant.number.single, location);
    }
    if (single == 'D') {
        ConstantValue constant;
        compute_constant_value(compiler, &constant);
        return assembler->add_push_double(constant.number.wide, location);
    }
    if (!same_name(value_type.descriptor.get(), compiler->string_class_name)) {
        return false;
    }
    if (conversion_mode >= 1 && conversion_mode <= 3) {
        return false;
    }
    if (as_symbol_expression() != nullptr) {
        return false;
    }
    ConstantValue constant;
    compute_constant_value(compiler, &constant);
    return assembler->add_push_string(constant.text, location);
}

ExpressionView const* ExpressionView::as_method_call() const {
    return nullptr;
}

ExpressionView const* ExpressionView::as_symbol_expression() const {
    return nullptr;
}

bool ExpressionView::check(Compiler*) {
    return checked;
}

bool ExpressionView::refers_to(Compiler const*, Declaration const*) const {
    return false;
}

bool ExpressionView::is_this() const {
    return false;
}

bool ExpressionView::is_super() const {
    return false;
}

StringAppendResult ExpressionView::generate_string_append_code(Compiler*, Assembler*) const {
    return StringAppendResult::not_applicable;
}

bool ExpressionView::requires_this() const {
    return false;
}

bool ExpressionView::generate_logic_push_value_code(ExpressionView const* left, ExpressionView const* right, Compiler* compiler,
                                                    Assembler* assembler, IntermediateOpCode short_circuit_jump) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const location = this->location;
    auto const left_pushed = left->generate_push_value_code(compiler, assembler);
    auto const label = assembler->next_label();
    assembler->append_command(IntermediateOpCode::duplicate, nullptr, location);
    assembler->add_jump_command(label, short_circuit_jump, nullptr, location);
    assembler->append_command(IntermediateOpCode::pop, nullptr, location);
    auto const right_pushed = right->generate_push_value_code(compiler, assembler);
    auto const result = right_pushed & left_pushed;
    assembler->add_jump_command(label, IntermediateOpCode::label, nullptr, location);
    return result;
}

bool ExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                    std::int32_t const* true_label) const {
    auto const location = this->location;
    auto const pushed = generate_push_value_code(compiler, assembler);
    if (!pushed) {
        return pushed;
    }
    if (*true_label != 0) {
        assembler->add_jump_command(*true_label, IntermediateOpCode::if_not_zero, nullptr, location);
        if (*false_label != 0) {
            assembler->add_jump_command(*false_label, IntermediateOpCode::jump, nullptr, location);
        }
        return pushed;
    }
    if (*false_label != 0) {
        assembler->add_jump_command(*false_label, IntermediateOpCode::if_zero, nullptr, location);
        return pushed;
    }
    assembler->append_command(IntermediateOpCode::pop, nullptr, location);
    return pushed;
}

bool ExpressionView::generate_push_converted_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!converted) {
        return false;
    }
    return conversion->generate_push_value_code(compiler, assembler);
}

char ExpressionView::single_character_type() const {
    if (value_type.type != TypeInfoType::descriptor) {
        return 0;
    }
    auto const& descriptor = value_type.descriptor->name;
    if (descriptor.size() != 1) {
        return 0;
    }
    return descriptor[0];
}

bool ExpressionView::is_wide_type() const {
    auto const type = single_character_type();
    return type == 'D' || type == 'J';
}

std::int32_t ExpressionView::constant_integer(Compiler* compiler) const {
    ConstantValue constant;
    compute_constant_value(compiler, &constant);
    return constant.number.integer;
}

IntegerOperands ExpressionView::classify_integer_operands(ExpressionView const* right, Compiler* compiler) const {
    if (checked) {
        if (constant_integer(compiler) != 0) {
            return IntegerOperands::both_variable;
        }
        return IntegerOperands::zero_on_left;
    }
    if (right->checked && right->constant_integer(compiler) == 0) {
        return IntegerOperands::zero_on_right;
    }
    return IntegerOperands::both_variable;
}

EqualityOperands ExpressionView::equality_operands(ExpressionView const* right) const {
    auto const type = single_character_type();
    if (type == 'Z' && right->value_type.is_boolean_type()) {
        return EqualityOperands::boolean;
    }
    if (type == 'I' && right->single_character_type() == 'I') {
        return EqualityOperands::integer;
    }
    if (type == 'F' && right->single_character_type() == 'F') {
        return EqualityOperands::single;
    }
    if (type == 'D' && right->single_character_type() == 'D') {
        return EqualityOperands::wide;
    }
    if (type == 'J' && right->single_character_type() == 'J') {
        return EqualityOperands::long_integer;
    }
    if (value_type.is_reference_descriptor() && right->value_type.is_reference_descriptor()) {
        return EqualityOperands::reference;
    }
    return EqualityOperands::none;
}

char const* ExpressionView::append_signature(Compiler const* compiler) const {
    if (value_type.is_string_type(compiler)) {
        return "(Lnlvm/lang/String;)Lnlvm/lang/StringBuilder;";
    }
    auto const& descriptor = value_type.descriptor->name;
    if (descriptor.size() > 1) {
        if (descriptor[0] == 'L' || descriptor[0] == '[') {
            return "(Lnlvm/lang/Object;)Lnlvm/lang/StringBuilder;";
        }
        return nullptr;
    }
    if (descriptor.empty()) {
        return nullptr;
    }
    switch (descriptor[0]) {
    case 'B':
    case 'I':
    case 'S':
        return "(I)Lnlvm/lang/StringBuilder;";
    case 'L':
        return "(Lnlvm/lang/Object;)Lnlvm/lang/StringBuilder;";
    case 'C':
        return "(C)Lnlvm/lang/StringBuilder;";
    case 'Z':
        return "(Z)Lnlvm/lang/StringBuilder;";
    case 'F':
        return "(F)Lnlvm/lang/StringBuilder;";
    case 'D':
        return "(D)Lnlvm/lang/StringBuilder;";
    case 'J':
        return "(J)Lnlvm/lang/StringBuilder;";
    default:
        return nullptr;
    }
}

bool ExpressionView::is_character_in(std::string_view characters) const {
    auto const character = single_character_type();
    return character != 0 && characters.find(character) != std::string_view::npos;
}

namespace {
struct NarrowingSteps {
    std::array<IntermediateOpCode, 2> opcodes{};
    std::size_t count = 0;
};

IntermediateOpCode widening_opcode(CompoundFlow flow, char type) {
    auto const integral = type == 'B' || type == 'C' || type == 'I' || type == 'S';
    switch (flow) {
    case CompoundFlow::long_integer:
        return integral ? IntermediateOpCode::convert_int_to_long : IntermediateOpCode::removed;
    case CompoundFlow::single:
        if (integral) {
            return IntermediateOpCode::convert_int_to_float;
        }
        return type == 'J' ? IntermediateOpCode::convert_long_to_float : IntermediateOpCode::removed;
    case CompoundFlow::wide:
        if (integral) {
            return IntermediateOpCode::convert_int_to_double;
        }
        if (type == 'F') {
            return IntermediateOpCode::convert_float_to_double;
        }
        return type == 'J' ? IntermediateOpCode::convert_long_to_double : IntermediateOpCode::removed;
    case CompoundFlow::integer:
        return IntermediateOpCode::removed;
    }
    return IntermediateOpCode::removed;
}

IntermediateOpCode narrowing_tail(char type) {
    switch (type) {
    case 'B':
        return IntermediateOpCode::int_to_byte;
    case 'C':
        return IntermediateOpCode::int_to_char;
    case 'S':
        return IntermediateOpCode::int_to_short;
    default:
        return IntermediateOpCode::removed;
    }
}

NarrowingSteps narrowing_through(IntermediateOpCode first, char type) {
    NarrowingSteps steps;
    auto const tail = narrowing_tail(type);
    if (type != 'I' && tail == IntermediateOpCode::removed) {
        return steps;
    }
    steps.opcodes = {first, tail};
    steps.count = tail == IntermediateOpCode::removed ? 1 : 2;
    return steps;
}

NarrowingSteps narrowing_single(IntermediateOpCode opcode) {
    NarrowingSteps steps;
    steps.opcodes[0] = opcode;
    steps.count = 1;
    return steps;
}
}

bool ExpressionView::generate_compound_code(ExpressionView const* right, Compiler* compiler, Assembler* assembler,
                                            SourceLocation const& location, CompoundFlow flow, IntermediateOpCode operator_opcode) const {
    auto const prepared = generate_pre_store_code(compiler, assembler, false);
    auto const left_pushed = generate_push_value_code(compiler, assembler);
    auto const left_widening = widening_opcode(flow, single_character_type());
    if (left_widening != IntermediateOpCode::removed) {
        assembler->append_command(left_widening, nullptr, location);
    }
    auto const right_pushed = right->generate_push_value_code(compiler, assembler);
    auto const right_widening = widening_opcode(flow, right->single_character_type());
    if (right_widening != IntermediateOpCode::removed) {
        assembler->append_command(right_widening, nullptr, location);
    }
    assembler->append_command(operator_opcode, nullptr, location);
    auto const type = single_character_type();
    NarrowingSteps steps;
    switch (flow) {
    case CompoundFlow::integer:
        if (auto const tail = narrowing_tail(type); tail != IntermediateOpCode::removed) {
            steps = narrowing_single(tail);
        }
        break;
    case CompoundFlow::long_integer:
        steps = narrowing_through(IntermediateOpCode::convert_long_to_int, type);
        break;
    case CompoundFlow::single:
        steps = type == 'J' ? narrowing_single(IntermediateOpCode::convert_float_to_long)
                            : narrowing_through(IntermediateOpCode::convert_float_to_int, type);
        break;
    case CompoundFlow::wide:
        if (type == 'F') {
            steps = narrowing_single(IntermediateOpCode::convert_double_to_float);
        } else if (type == 'J') {
            steps = narrowing_single(IntermediateOpCode::convert_double_to_long);
        } else {
            steps = narrowing_through(IntermediateOpCode::convert_double_to_int, type);
        }
        break;
    }
    for (std::size_t index = 0; index < steps.count; ++index) {
        assembler->append_command(steps.opcodes[index], nullptr, location);
    }
    auto const stored = generate_store_code(compiler, assembler, true);
    return stored & right_pushed & left_pushed & prepared;
}

bool ExpressionView::is_text_type(Compiler const* compiler) const {
    return value_type.type == TypeInfoType::descriptor &&
           (value_type.is_null_type() ||
            same_name(value_type.descriptor.get(), compiler->string_class_name));
}

char const* ExpressionView::builder_append_descriptor(Compiler const* compiler, std::int32_t* argument_words) const {
    *argument_words = 2;
    if (value_type.type != TypeInfoType::descriptor) {
        return nullptr;
    }
    if (is_text_type(compiler)) {
        return "(Lnlvm/lang/String;)Lnlvm/lang/StringBuilder;";
    }
    switch (single_character_type()) {
    case 'I':
        return "(I)Lnlvm/lang/StringBuilder;";
    case 'Z':
        return "(Z)Lnlvm/lang/StringBuilder;";
    case 'C':
        return "(C)Lnlvm/lang/StringBuilder;";
    case 'B':
        return "(B)Lnlvm/lang/StringBuilder;";
    case 'S':
        return "(S)Lnlvm/lang/StringBuilder;";
    case 'J':
        *argument_words = 3;
        return "(J)Lnlvm/lang/StringBuilder;";
    case 'F':
        return "(F)Lnlvm/lang/StringBuilder;";
    case 'D':
        *argument_words = 3;
        return "(D)Lnlvm/lang/StringBuilder;";
    default:
        return nullptr;
    }
}

bool ExpressionView::generate_string_target_append_code(ExpressionView const* right, Compiler* compiler, Assembler* assembler,
                                                        SourceLocation const& location) const {
    if (right->value_type.type != TypeInfoType::descriptor || (!right->is_text_type(compiler) && !right->is_character_in("BCISZJFD"))) {
        compiler->add_internal_error("not implemented operator+=", location);
        return false;
    }
    auto const class_index = assembler->builder_class_index(location);
    auto const constructor_index = assembler->builder_constructor_index(location, "(Lnlvm/lang/String;)V");
    auto const to_string_index = assembler->object_to_string_index(location);
    std::int32_t append_words = 0;
    auto const* const append_descriptor = right->builder_append_descriptor(compiler, &append_words);
    std::uint16_t append_index = 0;
    if (append_descriptor != nullptr) {
        append_index = assembler->builder_append_index(location, append_descriptor);
    }
    if (class_index == 0 || constructor_index == 0 || append_index == 0 || to_string_index == 0) {
        compiler->add_internal_error("String operator+=(?)", location);
        return false;
    }
    generate_pre_store_code(compiler, assembler, false);
    assembler->add_index_command(class_index, IntermediateOpCode::new_object, nullptr, location);
    assembler->append_command(IntermediateOpCode::duplicate, nullptr, location);
    generate_push_value_code(compiler, assembler);
    assembler->add_method_command(IntermediateOpCode::invoke_special, constructor_index, 2, 0, location, "StringBuilder(String)");
    right->generate_push_value_code(compiler, assembler);
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, append_index, append_words, 1, location, "StringBuilder StringBuilder.append(...)");
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, to_string_index, 1, 1, location, "String Object.toString()");
    return generate_store_code(compiler, assembler, true);
}

bool ExpressionView::generate_object_target_append_code(ExpressionView const* right, Compiler* compiler, Assembler* assembler,
                                                        SourceLocation const& location) const {
    if (right->value_type.type != TypeInfoType::descriptor || !same_name(right->value_type.descriptor.get(), compiler->string_class_name)) {
        compiler->add_internal_error("Object operator+=(?)", location);
        return false;
    }
    auto const class_index = assembler->builder_class_index(location);
    auto const constructor_index = assembler->builder_constructor_index(location, "()V");
    auto const to_string_index = assembler->object_to_string_index(location);
    auto const append_object_index = assembler->builder_append_index(location, "(Lnlvm/lang/Object;)Lnlvm/lang/StringBuilder;");
    auto const append_string_index = assembler->builder_append_index(location, "(Lnlvm/lang/String;)Lnlvm/lang/StringBuilder;");
    if (class_index == 0 || constructor_index == 0 || to_string_index == 0 || append_object_index == 0 || append_string_index == 0) {
        compiler->add_internal_error("WTF", location);
        return false;
    }
    generate_pre_store_code(compiler, assembler, false);
    assembler->add_index_command(class_index, IntermediateOpCode::new_object, nullptr, location);
    assembler->append_command(IntermediateOpCode::duplicate, nullptr, location);
    assembler->add_method_command(IntermediateOpCode::invoke_special, constructor_index, 1, 0, location, "StringBuilder()");
    generate_push_value_code(compiler, assembler);
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, append_object_index, 2, 1, location, "StringBuilder StringBuilder.append(...)");
    right->generate_push_value_code(compiler, assembler);
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, append_string_index, 2, 1, location, "StringBuilder StringBuilder.append(...)");
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, to_string_index, 1, 1, location, "String Object.toString()");
    return generate_store_code(compiler, assembler, true);
}

bool ExpressionView::check_increment_operand(ExpressionView* operand, IncrementOperation operation, Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!operand->check_rvalue(compiler) || !operand->check_lvalue(compiler)) {
        return is_value;
    }
    if (operand->value_type.is_numeric_type()) {
        is_value = true;
value_type.assign(operand->value_type);
        return is_value;
    }
    std::string message = "operator ";
    message.append(operation == IncrementOperation::increment ? "++" : "--");
    message.append(" cannot be applied to ");
    message.append(operand->value_type.to_string(true));
    compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
    return is_value;
}
}

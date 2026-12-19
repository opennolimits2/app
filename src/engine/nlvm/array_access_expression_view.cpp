#include "engine/nlvm/array_access_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <string>

namespace engine::nlvm {
namespace {
char const* const required_array_text = "required: array";

char const* const push_unknown_type_text = "unknown type in ArrayAccessExpression::generatePushRValueCode";

char const* const store_unknown_type_text = "unknown type in ArrayAccessExpression::generateStoreLValueCode";
}

bool ArrayAccessExpressionView::find_element_access(TypeInfo const& type, ElementAccess& access) {
    auto const& descriptor = type.descriptor->name;
    if (descriptor.size() > 1) {
        if (descriptor[0] != 'L' && descriptor[0] != '[') {
            return false;
        }
        access = {.load_opcode = IntermediateOpCode::load_reference_array, .store_opcode = IntermediateOpCode::store_reference_array, .wide = false};
        return true;
    }
    if (descriptor.size() != 1) {
        return false;
    }
    switch (descriptor[0]) {
    case 'B':
    case 'Z':
        access = {.load_opcode = IntermediateOpCode::load_byte_array, .store_opcode = IntermediateOpCode::store_byte_array, .wide = false};
        return true;
    case 'C':
        access = {.load_opcode = IntermediateOpCode::load_char_array, .store_opcode = IntermediateOpCode::store_char_array, .wide = false};
        return true;
    case 'D':
        access = {.load_opcode = IntermediateOpCode::load_double_array, .store_opcode = IntermediateOpCode::store_double_array, .wide = true};
        return true;
    case 'F':
        access = {.load_opcode = IntermediateOpCode::load_float_array, .store_opcode = IntermediateOpCode::store_float_array, .wide = false};
        return true;
    case 'I':
        access = {.load_opcode = IntermediateOpCode::load_int_array, .store_opcode = IntermediateOpCode::store_int_array, .wide = false};
        return true;
    case 'S':
        access = {.load_opcode = IntermediateOpCode::load_short_array, .store_opcode = IntermediateOpCode::store_short_array, .wide = false};
        return true;
    case 'J':
        access = {.load_opcode = IntermediateOpCode::load_long_array, .store_opcode = IntermediateOpCode::store_long_array, .wide = true};
        return true;
    default:
        return false;
    }
}

void ArrayAccessExpressionView::assign_element_type(Compiler* compiler) {
    auto const& array_name = array->value_type.descriptor->name;
    std::string element_name(array_name);
    element_name.erase(0, 1);
    value_type.set_descriptor(compiler->intern_string(element_name));
}

bool ArrayAccessExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (index->check_rvalue(compiler)) {
        TypeInfo integer_type;
        integer_type.set_descriptor(compiler->int_type_name);
        if (compiler->convert_for_assignment(&location, &index, &integer_type) && array->check_rvalue(compiler)) {
            if (array->value_type.is_array_type()) {
                assign_element_type(compiler);
                is_value = true;
            } else {
                compiler->add_error(CompilerMessageCode::incompatible_types, required_array_text, location);
            }
        }
    }
    return is_value;
}

bool ArrayAccessExpressionView::check_lvalue(Compiler* compiler) {
    if (is_variable) {
        return true;
    }
    if (index->check_rvalue(compiler)) {
        TypeInfo integer_type;
        integer_type.set_descriptor(compiler->int_type_name);
        if (compiler->convert_for_assignment(&location, &index, &integer_type) && array->check_lvalue(compiler) &&
            array->check_rvalue(compiler)) {
            if (array->value_type.is_array_type()) {
                assign_element_type(compiler);
                is_variable = true;
            } else {
                compiler->add_error(CompilerMessageCode::incompatible_types, required_array_text, location);
            }
        }
    }
    return is_variable;
}

bool ArrayAccessExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const array_pushed = array->generate_push_value_code(compiler, assembler);
    auto const index_pushed = index->generate_push_value_code(compiler, assembler);
    auto const location = this->location;
    ElementAccess access{};
    if (value_type.type != TypeInfoType::descriptor || !find_element_access(value_type, access)) {
        compiler->add_internal_error(push_unknown_type_text, location);
        return false;
    }
    assembler->append_command(access.load_opcode, nullptr, location);
    return index_pushed && array_pushed;
}

bool ArrayAccessExpressionView::generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    auto const location = this->location;
    ElementAccess access{};
    if (value_type.type != TypeInfoType::descriptor || !find_element_access(value_type, access)) {
        compiler->add_internal_error(store_unknown_type_text, location);
        return false;
    }
    if (keep_value) {
        assembler->append_command(access.wide ? IntermediateOpCode::duplicate_wide_below_two : IntermediateOpCode::duplicate_below_two, nullptr,
                                  location);
    }
    assembler->append_command(access.store_opcode, nullptr, location);
    return true;
}

ArrayAccessExpressionView::ArrayAccessExpressionView(SourceLocation const& location, ExpressionView* array_value, ExpressionView* index_value)
    : ExpressionView(location), array(array_value), index(index_value) {
}

bool ArrayAccessExpressionView::requires_this() const {
    if (array->requires_this()) {
        return true;
    }
    return index->requires_this();
}

bool ArrayAccessExpressionView::generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    auto const wide = is_wide_type();
    auto const location = this->location;
    if (keep_value) {
        assembler->append_command(wide ? IntermediateOpCode::duplicate_wide : IntermediateOpCode::duplicate, nullptr, location);
    }
    auto const array_pushed = array->generate_push_value_code(compiler, assembler);
    auto const index_pushed = index->generate_push_value_code(compiler, assembler);
    bool const result = index_pushed & array_pushed;
    if (!keep_value) {
        return result;
    }
    assembler->append_command(wide ? IntermediateOpCode::duplicate_wide_below_two : IntermediateOpCode::duplicate_wide_below_one, nullptr,
                              location);
    assembler->append_command(IntermediateOpCode::pop_wide, nullptr, location);
    return result;
}
}

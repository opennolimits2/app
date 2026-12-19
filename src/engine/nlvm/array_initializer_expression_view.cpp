#include "engine/nlvm/array_initializer_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
char const* const not_an_array_text = "not an array in ArrayInitializerExpression::checkRValueArrayInitializer";

char const* const invalid_array_type_text = "invalid array type";
}

ArrayInitializerExpressionView::ArrayInitializerExpressionView(SourceLocation const& location, ExpressionView* first_element)
    : ExpressionView(location) {
    if (first_element != nullptr) {
        append(first_element);
    }
}

ArrayInitializerExpressionView::~ArrayInitializerExpressionView() = default;

bool ArrayInitializerExpressionView::resolve_with_type(Compiler* compiler, TypeInfo const* type) {
    if (converted) {
        return true;
    }
    if (!type->is_array_type()) {
        compiler->add_internal_error(not_an_array_text, location);
        return converted;
    }
    std::string name(type->descriptor->name);
    if (name.empty() || name[0] != '[') {
        compiler->add_internal_error(invalid_array_type_text, location);
        return converted;
    }
    value_type.assign(*type);
    name.erase(0, 1);
    element_type.set_descriptor(compiler->intern_string(name));
    converted = true;
    for (std::size_t index = 0; index < elements.size(); ++index) {
        auto* element = elements[index];
        if (element_type.is_array_type()) {
            if (!element->resolve_with_type(compiler, &element_type)) {
                converted = false;
            }
            continue;
        }
        if (!element->check_rvalue(compiler)) {
            converted = false;
            continue;
        }
        if (!converted) {
            continue;
        }
        if (compiler->convert_for_assignment(&element->location, &element, &element_type)) {
            elements[index] = element;
        } else {
            converted = false;
        }
    }
    return converted;
}

bool ArrayInitializerExpressionView::generate_push_converted_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!converted) {
        return false;
    }
    SourceLocation const location = this->location;
    if (elements.size() > INT32_MAX) {
        compiler->add_internal_error("too many sub expressions", location);
        return false;
    }
    auto const element_count = elements.size();
    assembler->add_push_int(static_cast<std::int32_t>(element_count), location);
    auto const emit_elements = [&](bool (*push)(ExpressionView*, Compiler*, Assembler*), IntermediateOpCode store_opcode, bool initial) {
        auto generated = initial;
        for (std::size_t index = 0; index != element_count; ++index) {
            assembler->append_command(IntermediateOpCode::duplicate, nullptr, location);
            assembler->add_push_int(static_cast<std::int32_t>(index), location);
            auto const pushed = push(elements[index], compiler, assembler);
            generated = pushed && generated;
            assembler->append_command(store_opcode, nullptr, location);
        }
        return generated;
    };
    PrimitiveArray primitive;
    if (find_primitive_array(element_type, &primitive)) {
        assembler->add_new_array(primitive.array_type, location, nullptr);
        if (static_cast<std::uint32_t>(element_count) == 0) {
            return true;
        }
        return emit_elements(push_element, primitive.store_opcode, true);
    }
    auto const emit_reference_array = [&](std::string const& class_name, bool (*push)(ExpressionView*, Compiler*, Assembler*)) {
        auto generated = false;
        auto const index = assembler->class_constant_index(location, class_name);
        if (index != 0) {
            assembler->add_index_command(index, IntermediateOpCode::new_reference_array, nullptr, location);
            generated = true;
        }
        if (static_cast<std::uint32_t>(element_count) == 0) {
            return generated;
        }
        return emit_elements(push, IntermediateOpCode::store_reference_array, generated);
    };
    if (element_type.is_array_type()) {
        std::string name(element_type.descriptor->name);
        if (name.size() < 2 || name[0] != '[') {
            compiler->add_internal_error("strange type descriptor", location);
            return false;
        }
        return emit_reference_array(name, push_array_element);
    }
    if (element_type.is_reference_type()) {
        std::string name(element_type.descriptor->name);
        if (name.size() < 3 || (name[0] != 'L' && name[name.size() - 1] != ';')) {
            compiler->add_internal_error("strange type descriptor", location);
            return false;
        }
        name.erase(name.size() - 1, 1);
        name.erase(0, 1);
        return emit_reference_array(name, push_element);
    }
    compiler->add_internal_error("unsupported type in: NLVMArrayInitializerExpr::generatePushRValueArrayInitializerCode", location);
    return false;
}

bool ArrayInitializerExpressionView::find_primitive_array(TypeInfo const& type, PrimitiveArray* array) {
    if (type.type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = type.descriptor->name;
    if (name.size() != 1) {
        return false;
    }
    switch (name[0]) {
    case 'Z':
        *array = {.array_type = NlvmArrayElementType::boolean_value, .store_opcode = IntermediateOpCode::store_byte_array};
        return true;
    case 'C':
        *array = {.array_type = NlvmArrayElementType::char_value, .store_opcode = IntermediateOpCode::store_char_array};
        return true;
    case 'F':
        *array = {.array_type = NlvmArrayElementType::float_value, .store_opcode = IntermediateOpCode::store_float_array};
        return true;
    case 'D':
        *array = {.array_type = NlvmArrayElementType::double_value, .store_opcode = IntermediateOpCode::store_double_array};
        return true;
    case 'B':
        *array = {.array_type = NlvmArrayElementType::byte_value, .store_opcode = IntermediateOpCode::store_byte_array};
        return true;
    case 'S':
        *array = {.array_type = NlvmArrayElementType::short_value, .store_opcode = IntermediateOpCode::store_short_array};
        return true;
    case 'I':
        *array = {.array_type = NlvmArrayElementType::int_value, .store_opcode = IntermediateOpCode::store_int_array};
        return true;
    case 'J':
        *array = {.array_type = NlvmArrayElementType::long_value, .store_opcode = IntermediateOpCode::store_long_array};
        return true;
    default:
        return false;
    }
}

bool ArrayInitializerExpressionView::push_element(ExpressionView* element, Compiler* compiler, Assembler* assembler) {
    return element->generate_push_value_code(compiler, assembler);
}

bool ArrayInitializerExpressionView::push_array_element(ExpressionView* element, Compiler* compiler, Assembler* assembler) {
    return element->generate_push_converted_value_code(compiler, assembler);
}

bool ArrayInitializerExpressionView::requires_this() const {
    return any_requires_this(elements);
}

void ArrayInitializerExpressionView::append(ExpressionView* element) {
    elements.push_back(element);
}
}

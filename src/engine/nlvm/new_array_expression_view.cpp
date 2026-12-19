#include "engine/nlvm/new_array_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
NewArrayExpressionView::NewArrayExpressionView(SourceLocation const& location, ExpressionView* type_value,
                                               ExpressionListView const* dimensions_value, std::int32_t extra_dimensions_value)
    : ExpressionView(location), type(type_value), dimensions(dimensions_value), extra_dimensions(extra_dimensions_value) {
}

bool NewArrayExpressionView::requires_this() const {
    if (type->requires_this()) {
        return true;
    }
    return any_requires_this(dimensions->elements);
}

namespace {
char const* const not_implemented_text = "not implemented type or dimension for 'new array'";

char const* const zero_length_text = "zero length descriptor";
}

bool NewArrayExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    std::uint64_t count = 0;
    if (dimensions != nullptr) {
        count = dimensions->elements.size();
        if ((count & 0xffffffffull) == 0 && initializer == nullptr) {
            compiler->add_error(CompilerMessageCode::missing_array_dimension, nullptr, location);
            return is_value;
        }
        if (static_cast<std::int32_t>(count) >= 1 && initializer != nullptr) {
            compiler->add_error(CompilerMessageCode::syntax_error_with_text, "; expected", location);
            return is_value;
        }
    } else if (initializer == nullptr) {
        compiler->add_error(CompilerMessageCode::missing_array_dimension, nullptr, location);
        return is_value;
    }
    auto const total_dimensions = extra_dimensions + static_cast<std::int32_t>(count);
    if (type->check_rvalue(compiler)) {
        auto const* const element_type = &type->value_type;
        auto const is_void = element_type->type == TypeInfoType::descriptor && element_type->descriptor->name.size() == 1 &&
                             element_type->descriptor->name[0] == 'V';
        if (is_void) {
            auto const text = element_type->to_string(true);
            compiler->add_error(CompilerMessageCode::type_not_allowed, text.c_str(), location);
        } else if (compiler->resolve_declared_type(&location, element_type, total_dimensions, &value_type)) {
            is_value = true;
        }
    }
    if (!is_value) {
        return is_value;
    }
    if (initializer != nullptr) {
        is_value = initializer->resolve_with_type(compiler, &value_type);
        return is_value;
    }
    for (auto*& slot : const_cast<ExpressionListView*>(dimensions)->elements) {
        auto* element = slot;
        if (!element->check_rvalue(compiler)) {
            is_value = false;
            continue;
        }
        TypeInfo integer_type;
        integer_type.set_descriptor(compiler->int_type_name);
        if (compiler->convert_for_assignment(&location, &element, &integer_type)) {
            slot = element;
        } else {
            is_value = false;
        }
    }
    return is_value;
}

bool NewArrayExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (initializer != nullptr) {
        return initializer->generate_push_converted_value_code(compiler, assembler);
    }
    auto const location = this->location;
    auto const& descriptor = value_type.descriptor->name;
    auto const push_dimension = [&] { return dimensions->elements[0]->generate_push_value_code(compiler, assembler); };
    auto const primitive_array = [&](NlvmArrayElementType array_type) {
        auto const pushed = push_dimension();
        assembler->add_new_array(array_type, location, nullptr);
        return pushed;
    };
    if (descriptor == "[Z") {
        return primitive_array(NlvmArrayElementType::boolean_value);
    }
    if (descriptor == "[C") {
        return primitive_array(NlvmArrayElementType::char_value);
    }
    if (descriptor == "[F") {
        return primitive_array(NlvmArrayElementType::float_value);
    }
    if (descriptor == "[D") {
        return primitive_array(NlvmArrayElementType::double_value);
    }
    if (descriptor == "[B") {
        return primitive_array(NlvmArrayElementType::byte_value);
    }
    if (descriptor == "[S") {
        return primitive_array(NlvmArrayElementType::short_value);
    }
    if (descriptor == "[I") {
        return primitive_array(NlvmArrayElementType::int_value);
    }
    if (descriptor == "[J") {
        return primitive_array(NlvmArrayElementType::long_value);
    }
    if (descriptor.size() >= 3 && descriptor[0] == '[') {
        if (descriptor[1] == 'L' && descriptor.back() == ';') {
            std::string class_name(descriptor.c_str() + 2);
            class_name.erase(class_name.size() - 1, 1);
            if (class_name.empty()) {
                compiler->add_internal_error(zero_length_text, location);
                return false;
            }
            auto const index = assembler->class_constant_index(location, class_name);
            if (index == 0) {
                return false;
            }
            auto const pushed = push_dimension();
            assembler->add_index_command(index, IntermediateOpCode::new_reference_array, nullptr, location);
            return pushed;
        }
        if (descriptor[1] == '[') {
            auto const index = assembler->class_constant_index(location, descriptor);
            if (index == 0) {
                return false;
            }
            auto const dimension_count = static_cast<std::int32_t>(dimensions->elements.size());
            auto pushed = true;
            for (auto const* dimension : dimensions->elements) {
                pushed = dimension->generate_push_value_code(compiler, assembler) && pushed;
            }
            assembler->add_multi_new_array(index, dimension_count, location, nullptr);
            return pushed;
        }
    }
    compiler->add_internal_error(not_implemented_text, location);
    return false;
}
}

#include "engine/nlvm/new_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_references.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
NewExpressionView::NewExpressionView(SourceLocation const& location, ExpressionView* type_value, ExpressionListView const* arguments_value)
    : ExpressionView(location), type(type_value), arguments(arguments_value) {
}

bool NewExpressionView::requires_this() const {
    if (type->requires_this()) {
        return true;
    }
    if (arguments == nullptr) {
        return false;
    }
    return any_requires_this(arguments->elements);
}

bool NewExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const location = this->location;
    auto const& class_name = class_declaration->type_info.descriptor->name;
    auto const class_index = assembler->class_constant_index(location, class_name);
    auto const method_index = assembler->special_method_constant_index(
        location, class_name, constructor->name->name, constructor->method_descriptor->name);
    if (class_index == 0 || method_index == 0) {
        return false;
    }
    assembler->add_index_command(class_index, IntermediateOpCode::new_object, nullptr, location);
    assembler->append_command(IntermediateOpCode::duplicate, nullptr, location);
    auto pushed = true;
    if (arguments != nullptr) {
        for (auto const* element : arguments->elements) {
            pushed = element->generate_push_value_code(compiler, assembler) & pushed;
        }
    }
    auto const* const descriptor = constructor->method_descriptor->name.c_str();
    auto const argument_words = parse_method_signature(1, descriptor, nullptr, nullptr, nullptr);
    char result_type;
    auto const result_words = parse_method_return_type(descriptor, &result_type, nullptr, nullptr);
    assembler->add_method_command(IntermediateOpCode::invoke_special, method_index, argument_words, result_words, location, nullptr);
    return pushed;
}
}

#include "engine/nlvm/instance_of_expression_view.hpp"

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
InstanceOfExpressionView::InstanceOfExpressionView(SourceLocation const& location, ExpressionView* operand_value,
                                                   ExpressionView* type_value, std::int32_t dimensions)
    : ExpressionView(location), operand(operand_value), type(type_value), dimension_count(dimensions) {
}

bool InstanceOfExpressionView::requires_this() const {
    if (operand->requires_this()) {
        return true;
    }
    return type->requires_this();
}

std::uint16_t InstanceOfExpressionView::emit_instanceof(Compiler* compiler, Assembler* assembler, SourceLocation const& location) const {
    auto const index =
        assembler->class_constant_index(location, compiler->generate_class_name_from_reference_value_type(target_type).info.descriptor->name);
    if (index != 0) {
        assembler->add_index_command(index, IntermediateOpCode::instanceof, nullptr, location);
    }
    return index;
}

InstanceOfExpressionView::~InstanceOfExpressionView() = default;

bool InstanceOfExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const pushed = operand->generate_push_value_code(compiler, assembler);
    SourceLocation const location = this->location;
    emit_instanceof(compiler, assembler, location);
    return pushed;
}

bool InstanceOfExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                              std::int32_t const* true_label) const {
    if (!is_value) {
        return false;
    }
    auto const pushed = operand->generate_push_value_code(compiler, assembler);
    SourceLocation const location = this->location;
    if (emit_instanceof(compiler, assembler, location) == 0) {
        return false;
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

bool InstanceOfExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!operand->check_rvalue(compiler) || !type->check_type(compiler)) {
        return is_value;
    }
    auto const& location = this->location;
    auto const* const declared_type = &type->value_type;
    if (!compiler->resolve_declared_type(&location, declared_type, dimension_count, &target_type)) {
        return is_value;
    }
    auto& source = operand->value_type;
    auto const accept = [&] {
        value_type.set_descriptor(compiler->boolean_type_name);
        is_value = true;
    };
    auto const finish = [&] {
        if (!is_value) {
            compiler->add_type_mismatch_error(target_type, source, location);
        }
        return is_value;
    };
    if (!source.is_reference_descriptor() || !target_type.is_reference_type()) {
        return finish();
    }
    if ((same_name(source.descriptor.get(), compiler->object_descriptor_name) && target_type.is_array_type()) ||
        (source.is_array_type() && same_name(target_type.descriptor.get(), compiler->object_descriptor_name))) {
        accept();
        return is_value;
    }
    if (source.is_array_type() && target_type.is_array_type()) {
        auto const source_dimensions = static_cast<std::int32_t>(source.array_dimensions());
        auto const target_dimensions = static_cast<std::int32_t>(target_type.array_dimensions());
        auto const target_element = compiler->generate_array_element_value_type_from_array_type(target_type, target_dimensions);
        auto const source_element = compiler->generate_array_element_value_type_from_array_type(source, source_dimensions);
        if (source_dimensions > target_dimensions) {
            if (same_name(target_element.info.descriptor.get(), compiler->object_descriptor_name) && source_element.info.is_reference_type()) {
                accept();
            }
        } else if (source_dimensions < target_dimensions) {
            if (same_name(source_element.info.descriptor.get(), compiler->object_descriptor_name) && target_element.info.is_reference_type()) {
                accept();
            }
        } else if (source_element.info.is_reference_type() && target_element.info.is_reference_type()) {
            ClassDeclaration* source_class = nullptr;
            ClassDeclaration* target_class = nullptr;
            if (compiler->check_get_class_declaration(location, source_element.info, &source_class) &&
                compiler->check_get_class_declaration(location, target_element.info, &target_class)) {
                if (source_class->derives_from(target_class, nullptr) || target_class->derives_from(source_class, nullptr)) {
                    accept();
                }
            }
        }
        return finish();
    }
    if (source.is_array_type() || target_type.is_array_type()) {
        return finish();
    }
    ClassDeclaration* source_class = nullptr;
    ClassDeclaration* target_class = nullptr;
    if (!compiler->check_get_class_declaration(location, source, &source_class)) {
        return finish();
    }
    if (!compiler->check_get_class_declaration(location, target_type, &target_class)) {
        return finish();
    }
    if (source_class->derives_from(target_class, nullptr) || target_class->derives_from(source_class, nullptr)) {
        accept();
    }
    return finish();
}
}

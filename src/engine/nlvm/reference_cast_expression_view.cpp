#include "engine/nlvm/reference_cast_expression_view.hpp"

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
bool ReferenceCastExpressionView::requires_this() const {
    return operand->requires_this();
}

void ReferenceCastExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    if (conversion_mode == 3) {
        constant->number.integer = 0;
        return;
    }
    operand->compute_constant_value(compiler, constant);
}

ReferenceCastExpressionView::ReferenceCastExpressionView(SourceLocation const& location, ExpressionView* cast_operand,
                                                         TypeInfo const& type, bool is_explicit_cast)
    : ExpressionView(location), operand(cast_operand), is_explicit_cast(is_explicit_cast) {
    target_type.type = type.type;
    target_type.descriptor = type.descriptor;
}

namespace {
constexpr std::uint8_t null_conversion_mode = 3;

bool is_empty_class_descriptor(TypeInfo const& type) {
    return type.descriptor->name == "L;";
}
}

ReferenceCastExpressionView::~ReferenceCastExpressionView() = default;

bool ReferenceCastExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const pushed = operand->generate_push_value_code(compiler, assembler);
    if (cast_state) {
        SourceLocation const location = this->location;
        auto const index =
            assembler->class_constant_index(location, compiler->generate_class_name_from_reference_value_type(target_type).info.descriptor->name);
        if (index != 0) {
            assembler->add_index_command(index, IntermediateOpCode::check_cast, nullptr, location);
        }
    }
    return pushed;
}

bool ReferenceCastExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!operand->check_rvalue(compiler)) {
        return is_value;
    }
    auto& source = operand->value_type;
    auto const& location = this->location;
    auto const accept = [&] {
        value_type.assign(target_type);
        is_value = true;
    };
    auto const accept_with_check = [&] {
        accept();
        cast_state = true;
    };
    auto const finish = [&] {
        if (!is_value) {
            compiler->add_type_mismatch_error(target_type, source, location);
        }
        return is_value;
    };
    if (!source.is_reference_descriptor() || !target_type.is_reference_descriptor() || is_empty_class_descriptor(target_type)) {
        return finish();
    }
    if (source.is_null_type()) {
        conversion_mode = null_conversion_mode;
        checked = true;
        accept();
        return is_value;
    }
    if (source.is_array_type() && target_type.is_reference_type() && same_name(target_type.descriptor.get(), compiler->object_descriptor_name)) {
        accept();
        return is_value;
    }
    if (source.is_reference_type() && same_name(source.descriptor.get(), compiler->object_descriptor_name) && target_type.is_array_type()) {
        accept_with_check();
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
            if (is_explicit_cast && same_name(source_element.info.descriptor.get(), compiler->object_descriptor_name) &&
                target_element.info.is_reference_type()) {
                accept_with_check();
            }
        } else if (source_element.info.is_reference_type() && target_element.info.is_reference_type()) {
            ClassDeclaration* source_class = nullptr;
            ClassDeclaration* target_class = nullptr;
            if (compiler->check_get_class_declaration(location, source_element.info, &source_class) &&
                compiler->check_get_class_declaration(location, target_element.info, &target_class)) {
                if (source_class->derives_from(target_class, nullptr)) {
                    accept();
                } else if (is_explicit_cast && target_class->derives_from(source_class, nullptr)) {
                    accept_with_check();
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
    if (source_class->derives_from(target_class, nullptr)) {
        accept();
    } else if (is_explicit_cast && target_class->derives_from(source_class, nullptr)) {
        accept_with_check();
    }
    return finish();
}
}

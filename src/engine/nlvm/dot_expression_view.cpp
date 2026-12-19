#include "engine/nlvm/dot_expression_view.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace engine::nlvm {
DotExpressionView::DotExpressionView(SourceLocation const& location, ExpressionView* object_value, Symbol* member_name_value)
    : ExpressionView(location), object(object_value), member_name(IntrusivePointer<Symbol>::retained(member_name_value)) {}

bool DotExpressionView::requires_this() const {
    if (type_access) {
        return false;
    }
    return !static_access;
}

void DotExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    if (!constant_field) {
        member->compute_constant_value(compiler, constant);
        return;
    }
    constant->number = constant_number;
    constant->references_field = true;
}

bool DotExpressionView::generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    auto const variable = is_variable;
    if (!variable) {
        return false;
    }
    auto const wide = is_wide_type();
    auto const location = this->location;
    if (keep_value) {
        assembler->append_command(wide ? IntermediateOpCode::duplicate_wide : IntermediateOpCode::duplicate, nullptr, location);
    }
    if (static_access) {
        return true;
    }
    object->generate_push_value_code(compiler, assembler);
    if (!keep_value) {
        return true;
    }
    if (wide) {
        assembler->append_command(IntermediateOpCode::duplicate_below_two, nullptr, location);
        assembler->append_command(IntermediateOpCode::pop, nullptr, location);
        return true;
    }
    assembler->append_command(IntermediateOpCode::swap, nullptr, location);
    return true;
}

DotExpressionView::~DotExpressionView() = default;

namespace {
constexpr std::uint32_t private_modifier = 0x2;

constexpr std::uint32_t abstract_modifier = 0x400;

constexpr std::uint32_t static_modifier = 0x8;

constexpr std::uint32_t final_modifier = 0x10;
}

std::string DotExpressionView::quoted_type_name(TypeInfo const& type) {
    std::string text = "\"";
    text.append(type.to_string(true));
    text.append("\"");
    return text;
}

bool DotExpressionView::is_array_length() const {
    return array_access && member_name->name == "length";
}

bool DotExpressionView::object_supports_member_access() const {
    if (object_type.type == TypeInfoType::class_name) {
        return true;
    }
    return object_type.type == TypeInfoType::descriptor && object_type.is_reference_type();
}

bool DotExpressionView::check_type(Compiler* compiler) {
    if (resolved) {
        return true;
    }
    if (object->check_type(compiler)) {
        auto& object_value_type = object->value_type;
        if (object_value_type.type == TypeInfoType::package_name) {
            std::string path = object_value_type.descriptor->name;
            path.push_back('/');
            path.append(member_name->name);
            if (compiler->check_get_package_type(&location, compiler->intern_string(path), &value_type)) {
                resolved = true;
            }
        } else {
            std::string text = "required: package, found: ";
            text.append(object->value_type.to_string(true));
            compiler->add_error(CompilerMessageCode::incompatible_types, text.c_str(), location);
        }
    }
    return resolved;
}

bool DotExpressionView::check_object_type(Compiler* compiler) {
    if (class_declaration != nullptr || array_access) {
        return true;
    }
    if (!object->check_rvalue(compiler)) {
        return false;
    }
    object_type.assign(object->value_type);
    object_converted = object->conversion_mode == 1;
    if (!compiler->check_type_access(location, object_type, compiler->class_definition)) {
        return false;
    }
    if (object_type.type == TypeInfoType::class_name) {
        return compiler->check_get_class_declaration(location, object_type, &class_declaration);
    }
    auto const is_reference = object_type.is_reference_type();
    if (!is_reference) {
        if (object_type.type == TypeInfoType::package_name) {
            return true;
        }
        std::string text = object_type.to_string(true);
        compiler->add_error(CompilerMessageCode::cannot_be_dereferenced, text.c_str(), location);
        return false;
    }
    if (object_type.type == TypeInfoType::package_name) {
        return true;
    }
    if (object_type.type == TypeInfoType::descriptor && object_type.descriptor->name.size() > 1 && object_type.descriptor->name[0] == '[') {
        TypeInfo array_class_type;
        array_class_type.set_class_name(compiler->array_class_name);
        auto const checked = compiler->check_get_class_declaration(location, array_class_type, &class_declaration);
        array_access = true;
        return checked;
    }
    return compiler->check_get_class_declaration(location, object_type, &class_declaration);
}

bool DotExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!check_object_type(compiler)) {
        return is_value;
    }
    if (object_type.type == TypeInfoType::package_name) {
        std::string path = object_type.descriptor->name;
        path.push_back('/');
        path.append(member_name->name);
        Declaration* declaration = nullptr;
        is_value = compiler->check_get_declaration(&location, compiler->intern_string(path), &declaration, &value_type);
        if (declaration != nullptr) {
            class_declaration = const_cast<ClassDeclaration*>(declaration->query_class_declaration());
        }
        return is_value;
    }
    if (is_array_length()) {
        is_value = true;
        static_access = false;
        value_type.set_descriptor(compiler->int_type_name);
        return is_value;
    }
    member_owner = nullptr;
    auto* const field = class_declaration->find_field(true, compiler, compiler->class_definition, member_name.get(), &member_owner, &location);
    if (field == nullptr) {
        return is_value;
    }
    value_type.assign(field->type_info);
    if (value_type.type == TypeInfoType::none) {
        compiler->add_internal_error("empty type in DotExpression::checkRValue", location);
        return is_value;
    }
    auto const modifiers = static_cast<std::uint32_t>(field->modifiers);
    if ((modifiers & static_modifier) != 0) {
        if ((modifiers & final_modifier) != 0) {
            auto* const initializer = field->initializer;
            if (initializer != nullptr) {
                initializer->check(compiler);
                if (initializer->is_value && initializer->checked && value_type.equals(initializer->value_type)) {
                    member = initializer;
                    checked = true;
                }
            }
        }
        is_value = true;
        static_access = true;
        return is_value;
    }
    if (!object_type.is_reference_type()) {
        compiler->add_error(CompilerMessageCode::non_static_variable_from_static_context, member_name->name.c_str(), location);
        static_access = false;
        return is_value;
    }
    is_value = true;
    static_access = false;
    return is_value;
}

bool DotExpressionView::check_method(Compiler* compiler, ExpressionListView const* arguments) {
    if (loads_this) {
        return true;
    }
    if (!check_object_type(compiler)) {
        return loads_this;
    }
    if (object_type.type == TypeInfoType::package_name) {
        auto const text = quoted_type_name(object_type);
        compiler->add_error(CompilerMessageCode::cannot_be_dereferenced, text.c_str(), location);
        return loads_this;
    }
    ASSERT(class_declaration != nullptr);
    method_owner = nullptr;
    auto* const method = class_declaration->find_method(compiler, compiler->class_definition, member_name.get(), arguments, &method_owner, nullptr,
                                                        &location, true);
    if (method == nullptr) {
        return loads_this;
    }
    auto const modifiers = static_cast<std::uint32_t>(method->modifiers);
    if ((modifiers & static_modifier) != 0) {
        declared_type.set_method_descriptor(method->method_descriptor);
        value_type.assign(method->return_type_info);
        loads_this = true;
        type_access = true;
        auto const* const math_class = class_declaration;
        if (arguments != nullptr && math_class->class_name == "nlvm/lang/Math" && arguments->elements.size() == 1 &&
            method->method_descriptor->name == "(D)D") {
            auto* const argument = arguments->elements[0];
            if (argument->checked && argument->value_type.type == TypeInfoType::descriptor && argument->value_type.descriptor->name == "D") {
                auto const& function_name = method->name->name;
                auto const fold = [&](double factor) {
                    checked = true;
                    constant_field = true;
                    ConstantValue constant;
                    argument->compute_constant_value(compiler, &constant);
                    constant_number.wide = constant.number.wide * factor;
                };
                if (function_name == "toRadians") {
                    fold(radians(1.0));
                } else if (function_name == "toDegrees") {
                    fold(0x1.ca5dc1a63c1f8p5);
                } else if (function_name == "sqrt") {
                    ConstantValue constant;
                    argument->compute_constant_value(compiler, &constant);
                    auto const value = constant.number.wide;
                    if (value >= 0.0 && value < 986316800.0) {
                        checked = true;
                        constant_field = true;
                        constant_number.wide = std::sqrt(value);
                    }
                }
            }
        }
    } else if (object_type.type != TypeInfoType::descriptor || !object_type.is_reference_type()) {
        compiler->add_error(CompilerMessageCode::non_static_method_from_static_context, member_name->name.c_str(), location);
        type_access = false;
    } else if (object_converted && (modifiers & abstract_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::abstract_method_accessed_directly, member_name->name.c_str(), location);
    } else {
        declared_type.set_method_descriptor(method->method_descriptor);
        value_type.assign(method->return_type_info);
        loads_this = true;
        type_access = false;
    }
    if (!loads_this) {
        return false;
    }
    if ((modifiers & static_modifier) != 0) {
        special_call = false;
        return true;
    }
    if (object_converted) {
        if ((modifiers & abstract_modifier) == 0) {
            special_call = true;
        }
        return true;
    }
    if ((modifiers & private_modifier) != 0 || (modifiers & final_modifier) != 0) {
        special_call = true;
        return true;
    }
    special_call = false;
    if (method_owner != nullptr && (static_cast<std::uint32_t>(method_owner->modifiers) & final_modifier) != 0) {
        special_call = true;
    }
    return true;
}

bool DotExpressionView::generate_method_call_code(Compiler* compiler, Assembler* assembler) const {
    if (!loads_this) {
        return false;
    }
    auto const location = this->location;
    if (!object_supports_member_access()) {
        compiler->add_internal_error("unsupported type in DotExpression::generateMethodCallCode", location);
        return false;
    }
    auto owner_is_interface = false;
    if (!special_call && !type_access) {
        ASSERT(class_declaration != nullptr);
        owner_is_interface = method_owner->interface_flag;
    }
    std::string const descriptor_text(declared_type.descriptor->name);
    auto const& owner_name = method_owner->type_info.descriptor->name;
    auto const& member = member_name->name;
    if (owner_is_interface) {
        auto const index = assembler->interface_method_constant_index(location, owner_name, member, descriptor_text);
        if (index == 0) {
            return false;
        }
        auto const argument_words = parse_method_signature(1, descriptor_text.c_str(), nullptr, nullptr, nullptr);
        char result_type;
        auto const result_words = parse_method_return_type(descriptor_text.c_str(), &result_type, nullptr, nullptr);
        assembler->add_method_command(IntermediateOpCode::invoke_interface, index, argument_words, result_words, location, member.c_str());
        return true;
    }
    if (type_access) {
        auto const index = assembler->static_method_constant_index(location, owner_name, member, descriptor_text);
        if (index == 0) {
            return false;
        }
        auto const argument_words = parse_method_signature(0, descriptor_text.c_str(), nullptr, nullptr, nullptr);
        char result_type;
        auto const result_words = parse_method_return_type(descriptor_text.c_str(), &result_type, nullptr, nullptr);
        assembler->add_static_method_command(index, argument_words, result_words, location, assembler->debug ? member.c_str() : nullptr);
        return true;
    }
    auto const argument_words = parse_method_signature(1, descriptor_text.c_str(), nullptr, nullptr, nullptr);
    char result_type;
    auto const result_words = parse_method_return_type(descriptor_text.c_str(), &result_type, nullptr, nullptr);
    if (special_call) {
        auto const index = assembler->special_method_constant_index(location, owner_name, member, descriptor_text);
        if (index == 0) {
            return false;
        }
        assembler->add_method_command(IntermediateOpCode::invoke_special, index, argument_words, result_words, location, member.c_str());
        return true;
    }
    auto const index = assembler->virtual_method_constant_index(location, owner_name, member, descriptor_text);
    if (index == 0) {
        return false;
    }
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, index, argument_words, result_words, location, member.c_str());
    return true;
}

bool DotExpressionView::check_lvalue(Compiler* compiler) {
    if (is_variable) {
        return true;
    }
    if (!check_object_type(compiler)) {
        return is_variable;
    }
    if (is_array_length()) {
        compiler->add_error(CompilerMessageCode::final_variable_assignment, member_name->name.c_str(), location);
        return is_variable;
    }
    if (object_type.type == TypeInfoType::package_name) {
        std::string text = quoted_type_name(object_type);
        compiler->add_error(CompilerMessageCode::cannot_be_dereferenced, text.c_str(), location);
        return is_variable;
    }
    member_owner = nullptr;
    auto* const field = class_declaration->find_field(true, compiler, compiler->class_definition, member_name.get(), &member_owner, &location);
    if (field == nullptr) {
        return is_variable;
    }
    value_type.assign(field->type_info);
    if (value_type.type == TypeInfoType::none) {
        compiler->add_internal_error("empty type in DotExpression::checkLValue", location);
        return is_variable;
    }
    auto const modifiers = static_cast<std::uint32_t>(field->modifiers);
    if ((modifiers & final_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::final_variable_assignment, member_name->name.c_str(), location);
        return is_variable;
    }
    if ((modifiers & static_modifier) != 0) {
        is_variable = true;
        static_access = true;
        return is_variable;
    }
    if (!object_type.is_reference_type()) {
        compiler->add_error(CompilerMessageCode::non_static_variable_from_static_context, member_name->name.c_str(), location);
        static_access = false;
        return is_variable;
    }
    is_variable = true;
    static_access = false;
    return is_variable;
}

bool DotExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (!object_supports_member_access()) {
        compiler->add_internal_error("unsupported type in DotExpression::generatePushRValueCode", location);
        return false;
    }
    if (is_array_length()) {
        auto const pushed = object->generate_push_value_code(compiler, assembler);
        assembler->add_command(IntermediateOpCode::array_length, nullptr, location);
        return pushed;
    }
    if (checked && member != nullptr) {
        return member->generate_push_value_code(compiler, assembler);
    }
    auto const wide = value_type.is_wide_descriptor();
    auto const type = value_type.computational_type();
    auto const& location = this->location;
    if (static_access) {
        auto const index = assembler->static_field_constant_index(location, member_owner->class_name, member_name->name, value_type.descriptor->name);
        if (index == 0) {
            return false;
        }
        assembler->add_field_command(IntermediateOpCode::get_static, index, wide, type, location, nullptr);
        return true;
    }
    object->generate_push_value_code(compiler, assembler);
    auto const index = assembler->instance_field_constant_index(location, member_owner->class_name, member_name->name, value_type.descriptor->name);
    if (index == 0) {
        return false;
    }
    assembler->add_field_command(IntermediateOpCode::get_field, index, wide, type, location, nullptr);
    return true;
}

bool DotExpressionView::generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    auto const location = this->location;
    if (!object_supports_member_access()) {
        compiler->add_internal_error("unsupported type in DotExpression::generateStoreLValueCode", location);
        return false;
    }
    auto const wide = value_type.is_wide_descriptor();
    auto const type = value_type.computational_type();
    if (static_access) {
        if (keep_value) {
            assembler->add_command(wide ? IntermediateOpCode::duplicate_wide : IntermediateOpCode::duplicate, nullptr, location);
        }
        auto const index = assembler->static_field_constant_index(location, member_owner->class_name, member_name->name, value_type.descriptor->name);
        if (index == 0) {
            return false;
        }
        assembler->add_field_command(IntermediateOpCode::put_static, index, wide, type, location, nullptr);
        return true;
    }
    if (keep_value) {
        assembler->add_command(wide ? IntermediateOpCode::duplicate_wide_below_one : IntermediateOpCode::duplicate_below_one, nullptr, location);
    }
    auto const index = assembler->instance_field_constant_index(location, member_owner->class_name, member_name->name, value_type.descriptor->name);
    if (index == 0) {
        return false;
    }
    assembler->add_field_command(IntermediateOpCode::put_field, index, wide, type, location, nullptr);
    return true;
}

bool DotExpressionView::generate_pre_method_call_code(Compiler* compiler, Assembler* assembler) const {
    if (!loads_this) {
        return false;
    }
    if (!object_supports_member_access()) {
        compiler->add_internal_error("unsupported type in DotExpression::generatePreMethodCallCode", location);
        return false;
    }
    if (type_access) {
        return true;
    }
    return object->generate_push_value_code(compiler, assembler);
}
}

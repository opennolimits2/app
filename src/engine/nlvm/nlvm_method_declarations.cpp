#include "engine/allege.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/constructor_call_count.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/field_variable_declaration.hpp"
#include "engine/nlvm/formal_parameter_declaration.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/initializer_block.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {

constexpr std::int32_t static_modifier = 0x8;
constexpr std::int32_t final_modifier = 0x10;
constexpr std::int32_t native_modifier = 0x100;
constexpr std::int32_t abstract_modifier = 0x400;
constexpr std::int32_t public_modifier = 0x1;
constexpr std::int32_t private_modifier = 0x2;
constexpr std::int32_t protected_modifier = 0x4;

bool check_member(void* member, Compiler* compiler) {
    return static_cast<Declaration*>(member)->check(compiler);
}

bool generate_statement_code(ASTObject* statement, Compiler* compiler, Assembler* assembler, std::int32_t* first, std::int32_t* second) {
    return static_cast<Statement*>(statement)->generate_code(compiler, assembler, first, second);
}

bool is_empty_statement(ASTObject* statement) {
    return static_cast<Statement*>(statement)->is_empty();
}

bool completes_abruptly(ASTObject const* statement) {
    return static_cast<Statement const*>(statement)->completes_abruptly;
}

char const* symbol_text(Symbol const* symbol) {
    if (symbol == nullptr) {
        return nullptr;
    }
    return symbol->name.c_str();
}

FormalParameterDeclaration* as_formal_parameter(ASTObject* entry) {
    return static_cast<FormalParameterDeclaration*>(entry);
}

bool resolve_statement(ASTObject* statement, Compiler* compiler) {
    return static_cast<Statement*>(statement)->resolve(compiler);
}

bool resolve_body_calls(ASTObject* statement, Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    return static_cast<Statement*>(statement)->resolve_body_calls(compiler, is_constructor, depth, call_count);
}
}

bool FieldVariableDeclaration::check(Compiler* compiler) {
    auto& declaration = *this;
    auto const& location = declaration.location;
    declaration.check_passed = 0;
    auto const previous = declaration.modifiers;
    if (compiler->current_class->interface_flag) {
        declaration.modifiers = previous | 0x19;
        if ((previous & native_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::modifier_not_allowed, "native", location);
            return declaration.check_passed;
        }
        if ((previous & private_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::modifier_not_allowed, "private", location);
            return declaration.check_passed;
        }
        if ((previous & protected_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::modifier_not_allowed, "protected", location);
            return declaration.check_passed;
        }
    } else if ((previous & native_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::modifier_not_allowed, "native", location);
        return declaration.check_passed;
    }
    if (!type_expression->check_type(compiler)) {
        return declaration.check_passed;
    }
    auto* const type_info = &declaration.type_info;
    if (!compiler->resolve_declared_type(&location, &type_expression->value_type, dimension_count, type_info)) {
        return declaration.check_passed;
    }
    if (type_info->is_void_descriptor()) {
        auto const text = type_info->to_string(true);
        compiler->add_error(CompilerMessageCode::type_not_allowed, text.c_str(), location);
        return declaration.check_passed;
    }
    if (compiler->register_field_declaration(&location, this)) {
        declared_in_class = compiler->current_class;
        declaration.check_passed = 1;
    }
    return declaration.check_passed;
}

bool FieldVariableDeclaration::resolve(Compiler* compiler) {
    auto& declaration = *this;
    auto const& location = declaration.location;
    declaration.resolve_passed = 0;
    if (declaration.check_passed == 0) {
        return declaration.resolve_passed;
    }
    auto* const type_info = &declaration.type_info;
    if (!compiler->check_type_definition(location, *type_info)) {
        return declaration.resolve_passed;
    }
    if (!compiler->check_type_access(location, *type_info, compiler->class_definition)) {
        return declaration.resolve_passed;
    }
    declaration.resolve_passed = 1;
    compiler->enter_declaration(&declaration);
    auto** const initializer_slot = &initializer;
    auto* const initializer = *initializer_slot;
    if (initializer == nullptr) {
        if ((declaration.modifiers & final_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::variable_might_not_be_initialized, symbol_text(declaration.name.get()), location);
            declaration.resolve_passed = 0;
        }
    } else if (dimension_count >= 1) {
        declaration.resolve_passed = initializer->resolve_with_type(compiler, type_info) ? 1 : 0;
    } else if (!initializer->check_rvalue(compiler)) {
        declaration.resolve_passed = 0;
    } else if (!compiler->convert_for_assignment(&location, initializer_slot, type_info)) {
        declaration.resolve_passed = 0;
    }
    compiler->leave_declaration();
    return declaration.resolve_passed;
}

bool FieldVariableDeclaration::generate_push_value_code(Compiler*, Assembler* assembler, std::int32_t this_slot,
                                                        SourceLocation const* location) {
    auto const& declaration = *this;
    auto const& type_info = declaration.type_info;
    if ((declaration.modifiers & static_modifier) != 0) {
        ASSERT(declared_in_class != nullptr);
        auto const index = assembler->static_field_constant_index(declaration.location, declared_in_class->class_name,
                                                                  declaration.name->name, type_info.descriptor->name);
        if (index == 0) {
            return false;
        }
        assembler->add_field_command(IntermediateOpCode::get_static, index, type_info.is_wide_descriptor(),
                                     type_info.computational_type(), *location, nullptr);
        return true;
    }
    ASSERT(declared_in_class != nullptr);
    auto const index = assembler->instance_field_constant_index(declaration.location, declared_in_class->class_name,
                                                                declaration.name->name, type_info.descriptor->name);
    if (index == 0) {
        return false;
    }
    assembler->add_local_command(this_slot, IntermediateOpCode::load_reference, nullptr, *location);
    assembler->add_field_command(IntermediateOpCode::get_field, index, type_info.is_wide_descriptor(),
                                 type_info.computational_type(), *location, nullptr);
    return true;
}

bool FieldVariableDeclaration::generate_pre_store_code(Compiler*, Assembler* assembler, std::int32_t this_slot, bool keep_value,
                                                       SourceLocation const* location) {
    auto const& declaration = *this;
    auto const wide = declaration.type_info.is_wide_descriptor();
    if (keep_value) {
        assembler->append_command(wide ? IntermediateOpCode::duplicate_wide : IntermediateOpCode::duplicate, nullptr, *location);
    }
    if ((declaration.modifiers & static_modifier) != 0) {
        return true;
    }
    assembler->add_local_command(this_slot, IntermediateOpCode::load_reference, nullptr, *location);
    if (!keep_value) {
        return true;
    }
    if (wide) {
        assembler->append_command(IntermediateOpCode::duplicate_below_two, nullptr, *location);
        assembler->append_command(IntermediateOpCode::pop, nullptr, *location);
        return true;
    }
    assembler->append_command(IntermediateOpCode::swap, nullptr, *location);
    return true;
}

bool FieldVariableDeclaration::generate_store_code(Compiler*, Assembler* assembler, bool keep_value, SourceLocation const* location) {
    auto const& declaration = *this;
    auto const& type_info = declaration.type_info;
    if ((declaration.modifiers & static_modifier) != 0) {
        if (keep_value) {
            assembler->append_command(type_info.is_wide_descriptor() ? IntermediateOpCode::duplicate_wide : IntermediateOpCode::duplicate,
                                      nullptr, *location);
        }
        ASSERT(declared_in_class != nullptr);
        auto const index = assembler->static_field_constant_index(declaration.location, declared_in_class->class_name,
                                                                  declaration.name->name, type_info.descriptor->name);
        if (index == 0) {
            return false;
        }
        assembler->add_field_command(IntermediateOpCode::put_static, index, type_info.is_wide_descriptor(),
                                     type_info.computational_type(), *location, nullptr);
        return true;
    }
    if (keep_value) {
        assembler->append_command(type_info.is_wide_descriptor() ? IntermediateOpCode::duplicate_wide_below_one
                                                                 : IntermediateOpCode::duplicate_below_one,
                                  nullptr, *location);
    }
    ASSERT(declared_in_class != nullptr);
    auto const index = assembler->instance_field_constant_index(declaration.location, declared_in_class->class_name,
                                                                declaration.name->name, type_info.descriptor->name);
    if (index == 0) {
        return false;
    }
    assembler->add_field_command(IntermediateOpCode::put_field, index, type_info.is_wide_descriptor(),
                                 type_info.computational_type(), *location, nullptr);
    return true;
}

bool FieldVariableDeclaration::generate_code(Compiler* compiler, Assembler* assembler) {
    auto const& declaration = *this;
    auto const& type_info = declaration.type_info;
    if (declaration.resolve_passed == 0) {
        return false;
    }
    auto* const initializer = this->initializer;
    auto const is_static = (declaration.modifiers & static_modifier) != 0;
    if (initializer == nullptr) {
        return true;
    }
    if (!is_static) {
        if (initializer->checked) {
            ConstantValue constant;
            initializer->compute_constant_value(compiler, &constant);
            if (is_default_constant(type_info, constant)) {
                return true;
            }
        }
        assembler->add_local_command(0, IntermediateOpCode::load_reference, nullptr, declaration.location);
    }
    bool generated = false;
    if (dimension_count > 0) {
        generated = initializer->generate_push_converted_value_code(compiler, assembler);
    } else {
        generated = initializer->generate_push_value_code(compiler, assembler);
    }
    ASSERT(declared_in_class != nullptr);
    auto const index = is_static ? assembler->static_field_constant_index(declaration.location, declared_in_class->class_name,
                                                                          declaration.name->name, type_info.descriptor->name)
                                 : assembler->instance_field_constant_index(declaration.location, declared_in_class->class_name,
                                                                            declaration.name->name, type_info.descriptor->name);
    if (index == 0) {
        return false;
    }
    assembler->add_field_command(is_static ? IntermediateOpCode::put_static : IntermediateOpCode::put_field, index,
                                 type_info.is_wide_descriptor(), type_info.computational_type(),
                                 declaration.location, nullptr);
    return generated;
}

bool MethodDeclaration::check(Compiler* compiler) {
    auto& declaration = *this;
    auto const& location = declaration.location;
    declaration.check_passed = 1;
    auto const is_interface = compiler->current_class->interface_flag;
    bool consistent = true;
    auto const report_modifier = [&](char const* text) {
        compiler->add_error(CompilerMessageCode::modifier_not_allowed, text, location);
        consistent = false;
        declaration.check_passed = 0;
    };
    if (is_interface) {
        auto const previous = declaration.modifiers;
        declaration.modifiers = previous | 0x401;
        if ((previous & private_modifier) != 0) {
            report_modifier("private");
        }
        if ((declaration.modifiers & protected_modifier) != 0) {
            report_modifier("protected");
        }
        if ((declaration.modifiers & native_modifier) != 0) {
            report_modifier("native");
        }
        if ((declaration.modifiers & final_modifier) != 0) {
            report_modifier("final");
        }
        if ((declaration.modifiers & static_modifier) != 0) {
            report_modifier("static");
        }
    }
    auto* const class_name = compiler->current_class->name.get();
    if (is_constructor) {
        if ((declaration.modifiers & final_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::modifier_not_allowed, "final", location);
            declaration.check_passed = 0;
        }
        if (is_interface) {
            compiler->add_error(CompilerMessageCode::constructor_in_interface, nullptr, location);
            declaration.check_passed = 0;
        } else if ((declaration.modifiers & abstract_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::modifier_not_allowed, "abstract", location);
            declaration.check_passed = 0;
        } else if (body == nullptr) {
            compiler->add_error(CompilerMessageCode::missing_method_body, nullptr, location);
            declaration.check_passed = 0;
        }
        if (declaration.name->name == class_name->name) {
            auto* const initializer_name = compiler->intern_name("<init>");
            if (declaration.name.get() != initializer_name) {
                declaration.name = IntrusivePointer<Symbol>::retained(initializer_name);
            }
        } else {
            compiler->add_error(CompilerMessageCode::constructor_with_wrong_name, symbol_text(declaration.name.get()), location);
            declaration.check_passed = 0;
        }
        if (return_type_expression != nullptr || return_dimension_count != 0) {
            compiler->add_internal_error("ctor with return type", location);
            declaration.check_passed = 0;
            return false;
        }
        return_type_info.set_descriptor(compiler->void_type_name);
        if (declaration.check_passed == 0) {
            return false;
        }
    } else {
        if (declaration.name->name == class_name->name) {
            compiler->add_error(CompilerMessageCode::method_has_constructor_name, symbol_text(declaration.name.get()), location);
            consistent = false;
            declaration.check_passed = 0;
        }
        auto const modifiers = declaration.modifiers;
        if ((modifiers & abstract_modifier) != 0) {
            if (body != nullptr) {
                compiler->add_error(CompilerMessageCode::abstract_method_has_body, nullptr, location);
                consistent = false;
                declaration.check_passed = 0;
            }
        } else if ((modifiers & native_modifier) != 0) {
            if (body != nullptr) {
                compiler->add_error(CompilerMessageCode::native_method_body, symbol_text(declaration.name.get()), location);
                consistent = false;
                declaration.check_passed = 0;
            }
        } else if (body == nullptr) {
            compiler->add_error(CompilerMessageCode::missing_method_body, nullptr, location);
            consistent = false;
            declaration.check_passed = 0;
        }
        if ((declaration.modifiers & (abstract_modifier | native_modifier)) == (abstract_modifier | native_modifier)) {
            compiler->add_error(CompilerMessageCode::invalid_modifier_combination, "abstract and native", location);
            consistent = false;
            declaration.check_passed = 0;
        }
        if ((declaration.modifiers & (abstract_modifier | private_modifier)) == (abstract_modifier | private_modifier)) {
            compiler->add_error(CompilerMessageCode::invalid_modifier_combination, "abstract and private", location);
            declaration.check_passed = 0;
            if (return_type_expression == nullptr) {
                compiler->add_internal_error("method without return type", location);
                declaration.check_passed = 0;
            }
            return false;
        }
        if (return_type_expression == nullptr) {
            compiler->add_internal_error("method without return type", location);
            declaration.check_passed = 0;
            return false;
        }
        if (!consistent) {
            return false;
        }
        declaration.check_passed = 0;
        if (return_type_expression->check_type(compiler)) {
            declaration.check_passed = compiler->resolve_declared_type(&location, &return_type_expression->value_type,
                                                                       return_dimension_count, &return_type_info)
                                           ? 1
                                           : 0;
            if (declaration.check_passed == 0) {
                return false;
            }
        } else if (declaration.check_passed == 0) {
            return false;
        }
    }
    if (parameters != nullptr) {
        for (auto* const entry : parameters->parameters) {
            if (!check_member(entry, compiler)) {
                declaration.check_passed = 0;
            }
        }
    }
    for (auto const& flagged_name : extras.list) {
        auto found = false;
        if (parameters != nullptr) {
            for (auto* const entry : parameters->parameters) {
                Declaration& parameter_declaration = *as_formal_parameter(entry);
                if (parameter_declaration.name == nullptr) {
                    continue;
                }
                if (parameter_declaration.name->name == flagged_name) {
                    as_formal_parameter(entry)->local_state = true;
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            compiler->add_warning(CompilerMessageCode::unknown_doc_comment_parameter, flagged_name.c_str(), location);
        }
    }
    if (declaration.check_passed == 0) {
        return false;
    }
    declaration.check_passed = 0;
    std::string descriptor_text = "(";
    if (parameters != nullptr) {
        for (auto* const entry : parameters->parameters) {
            descriptor_text.append(as_formal_parameter(entry)->type_info.descriptor->name);
        }
    }
    descriptor_text.push_back(')');
    descriptor_text.append(return_type_info.descriptor->name);
    method_descriptor = compiler->intern_string(descriptor_text);
    if (compiler->register_method_declaration(&location, this)) {
        declaration.check_passed = 1;
    }
    return declaration.check_passed != 0;
}

bool MethodDeclaration::resolve(Compiler* compiler) {
    auto& declaration = *this;
    auto const& location = declaration.location;
    declaration.resolve_passed = 0;
    if (declaration.check_passed == 0) {
        return declaration.resolve_passed;
    }
    if (!compiler->check_type_access(location, return_type_info, compiler->class_definition)) {
        return declaration.resolve_passed;
    }
    declaration.resolve_passed = 1;
    auto const report_override = [&](CompilerMessageCode code) {
        compiler->add_error(code, symbol_text(declaration.name.get()), location);
        declaration.resolve_passed = 0;
    };
    if (!is_constructor) {
        auto* const current_class = compiler->class_definition;
        std::vector<ClassDeclaration*> parents;
        parents.reserve(current_class->interfaces.size() + (current_class->super_class != nullptr ? 1 : 0));
        if (current_class->super_class != nullptr) {
            parents.push_back(current_class->super_class);
        }
        for (auto* const interface_declaration : current_class->interfaces) {
            parents.push_back(interface_declaration);
        }
        for (auto* const parent : parents) {
            ClassDeclaration const* declaring_class = nullptr;
            auto const parameters_end = method_descriptor->name.find(')');
            ASSERT(parameters_end != std::string::npos);
            std::string const parameters_signature(method_descriptor->name, 0, parameters_end + 1);
            auto* const found = parent->find_method_by_signature(compiler, declaration.name.get(), compiler->intern_string(parameters_signature), true,
                                            &declaring_class, false);
            if (found == nullptr) {
                continue;
            }
            auto const& found_declaration = *found;
            if (!same_name(method_descriptor, found->method_descriptor)) {
                report_override(CompilerMessageCode::override_incompatible_return_type);
                continue;
            }
            auto const found_modifiers = found_declaration.modifiers;
            auto const modifiers = declaration.modifiers;
            if ((found_modifiers & final_modifier) != 0) {
                report_override(CompilerMessageCode::override_final_method);
                continue;
            }
            auto const protected_over_public = (modifiers & protected_modifier) != 0 && (found_modifiers & public_modifier) != 0;
            bool weaker_access;
            if ((modifiers & private_modifier) != 0) {
                weaker_access = (found_modifiers & private_modifier) == 0 || protected_over_public;
            } else if ((modifiers & (public_modifier | protected_modifier)) != 0) {
                weaker_access = protected_over_public;
            } else {
                weaker_access = (found_modifiers & protected_modifier) != 0 || protected_over_public;
            }
            if (weaker_access) {
                report_override(CompilerMessageCode::override_weaker_access);
                continue;
            }
            if ((modifiers & static_modifier) != 0) {
                if ((found_modifiers & static_modifier) == 0) {
                    report_override(CompilerMessageCode::override_non_static_with_static);
                }
            } else if ((found_modifiers & static_modifier) != 0) {
                report_override(CompilerMessageCode::override_static_with_non_static);
            }
        }
    }
    if ((declaration.modifiers & native_modifier) != 0 && is_constructor) {
        compiler->add_error(CompilerMessageCode::native_constructor, symbol_text(compiler->class_definition->name.get()),
                            location);
        declaration.resolve_passed = 0;
        return declaration.resolve_passed;
    }
    if (declaration.resolve_passed == 0) {
        return declaration.resolve_passed;
    }
    compiler->enter_method_scope();
    compiler->declare_method_parameters(this);
    if (parameters != nullptr) {
        for (auto* const entry : parameters->parameters) {
            if (resolve_declaration(entry, compiler)) {
                declaration.resolve_passed = declaration.resolve_passed != 0 ? 1 : 0;
            } else {
                declaration.resolve_passed = 0;
            }
        }
    }
    if (is_constructor) {
        auto* const current_class = compiler->class_definition;
        auto const member_count = static_cast<std::int32_t>(current_class->members.size());
        for (std::int32_t index = 0; index < member_count; ++index) {
            auto* const initializer = dynamic_cast<InitializerBlock*>(current_class->members[static_cast<std::size_t>(index)]);
            if (initializer == nullptr) {
                continue;
            }
            if ((initializer->modifiers & static_modifier) != 0) {
                continue;
            }
            compiler->add_error(CompilerMessageCode::feature_not_implemented, "non-static initializer block", initializer->location);
            declaration.resolve_passed = 0;
        }
    }
    if (body == nullptr) {
        compiler->leave_method_locals();
        compiler->leave_method_scope();
        return declaration.resolve_passed;
    }
    if (resolve_statement(body, compiler)) {
        declaration.resolve_passed = declaration.resolve_passed != 0 ? 1 : 0;
    } else {
        declaration.resolve_passed = 0;
    }
    if (!return_type_info.is_void_descriptor() && !completes_abruptly(body)) {
        compiler->add_error(CompilerMessageCode::missing_return, symbol_text(declaration.name.get()), location);
        declaration.resolve_passed = 0;
    }
    ConstructorCallCount call_count{};
    if (!resolve_body_calls(body, compiler, is_constructor, 0, &call_count)) {
        declaration.resolve_passed = 0;
    } else if (declaration.resolve_passed != 0) {
        ASSERT(call_count.this_calls < 2);
        ASSERT(call_count.super_calls < 2);
        ASSERT(call_count.super_calls + call_count.this_calls < 2);
    }
    if (is_constructor && call_count.this_calls <= 0 && call_count.super_calls <= 0) {
        auto* const current_class = compiler->class_definition;
        if (current_class->super_type.type != TypeInfoType::none) {
            ClassDeclaration* super_class = nullptr;
            if (!compiler->check_get_class_declaration(location, current_class->super_type, &super_class)) {
                declaration.resolve_passed = 0;
            } else {
                ClassDeclaration const* declaring_class = nullptr;
                auto* const initializer_name = compiler->intern_name("<init>");
                auto* const super_constructor =
                    super_class->find_method(compiler, current_class, initializer_name, nullptr, &declaring_class, nullptr, &location, true);
                if (super_constructor != nullptr && declaring_class == super_class) {
                    super_class_binary_name = declaring_class->class_name;
                    implicit_super_call = true;
                } else {
                    compiler->add_error_for_name(CompilerMessageCode::no_default_constructor, super_class->name.get(), location);
                    declaration.resolve_passed = 0;
                }
            }
        }
    }
    compiler->leave_method_locals();
    compiler->leave_method_scope();
    return declaration.resolve_passed;
}

bool MethodDeclaration::generate_code(Compiler* compiler, Assembler* assembler) {
    auto& declaration = *this;
    auto const& location = declaration.location;
    if (declaration.resolve_passed == 0) {
        return false;
    }
    std::vector<std::string> parameter_names;
    if (parameters != nullptr) {
        for (auto* const entry : parameters->parameters) {
            parameter_names.push_back(as_formal_parameter(entry)->name->name);
        }
    }
    auto const modifiers = declaration.modifiers;
    if ((modifiers & native_modifier) != 0) {
        return assembler->add_native_method(declaration.name->name, method_descriptor->name, modifiers, &parameter_names, &extras);
    }
    if ((modifiers & abstract_modifier) != 0) {
        return assembler->add_abstract_method(declaration.name->name, method_descriptor->name, modifiers, &parameter_names, &extras);
    }
    auto const returns_void = return_type_info.is_void_descriptor();
    std::string comment_text;
    std::int32_t first_count = 0;
    std::int32_t second_count = 0;
    assembler->begin_method(declaration.name->name, method_descriptor->name, modifiers, &parameter_names, &extras);
    bool succeeded = true;
    bool constructor_failed = false;
    if (is_constructor) {
        ASSERT(max_local_words != 0);
        if (implicit_super_call) {
            std::string const initializer_name("<init>");
            std::string const initializer_descriptor("()V");
            auto const index =
                assembler->special_method_constant_index(location, super_class_binary_name, initializer_name, initializer_descriptor);
            if (index == 0) {
                constructor_failed = true;
            } else {
                assembler->add_local_command(0, IntermediateOpCode::load_reference, nullptr, location);
                assembler->add_method_command(IntermediateOpCode::invoke_special, index, 1, 0, location, nullptr);
            }
        }
        if (!constructor_failed) {
            auto* const class_declaration = compiler->class_definition;
            auto const member_count = static_cast<std::int32_t>(class_declaration->members.size());
            bool all_generated = true;
            for (std::int32_t index = 0; index < member_count; ++index) {
                auto* const member = class_declaration->members[static_cast<std::size_t>(index)];
                all_generated = member->generate_member_initializer(compiler, assembler) && all_generated;
            }
            constructor_failed = !all_generated;
        }
    }
    if (constructor_failed) {
        succeeded = false;
        if (returns_void) {
            assembler->append_command(IntermediateOpCode::return_void, nullptr, location);
        }
    } else {
        assembler->add_comment_text(&comment_text);
        if (body == nullptr) {
            succeeded = true;
            if (returns_void) {
                assembler->append_command(IntermediateOpCode::return_void, nullptr, location);
            }
        } else {
            succeeded = generate_statement_code(body, compiler, assembler, &first_count, &second_count);
            if (!completes_abruptly(body)) {
                ASSERT(returns_void);
                assembler->append_command(IntermediateOpCode::return_void, nullptr, location);
            }
        }
    }
    if (assembler->debug) {
        assembler->append_command(IntermediateOpCode::comment, "\n", SourceLocation{});
    }
    return assembler->emit_method_code(succeeded);
}

bool ClassDeclaration::generate_code(Compiler* compiler, Assembler* assembler) {
    if (resolve_passed == 0) {
        return false;
    }
    bool success = assembler->begin_class();
    bool needs_static_initializer = false;
    for (auto* const field : field_list) {
        auto const& field_declaration = *field;
        auto const modifiers = field_declaration.modifiers;
        if ((modifiers & static_modifier) != 0) {
            needs_static_initializer = (field->initializer != nullptr) || needs_static_initializer;
        }
        auto const added = assembler->add_field(field_declaration.name->name, field_declaration.type_info.descriptor->name, modifiers,
                                                &field->extras);
        success = added && success;
    }
    for (auto* const member : members) {
        auto* const initializer = dynamic_cast<InitializerBlock*>(member);
        if (initializer == nullptr) {
            continue;
        }
        auto const modifiers = initializer->modifiers;
        if ((modifiers & static_modifier) == 0) {
            continue;
        }
        auto* const body = initializer->body;
        if (body == nullptr) {
            continue;
        }
        needs_static_initializer = !is_empty_statement(body) || needs_static_initializer;
    }
    if (needs_static_initializer) {
        std::string const clinit_name("<clinit>");
        std::string const clinit_descriptor("()V");
        bool begun;
        {
            std::vector<std::string> const no_parameters;
            MethodExtras const no_extras{};
            begun = assembler->begin_method(clinit_name, clinit_descriptor, 0x9, &no_parameters, &no_extras);
        }
        bool generated = begun && success;
        std::vector<Declaration*> constant_fields;
        for (auto* const field : field_list) {
            auto const& field_declaration = *field;
            if ((field_declaration.modifiers & (static_modifier | final_modifier)) != (static_modifier | final_modifier)) {
                continue;
            }
            auto* const initializer = field->initializer;
            if (initializer == nullptr) {
                continue;
            }
            if (!initializer->checked) {
                continue;
            }
            constant_fields.push_back(field);
            generated = field->generate_code(compiler, assembler) && generated;
        }
        for (auto* const member : members) {
            if ((member->modifiers & static_modifier) == 0) {
                continue;
            }
            if (std::find(constant_fields.begin(), constant_fields.end(), member) != constant_fields.end()) {
                continue;
            }
            if (member == nullptr) {
                continue;
            }
            auto* const field = dynamic_cast<FieldVariableDeclaration*>(member);
            if (field != nullptr) {
                if (field->initializer == nullptr) {
                    continue;
                }
                generated = field->generate_code(compiler, assembler) && generated;
                continue;
            }
            auto* const block = dynamic_cast<InitializerBlock*>(member);
            if (block == nullptr) {
                continue;
            }
            if (block->resolve_passed == 0) {
                generated = false;
                continue;
            }
            if (block->body == nullptr) {
                continue;
            }
            std::int32_t first = 0;
            std::int32_t second = 0;
            generated = generate_statement_code(block->body, compiler, assembler, &first, &second) && generated;
        }
        assembler->append_command(IntermediateOpCode::return_void, nullptr, SourceLocation{});
        if (assembler->debug) {
            assembler->append_command(IntermediateOpCode::comment, "\n", SourceLocation{});
        }
        success = assembler->emit_method_code(generated);
    }
    for (auto* const method : method_list) {
        success = method->generate_code(compiler, assembler) && success;
    }
    assembler->end_class();
    if (!success) {
        return false;
    }
    return assembler->messages.empty();
}

bool Declaration::generate_member_initializer(Compiler* compiler, Assembler* assembler) {
    if (dynamic_cast<VariableDeclaration*>(this) != nullptr) {
        auto* const field = dynamic_cast<FieldVariableDeclaration*>(this);
        if (field == nullptr) {
            return true;
        }
        if ((field->modifiers & static_modifier) != 0) {
            return true;
        }
        return field->generate_code(compiler, assembler);
    }
    auto* const initializer_block = dynamic_cast<InitializerBlock*>(this);
    if (initializer_block == nullptr) {
        return true;
    }
    if ((initializer_block->modifiers & static_modifier) != 0) {
        return true;
    }
    if (initializer_block->resolve_passed == 0) {
        return false;
    }
    if (initializer_block->body == nullptr) {
        return true;
    }
    std::int32_t first = 0;
    std::int32_t second = 0;
    return generate_statement_code(initializer_block->body, compiler, assembler, &first, &second);
}

InitializerBlock::InitializerBlock(SourceLocation const& location, bool static_flag, ASTObject* body_value,
                                   MethodExtras const* method_extras)
    : CodeBlockDeclaration(location, static_flag ? static_modifier : 0, nullptr), body(body_value), extras(*method_extras) {
}

}

#include "engine/nlvm/class_declaration.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/initializer_block.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_import_statement.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement_list.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/symbol_list.hpp"
#include "engine/nlvm/vm_exception.hpp"
#include "engine/nlvm/class_name.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {
void ClassDeclaration::add_referenced_class(ClassDeclaration* declaration) {
    if (declaration == nullptr || declaration == this) {
        return;
    }
    if (std::find(referenced_classes.begin(), referenced_classes.end(), declaration) != referenced_classes.end()) {
        return;
    }
    referenced_classes.emplace_back(declaration);
}

void ClassDeclaration::report_unimplemented_method(Compiler* compiler, CompilerMessageCode code, MethodDeclaration const* method) const {
    SourceLocation const no_location{};
    auto const modifiers = static_cast<std::uint32_t>(method->modifiers);
    std::string const method_name = method->name->name;
    std::string const descriptor = method->method_descriptor->name;
    auto const text = method_description(class_name.c_str(), method_name.c_str(), descriptor.c_str(), modifiers);
    compiler->add_error(code, text.c_str(), no_location);
}

namespace {
constexpr std::int32_t public_modifier = 1;

constexpr std::int32_t final_modifier = 0x10;

constexpr std::int32_t private_modifier = 2;

constexpr std::int32_t protected_modifier = 4;

constexpr std::int32_t static_method_modifier = 8;

constexpr std::int32_t ABSTRACT_FINAL_MODIFIERS = 0x410;

char const* name_text(Symbol const* name) {
    if (name == nullptr) {
        return nullptr;
    }
    return name->name.c_str();
}
}

bool ClassDeclaration::derives_from(ClassDeclaration const* base, std::int32_t* distance) const {
    ASSERT(check_class_hierarchy_ok);
    ASSERT(base->check_class_hierarchy_ok);
    std::int32_t steps = 0;
    std::int32_t depth = 1;
    auto const* current = this;
    while (current != base) {
        std::int32_t found_depth = -1;
        if (base->interface_flag && !interface_flag) {
            for (auto* const interface_declaration : current->interfaces) {
                auto const* candidate = interface_declaration;
                auto candidate_depth = depth;
                for (;;) {
                    if (candidate == base) {
                        if (candidate_depth < found_depth || found_depth == -1) {
                            found_depth = candidate_depth;
                        }
                        break;
                    }
                    candidate = candidate->super_class;
                    if (candidate == nullptr) {
                        break;
                    }
                    ++candidate_depth;
                    if (!candidate->interface_flag) {
                        break;
                    }
                }
            }
        }
        if (found_depth != -1) {
            if (distance != nullptr) {
                *distance = found_depth;
            }
            return true;
        }
        current = current->super_class;
        ++steps;
        ++depth;
        if (current == nullptr) {
            if (distance != nullptr) {
                *distance = -1;
            }
            return false;
        }
    }
    if (distance != nullptr) {
        *distance = steps;
    }
    return true;
}

VariableDeclaration* ClassDeclaration::find_field(bool include_inherited, Compiler* compiler, ClassDeclaration const* scope, Symbol* name,
                                                  ClassDeclaration const** declared_in, SourceLocation const* location) const {
    *declared_in = nullptr;
    auto* const entry = fields.find(name);
    if (entry == nullptr) {
        if (super_class != nullptr) {
            auto* const inherited = super_class->find_field(include_inherited, compiler, scope, name, declared_in, location);
            if (inherited != nullptr) {
                ASSERT(*declared_in != nullptr);
                return inherited;
            }
        }
        if (!include_inherited) {
            return nullptr;
        }
        compiler->add_error(CompilerMessageCode::unknown_symbol, name->name.c_str(), *location);
        return nullptr;
    }
    auto* const field = *entry;
    *declared_in = this;
    if (field == nullptr) {
        return field;
    }
    auto const modifiers = field->modifiers;
    if (scope != this && (modifiers & private_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::private_field_access, name_text(name), *location);
        return nullptr;
    }
    auto const check_package = [&] {
        if (same_name(scope->package_name.get(), package_name.get())) {
            return field;
        }
        compiler->add_error(CompilerMessageCode::non_public_field_access, name_text(name), *location);
        return static_cast<VariableDeclaration*>(nullptr);
    };
    if ((modifiers & protected_modifier) == 0) {
        if ((modifiers & public_modifier) != 0) {
            return field;
        }
        return check_package();
    }
    if (!scope->derives_from(this, nullptr)) {
        compiler->add_error(CompilerMessageCode::protected_field_access, name_text(name), *location);
        return nullptr;
    }
    if ((modifiers & (public_modifier | protected_modifier)) != 0) {
        return field;
    }
    return check_package();
}

MethodDeclaration* ClassDeclaration::find_method(Compiler* compiler, ClassDeclaration const* scope, Symbol* name, ExpressionListView const* arguments,
                                                 ClassDeclaration const** declared_in, ConstructorCall* constructor_call, SourceLocation const* location,
                                                 bool report_missing) const {
    std::vector<std::int32_t> cost_matrix;
    std::vector<MethodDeclaration*> candidates;
    if (constructor_call != nullptr) {
        *constructor_call = ConstructorCall::none;
    }
    auto* resolved_name = name;
    bool constructor_mode = false;
    bool plain_mode = false;
    auto const report_no_method = [&](Symbol* reported_name) {
        auto const text = call_signature_text(nullptr, reported_name, arguments);
        compiler->add_error(CompilerMessageCode::unknown_method, text.c_str(), *location);
    };
    if (name->name == "<init>") {
        *declared_in = nullptr;
        constructor_mode = true;
    } else if (same_name(name, compiler->this_name)) {
        resolved_name = compiler->intern_name("<init>");
        if (constructor_call != nullptr) {
            *constructor_call = ConstructorCall::this_call;
        }
        *declared_in = nullptr;
        constructor_mode = true;
    } else if (same_name(name, compiler->super_name)) {
        auto* const initializer_name = compiler->intern_name("<init>");
        if (constructor_call != nullptr) {
            *constructor_call = ConstructorCall::super_call;
        }
        *declared_in = nullptr;
        if (super_class == nullptr) {
            if (report_missing) {
                report_no_method(initializer_name);
            }
            return nullptr;
        }
        auto* const inherited =
            super_class->find_method(compiler, scope, initializer_name, arguments, declared_in, nullptr, location, false);
        if (inherited != nullptr) {
            return inherited;
        }
        if (report_missing) {
            report_no_method(initializer_name);
        }
        return nullptr;
    } else {
        *declared_in = nullptr;
        plain_mode = true;
    }
    std::size_t argument_total = 0;
    if (arguments != nullptr) {
        argument_total = arguments->elements.size();
    }
    auto const argument_count = static_cast<std::int32_t>(argument_total);
    auto const column_count = static_cast<std::int64_t>(argument_count);
    for (auto const& entry : methods.map) {
        auto* const method = entry.second;
        auto const* const parameters = method->parameters;
        std::size_t parameter_total = 0;
        if (parameters != nullptr) {
            parameter_total = parameters->parameters.size();
        }
        if (static_cast<std::int32_t>(parameter_total) != argument_count) {
            continue;
        }
        if (!same_name(method->name.get(), resolved_name)) {
            continue;
        }
        auto const matrix_size = cost_matrix.size();
        bool costs_valid = true;
        for (std::int32_t index = 0; index < argument_count; ++index) {
            auto const* const argument_type = &arguments->elements[static_cast<std::size_t>(index)]->value_type;
            auto const* const parameter_type = &static_cast<FormalParameterDeclaration const*>(parameters->parameters[static_cast<std::size_t>(index)])
                                                    ->type_info;
            auto const cost = compiler->compute_auto_cast_conversion_cost(argument_type, parameter_type);
            cost_matrix.push_back(cost);
            if (cost == -1) {
                costs_valid = false;
                break;
            }
        }
        bool accessible = false;
        if (costs_valid) {
            auto const modifiers = method->modifiers;
            if ((modifiers & private_modifier) != 0) {
                accessible = scope == this;
            } else if ((modifiers & protected_modifier) != 0) {
                accessible = scope->derives_from(this, nullptr);
            } else if ((modifiers & public_modifier) != 0) {
                accessible = true;
            } else {
                accessible = same_name(scope->package_name.get(), package_name.get());
            }
        }
        if (accessible) {
            candidates.push_back(method);
        } else {
            cost_matrix.resize(matrix_size);
        }
    }
    if (candidates.empty()) {
        if (constructor_mode) {
            auto const text = call_signature_text(nullptr, this->name.get(), arguments);
            compiler->add_error(CompilerMessageCode::unknown_constructor, text.c_str(), *location);
            return nullptr;
        }
        if (plain_mode) {
            if (super_class != nullptr) {
                auto* const inherited =
                    super_class->find_method(compiler, scope, resolved_name, arguments, declared_in, nullptr, location, false);
                if (inherited != nullptr) {
                    return inherited;
                }
            }
            for (auto* const interface_declaration : interfaces) {
                auto* const inherited = interface_declaration->find_method(compiler, scope, resolved_name, arguments, declared_in, nullptr, location, false);
                if (inherited != nullptr) {
                    return inherited;
                }
            }
        }
        if (report_missing) {
            report_no_method(resolved_name);
        }
        return nullptr;
    }
    auto const candidate_total = candidates.size();
    ASSERT(candidate_total * static_cast<std::size_t>(column_count) == cost_matrix.size());
    auto const row_count = candidate_total > 1 ? candidate_total : 1;
    std::size_t best_count = 0;
    auto best_index = static_cast<std::size_t>(-1);
    if (argument_count <= 0) {
        for (std::size_t row = 0; row != row_count; ++row) {
            if (best_index == static_cast<std::size_t>(-1)) {
                best_index = row;
            }
        }
        best_count = row_count;
    } else {
        for (std::size_t row = 0; row != row_count; ++row) {
            bool dominated = false;
            for (std::int64_t column = 0; column < column_count && !dominated; ++column) {
                auto const own_cost = cost_matrix[static_cast<std::size_t>(static_cast<std::int64_t>(row) * column_count + column)];
                for (std::size_t other = 0; other != row_count; ++other) {
                    auto const other_cost = cost_matrix[static_cast<std::size_t>(static_cast<std::int64_t>(other) * column_count + column)];
                    if (other_cost < own_cost) {
                        dominated = true;
                        break;
                    }
                }
            }
            if (!dominated) {
                best_count += 1;
                if (best_index == static_cast<std::size_t>(-1)) {
                    best_index = row;
                }
            }
        }
    }
    if (best_count != 1) {
        if (constructor_mode) {
            auto const text = call_signature_text(nullptr, this->name.get(), arguments);
            compiler->add_error(CompilerMessageCode::ambiguous_constructor_call, text.c_str(), *location);
        } else {
            auto const text = call_signature_text(nullptr, resolved_name, arguments);
            compiler->add_error(CompilerMessageCode::ambiguous_method_call, text.c_str(), *location);
        }
        return nullptr;
    }
    ASSERT(best_index != static_cast<std::size_t>(-1));
    auto* const chosen = candidates[best_index];
    std::string description;
    if (constructor_mode) {
        description = method_signature_text(nullptr, this->name.get(), chosen->parameters);
    } else {
        description = method_signature_text(&chosen->return_type_info, resolved_name, chosen->parameters);
    }
    auto const chosen_modifiers = chosen->modifiers;
    auto const recurse_into_super = [&] {
        return super_class->find_method(compiler, scope, resolved_name, arguments, declared_in, nullptr, location, report_missing);
    };
    if ((chosen_modifiers & protected_modifier) != 0) {
        if (!scope->derives_from(this, nullptr)) {
            compiler->add_error(constructor_mode ? CompilerMessageCode::protected_constructor_access : CompilerMessageCode::protected_method_access, description.c_str(), *location);
            return nullptr;
        }
    } else if ((chosen_modifiers & private_modifier) != 0) {
        if (scope != this) {
            if (constructor_mode) {
                compiler->add_error(CompilerMessageCode::private_constructor_access, description.c_str(), *location);
                return nullptr;
            }
            if (plain_mode && super_class != nullptr) {
                return recurse_into_super();
            }
            compiler->add_error(CompilerMessageCode::private_method_access, description.c_str(), *location);
            return nullptr;
        }
    } else if ((chosen_modifiers & public_modifier) == 0) {
        if (!same_name(scope->package_name.get(), package_name.get())) {
            if (constructor_mode) {
                compiler->add_error(CompilerMessageCode::non_public_constructor_access, description.c_str(), *location);
                return nullptr;
            }
            if (plain_mode && super_class != nullptr) {
                return recurse_into_super();
            }
            compiler->add_error(CompilerMessageCode::non_public_method_access, description.c_str(), *location);
            return nullptr;
        }
    }
    auto const* const chosen_parameters = chosen->parameters;
    if (chosen_parameters == nullptr) {
        ASSERT(argument_count == 0);
    } else {
        for (std::int32_t index = 0; index < argument_count; ++index) {
            auto* argument = arguments->elements[static_cast<std::size_t>(index)];
            auto const* const parameter = static_cast<FormalParameterDeclaration const*>(chosen_parameters->parameters[static_cast<std::size_t>(index)]);
            if (parameter->local_state) {
                argument->argument_flag = true;
            }
            auto const& parameter_type = parameter->type_info;
            if (compiler->convert_for_assignment(location, &argument, &parameter_type)) {
                const_cast<ExpressionListView*>(arguments)->elements[static_cast<std::size_t>(index)] = argument;
            } else {
                compiler->add_internal_error("cast was not possible", *location);
            }
        }
    }
    *declared_in = this;
    return chosen;
}

MethodDeclaration* ClassDeclaration::find_method_by_signature(Compiler* compiler, Symbol* name, Symbol* signature, bool ignore_return_type,
                                                              ClassDeclaration const** declared_in, std::int32_t flag) const {
    auto const is_constructor_name = name->name == "<init>";
    *declared_in = nullptr;
    MethodDeclaration* found = nullptr;
    for (auto const& entry : methods.map) {
        auto* const method = entry.second;
        if (!same_name(method->name.get(), name)) {
            continue;
        }
        if (!ignore_return_type) {
            if (same_name(method->method_descriptor, signature)) {
                *declared_in = this;
                return method;
            }
            continue;
        }
        auto const& descriptor = method->method_descriptor->name;
        auto const parameters_end = descriptor.find(')');
        ASSERT(parameters_end != std::string::npos);
        std::string const parameters(descriptor, 0, parameters_end + 1);
        if (same_name(compiler->intern_string(parameters), signature)) {
            *declared_in = this;
            found = method;
            break;
        }
    }
    if (found != nullptr || is_constructor_name) {
        return found;
    }
    if (super_class != nullptr) {
        found = super_class->find_method_by_signature(compiler, name, signature, ignore_return_type, declared_in, flag);
        if (found != nullptr) {
            return found;
        }
    }
    for (auto* const interface_declaration : interfaces) {
        found = interface_declaration->find_method_by_signature(compiler, name, signature, ignore_return_type, declared_in, flag);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

ClassDeclaration::ClassDeclaration(SourceLocation const& location, FilePath const* source_path, ClassSourcePath const* base_path, Symbol* resource,
                                   std::string const* package_name_text, ImportStmt* import_list, std::int32_t class_modifiers,
                                   bool interface_value, Symbol* declared_name, Symbol* super_name, SymbolList* implemented,
                                   MethodExtras const* method_extras)
    : Declaration(location, class_modifiers, declared_name), first_path{.path = base_path->path, .is_class_root = base_path->is_class_root}, second_path(*source_path),
      package_name(IntrusivePointer<Symbol>::retained(resource)), class_name(*package_name_text), imports(import_list),
      source_symbol(IntrusivePointer<Symbol>::retained(super_name)), implemented_symbols(implemented), extras(*method_extras), interface_flag(interface_value),
      documented(true) {
    if (interface_value) {
        modifiers |= 0x401;
    }
}

void ClassDeclaration::add_field_declaration(FieldVariableDeclaration* field) {
    field_list.push_back(field);
    members.push_back(field);
}

void ClassDeclaration::add_initializer_block(InitializerBlock* block) {
    members.push_back(block);
}

ClassDeclaration::~ClassDeclaration() {
    interface_references.clear();
    scopes.clear();
}

void ClassDeclaration::add_method_declaration(MethodDeclaration* method) {
    method_list.push_back(method);
    members.push_back(method);
}

void ClassDeclaration::set_type_from_class_name(Compiler* compiler) {
    type_info.set_class_name(compiler->intern_string(class_name));
}

ClassFile* ClassDeclaration::query_class_file() {
    if (class_file != nullptr) {
        return class_file.get();
    }
    class_file.reset(new ClassFile(interface_flag, static_cast<std::uint32_t>(modifiers), &first_path, &extras, &second_path));
    class_file->documented = documented;
    return class_file.get();
}

IntrusivePointer<ClassFile> ClassDeclaration::take_class_file() {
    auto taken = std::move(class_file);
    if (taken.get() == nullptr) {
        return taken;
    }
    for (auto const* referenced : referenced_classes) {
        taken->referenced_class_names.push_back(referenced->class_name);
    }
    return taken;
}

std::string ClassDeclaration::dotted_class_name() const {
    std::string name = class_name;
    slashes_to_dots(name);
    return name;
}

bool ClassDeclaration::report_modifier_error(Compiler* compiler) const {
    if ((modifiers & static_method_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::modifier_not_allowed, "static", location);
        return true;
    }
    if ((modifiers & private_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::modifier_not_allowed, "private", location);
        return true;
    }
    if ((modifiers & protected_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::modifier_not_allowed, "protected", location);
        return true;
    }
    if (interface_flag && (modifiers & final_modifier) != 0) {
        compiler->add_error(CompilerMessageCode::modifier_not_allowed, "final", location);
        return true;
    }
    if ((modifiers & ABSTRACT_FINAL_MODIFIERS) == ABSTRACT_FINAL_MODIFIERS) {
        compiler->add_error(CompilerMessageCode::invalid_modifier_combination, "abstract and final", location);
        return true;
    }
    return false;
}

void ClassDeclaration::report_class_name_mismatch(Compiler* compiler) const {
    std::string simple_name;
    std::string package_part;
    auto const separator = class_name.rfind('/');
    if (separator == std::string::npos) {
        simple_name = class_name;
    } else {
        simple_name = class_name.substr(separator + 1);
        package_part = class_name.substr(0, separator);
        if (simple_name.empty()) {
            simple_name = class_name;
        } else {
            slashes_to_dots(package_part);
        }
    }
    std::string message = "expected: ";
    message.append(simple_name);
    if (package_part.empty()) {
        message.append(" in root package");
    } else {
        message.append(" in ");
        message.append(package_part);
    }
    message.append(", found: ");
    message.append(name->name);
    if (package_name->name.empty()) {
        message.append(" in root package");
    } else {
        message.append(" in ");
        message.append(package_name->name);
    }
    compiler->add_error(CompilerMessageCode::invalid_class_name, message.c_str(), location);
}

bool ClassDeclaration::check(Compiler* compiler) {
    if (check_passed != 0) {
        return true;
    }
    if (class_file == nullptr) {
        class_file.reset(new ClassFile(interface_flag, static_cast<std::uint32_t>(modifiers), &first_path, &extras, &second_path));
        class_file->documented = documented;
    }
    std::string qualified_name;
    if (package_name->name.empty()) {
        qualified_name = name->name;
    } else {
        qualified_name = package_name->name;
        dots_to_slashes(qualified_name);
        qualified_name.push_back('/');
        qualified_name.append(name->name);
    }
    if (qualified_name != class_name) {
        report_class_name_mismatch(compiler);
    } else if (!report_modifier_error(compiler)) {
        class_file->set_name(class_name);
        check_passed = 1;
    }
    if (interface_flag && implemented_symbols != nullptr) {
        compiler->add_error(CompilerMessageCode::implements_in_interface, nullptr, location);
        check_passed = 0;
        return false;
    }
    if (check_passed == 0) {
        return false;
    }
    for (auto* import = imports; import != nullptr; import = import->next_import) {
        if (import->check_import(compiler)) {
            check_passed = check_passed != 0 ? 1 : 0;
        } else {
            check_passed = 0;
        }
    }
    if (check_passed == 0) {
        return false;
    }
    std::string super_name;
    auto super_from_source = true;
    if (source_symbol != nullptr) {
        super_name = source_symbol->name;
        dots_to_slashes(super_name);
    } else if (class_name != compiler->array_class_name->name) {
        super_name = compiler->array_class_name->name;
        super_from_source = false;
    }
    if (super_name.empty()) {
        super_type = TypeInfo();
    } else {
        auto* const super_symbol = compiler->intern_string(super_name);
        check_passed = compiler->check_get_package_type(&location, super_symbol, &super_type) ? 1 : 0;
        if (check_passed != 0) {
            auto const is_object_type = super_type.equals(compiler->generate_array_class_type().info);
            if (is_object_type && interface_flag && super_from_source) {
                check_passed = 0;
                compiler->add_error(CompilerMessageCode::interface_expected_after_extends, "Object", location);
            } else {
                class_file->set_super_class_name(super_type.descriptor->name);
            }
        }
    }
    if (implemented_symbols != nullptr && !interface_flag) {
        auto const symbol_count =
            static_cast<std::int32_t>(implemented_symbols->symbols.size());
        interface_references.resize(static_cast<std::size_t>(symbol_count));
        for (std::int32_t index = 0; index < symbol_count; ++index) {
            std::string symbol_name = implemented_symbols->symbols[static_cast<std::size_t>(index)]->name;
            dots_to_slashes(symbol_name);
            auto* const interned = compiler->intern_string(symbol_name);
            if (!compiler->check_get_package_type(&implemented_symbols->location, interned,
                                                  &interface_references[static_cast<std::size_t>(index)].type)) {
                check_passed = 0;
            }
        }
        if (check_passed == 0) {
            return false;
        }
        auto const total = interface_references.size();
        for (std::size_t first = 0; total >= 2 && first < total - 1; ++first) {
            for (auto second = first + 1; second < total; ++second) {
                if (!interface_references[first].type.equals(interface_references[second].type)) {
                    continue;
                }
                auto const text = interface_references[first].type.to_string(false);
                compiler->add_error(CompilerMessageCode::duplicate_interface, text.c_str(), implemented_symbols->location);
                check_passed = 0;
            }
        }
    }
    if (check_passed == 0) {
        return false;
    }
    auto has_constructor = false;
    for (auto* const method : method_list) {
        if (method->is_constructor) {
            has_constructor = true;
            break;
        }
    }
    if (!interface_flag && !has_constructor) {
        auto const class_modifiers = modifiers;
        SourceLocation const body_location{};
        auto* const body = compiler->create_object<StatementList>(body_location);
        SourceLocation const constructor_location{};
        MethodExtras const constructor_extras;
        auto* const constructor = compiler->create_object<MethodDeclaration>(constructor_location, true, class_modifiers & public_modifier, nullptr, 0,
                                                                             name.get(), nullptr, body, &constructor_extras);
        add_method_declaration(constructor);
    }
    for (auto* const member : members) {
        if (member->check(compiler)) {
            check_passed = check_passed != 0 ? 1 : 0;
        } else {
            check_passed = 0;
        }
    }
    return check_passed != 0;
}

bool ClassDeclaration::check_class_hierarchy(Compiler* compiler) {
    if (check_class_hierarchy_ok) {
        return true;
    }
    compiler->push_file(second_path.text);
    check_class_hierarchy_ok = true;
    SourceLocation const no_location{};
    auto const finish = [&] {
        compiler->pop_file();
        return check_class_hierarchy_ok;
    };
    auto const fail = [&] {
        check_class_hierarchy_ok = false;
        return finish();
    };
    if (super_type.type != TypeInfoType::none) {
        super_class = nullptr;
        check_class_hierarchy_ok = compiler->check_get_class_declaration(no_location, super_type, &super_class);
        if (!check_class_hierarchy_ok) {
            return finish();
        }
        if (interface_flag) {
            if (!super_class->interface_flag) {
                auto const same_type = super_type.equals(compiler->generate_array_class_type().info);
                if (!same_type) {
                    compiler->add_error(CompilerMessageCode::interface_expected_after_extends, super_class->name->name.c_str(), location);
                    return fail();
                }
            }
        } else if (super_class->interface_flag) {
            compiler->add_error(CompilerMessageCode::class_expected, super_class->name->name.c_str(), location);
            return fail();
        }
        if ((super_class->modifiers & final_modifier) != 0) {
            compiler->add_error(CompilerMessageCode::final_class_extended, super_class->name->name.c_str(), location);
            return fail();
        }
        ClassDeclaration* hare = super_class;
        ClassDeclaration* tortoise = this;
        while (tortoise != nullptr && hare != nullptr) {
            if (tortoise == hare) {
                compiler->add_error(CompilerMessageCode::cyclic_class_hierarchy, name->name.c_str(), location);
                return fail();
            }
            if (tortoise->super_type.type == TypeInfoType::none) {
                break;
            }
            if (!compiler->check_get_class_declaration(no_location, tortoise->super_type, &tortoise)) {
                return fail();
            }
            if (hare->super_type.type == TypeInfoType::none) {
                break;
            }
            if (!compiler->check_get_class_declaration(no_location, hare->super_type, &hare)) {
                return fail();
            }
            if (hare->super_type.type == TypeInfoType::none) {
                break;
            }
            if (!compiler->check_get_class_declaration(no_location, hare->super_type, &hare)) {
                return fail();
            }
        }
        if (!check_class_hierarchy_ok) {
            return finish();
        }
        if ((super_class->modifiers & public_modifier) == 0 && !same_name(super_class->package_name.get(), package_name.get())) {
            auto const text = super_class->type_info.to_string(true);
            compiler->add_error(CompilerMessageCode::non_public_class_access, text.c_str(), no_location);
            return fail();
        }
        if (!check_class_hierarchy_ok) {
            return finish();
        }
    }
    if (!interface_references.empty()) {
        for (auto& reference : interface_references) {
            reference.declaration = nullptr;
            if (!compiler->check_get_class_declaration(no_location, reference.type, &reference.declaration)) {
                return fail();
            }
            if (!reference.declaration->interface_flag) {
                auto const text = reference.type.to_string(false);
                compiler->add_error(CompilerMessageCode::interface_expected_after_implements, text.c_str(), location);
                return fail();
            }
        }
        if (!check_class_hierarchy_ok) {
            return finish();
        }
    }
    for (auto const& reference : interface_references) {
        auto* const new_interface = reference.declaration;
        std::int32_t distance = 0;
        auto covered = false;
        for (auto* const existing : interfaces) {
            if (existing->derives_from(new_interface, &distance)) {
                covered = true;
                break;
            }
        }
        if (covered) {
            continue;
        }
        for (auto index = interfaces.size(); index != 0; --index) {
            if (new_interface->derives_from(interfaces[index - 1], &distance)) {
                interfaces.erase(interfaces.begin() + static_cast<std::ptrdiff_t>(index - 1));
            }
        }
        interfaces.push_back(new_interface);
    }
    for (auto* const interface_declaration : interfaces) {
        if (class_file == nullptr) {
            class_file.reset(new ClassFile(interface_flag, static_cast<std::uint32_t>(modifiers), &first_path, &extras, &second_path));
        }
        class_file->documented = documented;
        class_file->add_interface(interface_declaration->class_name);
    }
    return finish();
}

ClassDeclaration const* ClassDeclaration::query_class_declaration() const {
    return this;
}
}

#include "engine/nlvm/compiler.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_system.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/class_declaration_map.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler_message.hpp"
#include "engine/nlvm/declaration_scope.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/field_map.hpp"
#include "engine/nlvm/field_variable_declaration.hpp"
#include "engine/nlvm/formal_parameter_declaration.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/internal_type_cast_expression_view.hpp"
#include "engine/nlvm/local_declaration_map.hpp"
#include "engine/nlvm/local_variable_declaration.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/method_map.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/parser_context.hpp"
#include "engine/nlvm/reference_cast_expression_view.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/type_info_map.hpp"
#include "engine/nlvm/variable_declaration.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/text_format.hpp"
#include "engine/unicode_character.hpp"
#include "engine/nlvm/class_name.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::size_t INITIAL_SYMBOL_TABLE_SIZE = 0x1000;

constexpr std::size_t INITIAL_MAP_SIZE = 0x100;

bool is_class_signature(std::string const& name) {
    return !name.empty() && name[0] == 'L';
}

bool is_array_signature(std::string const& name) {
    return name.size() >= 2 && name[0] == '[';
}
}

Compiler::Compiler(std::vector<ClassSourcePath> const* roots, bool sources_in_latin1) : import_roots(*roots) {
    suppress_warnings = false;
    second_flag = false;
    report_resource_hints = true;
    nesting_depth = 0;
    optimize = true;
    latin1_sources = sources_in_latin1;
    symbol_table.reserve(INITIAL_SYMBOL_TABLE_SIZE);
    class_declarations.reserve(INITIAL_MAP_SIZE);
    class_types.reserve(INITIAL_MAP_SIZE);
    package_types.reserve(INITIAL_MAP_SIZE);
    primitive_names[0] = intern_name("void");
    primitive_names[1] = intern_name("int");
    primitive_names[2] = intern_name("bool");
    primitive_names[3] = intern_name("byte");
    primitive_names[4] = intern_name("short");
    primitive_names[5] = intern_name("float");
    primitive_names[6] = intern_name("double");
    primitive_names[7] = intern_name("char");
    primitive_names[8] = intern_name("long");
    null_name = intern_name("null");
    this_name = intern_name("this");
    super_name = intern_name("super");
    class_keyword_name = intern_name("class");
    void_type_name = intern_name("V");
    int_type_name = intern_name("I");
    boolean_type_name = intern_name("Z");
    byte_type_name = intern_name("B");
    short_type_name = intern_name("S");
    float_type_name = intern_name("F");
    double_type_name = intern_name("D");
    char_type_name = intern_name("C");
    long_type_name = intern_name("J");
    null_descriptor_name = intern_name("L;");
    array_class_name = intern_name("nlvm/lang/Object");
    object_descriptor_name = intern_name("Lnlvm/lang/Object;");
    string_class_name = intern_name("Lnlvm/lang/String;");
    loop_depth = 0;
    switch_depth = 0;
    field_initializer_index = -1;
    next_local_index = 0;
}

Compiler::~Compiler() {
    objects.clear();
}

Symbol* Compiler::intern_name(char const* text) {
    if (auto* const found = symbol_table.find(text, static_cast<std::size_t>(-1))) {
        return found;
    }
    IntrusivePointer<Symbol> const symbol{new Symbol(text)};
    symbol_table.insert(symbol.get());
    return symbol.get();
}

Symbol* Compiler::intern_string(std::string const& text) {
    if (auto* const found = symbol_table.find(text.data(), text.size())) {
        return found;
    }
    IntrusivePointer<Symbol> const symbol{new Symbol(text)};
    symbol_table.insert(symbol.get());
    return symbol.get();
}

void Compiler::add_internal_error(char const* text, SourceLocation const& location) {
    add_error(CompilerMessageCode::internal_error, text, location);
}

void Compiler::add_error(CompilerMessageCode code, char const* text, SourceLocation const& location) {
    auto& message = messages.emplace_back();
    if (!file_stack.empty()) {
        message.file = file_stack.back();
    }
    message.code = code;
    if (text != nullptr) {
        message.text.assign(text);
    }
    message.location = location;
    message.is_warning = false;
}

bool Compiler::unescape_literal(SourceLocation const& location, char const* text, std::string* unescaped) {
    unescaped->clear();
    auto character = static_cast<std::uint8_t>(*text);
    if (character == 0) {
        return true;
    }
    auto in_escape = false;
    std::int32_t digit_count = 0;
    std::int32_t octal_value = 0;
    char const* escape_start = nullptr;
    auto const* cursor = text + 1;
    auto const append_octal = [&] {
        if (octal_value <= 0x7f) {
            unescaped->push_back(static_cast<char>(octal_value));
            return;
        }
        (UnicodeCharacter{.value = static_cast<std::uint32_t>(octal_value)}).append_utf8(*unescaped);
    };
    auto const begin_escape = [&](char const* start) {
        digit_count = 0;
        octal_value = 0;
        in_escape = true;
        escape_start = start;
    };
    auto const fail = [&] {
        std::string sequence;
        for (auto const* position = escape_start; position < cursor; ++position) {
            sequence.push_back(*position);
        }
        add_error(CompilerMessageCode::invalid_escape_sequence, sequence.c_str(), location);
        return false;
    };
    for (;;) {
        auto const* const current = cursor - 1;
        auto const signed_character = static_cast<std::int32_t>(static_cast<std::int8_t>(character));
        if (!in_escape) {
            if (character == '\\') {
                begin_escape(current);
            } else {
                unescaped->push_back(static_cast<char>(signed_character));
            }
        } else if ((character & 0xf8) == 0x30) {
            octal_value = signed_character + (octal_value << 3) - 0x30;
            if (octal_value > 0xff) {
                return fail();
            }
            ++digit_count;
            if (digit_count == 3) {
                append_octal();
                in_escape = false;
            }
        } else if (digit_count != 0) {
            append_octal();
            if (character == '\\') {
                begin_escape(current);
            } else {
                unescaped->push_back(static_cast<char>(signed_character));
                in_escape = false;
            }
        } else {
            auto const offset = static_cast<std::uint32_t>(signed_character - 0x5c);
            auto escaped = '\0';
            if (offset <= 0x18) {
                switch (character) {
                case '\\':
                    escaped = '\\';
                    break;
                case 'b':
                    escaped = '\b';
                    break;
                case 'f':
                    escaped = '\f';
                    break;
                case 'n':
                    escaped = '\n';
                    break;
                case 'r':
                    escaped = '\r';
                    break;
                case 't':
                    escaped = '\t';
                    break;
                default:
                    return fail();
                }
            } else if (signed_character == '"') {
                escaped = '"';
            } else if (signed_character == '\'') {
                escaped = '\'';
            } else {
                return fail();
            }
            unescaped->push_back(escaped);
            in_escape = false;
            digit_count = 0;
        }
        character = static_cast<std::uint8_t>(*cursor);
        ++cursor;
        if (character == 0) {
            break;
        }
    }
    if (!in_escape) {
        return true;
    }
    if (digit_count == 0) {
        return fail();
    }
    append_octal();
    return true;
}

void Compiler::add_type_mismatch_error(TypeInfo const& required, TypeInfo const& found, SourceLocation const& location) {
    std::string text = "required: ";
    text.append(required.to_string(true));
    text.append(", found: ");
    text.append(found.to_string(true));
    add_error(CompilerMessageCode::incompatible_types, text.c_str(), location);
}

void Compiler::add_boolean_mismatch_error(ExpressionView const* expression) {
    TypeInfo required;
    required.set_descriptor(boolean_type_name);
    add_type_mismatch_error(required, expression->value_type, expression->location);
}

void Compiler::register_flow_object(ASTObject* object) {
    if (object == nullptr) {
        add_error(CompilerMessageCode::internal_error, "flow object is nullptr", SourceLocation{});
        return;
    }
    flow_objects.push_back(object);
    registered_flow_objects.push_back(object);
}

void Compiler::add_cast_required_error(TypeInfo const& required, TypeInfo const& found, SourceLocation const& location) {
    std::string text = "required: ";
    text.append(required.to_string(true));
    text.append(", found: ");
    text.append(found.to_string(true));
    add_error(CompilerMessageCode::possible_loss_of_precision, text.c_str(), location);
}

namespace {
std::int32_t add_to_cost(std::size_t dimensions, std::uint32_t bias) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(dimensions) + bias);
}

std::int32_t primitive_conversion_cost(char target, char source) {
    switch (target) {
    case 'D':
        switch (source) {
        case 'B':
            return 5;
        case 'C':
            return 4;
        case 'F':
            return 1;
        case 'I':
            return 3;
        case 'J':
            return 2;
        case 'S':
            return 4;
        default:
            return -1;
        }
    case 'F':
        switch (source) {
        case 'B':
            return 4;
        case 'C':
            return 3;
        case 'I':
            return 2;
        case 'J':
            return 1;
        case 'S':
            return 3;
        default:
            return -1;
        }
    case 'J':
        switch (source) {
        case 'B':
            return 3;
        case 'C':
            return 2;
        case 'I':
            return 1;
        case 'S':
            return 2;
        default:
            return -1;
        }
    case 'I':
        switch (source) {
        case 'B':
            return 2;
        case 'C':
            return 1;
        case 'S':
            return 1;
        default:
            return -1;
        }
    case 'S':
        if (source == 'B') {
            return 1;
        }
        return -1;
    default:
        return -1;
    }
}
}

std::int32_t Compiler::compute_auto_cast_conversion_cost(TypeInfo const* from, TypeInfo const* to) {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "Compiler::computeAutoCastConversionCost: empty class def", SourceLocation{});
        return 0;
    }
    if (from->type != TypeInfoType::descriptor || to->type != TypeInfoType::descriptor) {
        return -1;
    }
    if (from->equals(*to)) {
        return 0;
    }
    if (from->is_reference_type()) {
        if (to->type != TypeInfoType::descriptor) {
            return -1;
        }
        if (to->is_reference_type()) {
            if (from->is_null_type() && to->is_reference_type()) {
                return 0;
            }
            if (from->is_array_type() && to->is_reference_type() && same_name(to->descriptor.get(), object_descriptor_name)) {
                return add_to_cost(from->array_dimensions(), 0x7ffffeffu);
            }
            if (from->is_array_type() && to->is_array_type()) {
                auto const from_dimensions = static_cast<std::int32_t>(from->array_dimensions());
                auto const to_dimensions = static_cast<std::int32_t>(to->array_dimensions());
                auto const element_to = generate_array_element_value_type_from_array_type(*to, to_dimensions);
                auto const element_from = generate_array_element_value_type_from_array_type(*from, from_dimensions);
                if (from_dimensions > to_dimensions) {
                    if (same_name(element_to.info.descriptor.get(), object_descriptor_name) && element_from.info.is_reference_type()) {
                        return static_cast<std::int32_t>(static_cast<std::uint32_t>(from_dimensions) + 0x7ffffeffu -
                                                         static_cast<std::uint32_t>(to_dimensions));
                    }
                    return -1;
                }
                if (from_dimensions < to_dimensions) {
                    return -1;
                }
                if (!element_from.info.is_reference_type() || !element_to.info.is_reference_type()) {
                    return -1;
                }
                ClassDeclaration* from_declaration = nullptr;
                if (!check_get_class_declaration(SourceLocation{}, element_from.info, &from_declaration)) {
                    return -1;
                }
                ClassDeclaration* to_declaration = nullptr;
                if (!check_get_class_declaration(SourceLocation{}, element_to.info, &to_declaration)) {
                    return -1;
                }
                std::int32_t distance = 0;
                if (!from_declaration->derives_from(to_declaration, &distance)) {
                    return -1;
                }
                return distance;
            }
            if (from->is_array_type() || to->is_array_type()) {
                return -1;
            }
            ClassDeclaration* from_declaration = nullptr;
            if (!check_get_class_declaration(SourceLocation{}, *from, &from_declaration)) {
                return -1;
            }
            ClassDeclaration* to_declaration = nullptr;
            if (!check_get_class_declaration(SourceLocation{}, *to, &to_declaration)) {
                return -1;
            }
            std::int32_t distance = 0;
            if (!from_declaration->derives_from(to_declaration, &distance)) {
                return -1;
            }
            return distance;
        }
    }
    if (to->type != TypeInfoType::descriptor) {
        return -1;
    }
    auto const& target_name = to->descriptor->name;
    if (target_name.size() != 1) {
        return -1;
    }
    if (from->type != TypeInfoType::descriptor) {
        return -1;
    }
    auto const& source_name = from->descriptor->name;
    if (source_name.size() != 1) {
        return -1;
    }
    return primitive_conversion_cost(target_name[0], source_name[0]);
}

ClassDeclaration* Compiler::find_and_load_class_declaration(TypeInfo const& type) {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "findAndLoadClassDecl: empty class def", SourceLocation{});
        return nullptr;
    }
    if (type.type != TypeInfoType::class_name) {
        add_error(CompilerMessageCode::internal_error, "findAndLoadClassDecl: not a class type", SourceLocation{});
        return nullptr;
    }
    auto* const name = type.descriptor.get();
    if (auto* const found = class_declarations.find(name)) {
        auto* const declaration = *found;
        if (declaration->check_passed == 0) {
            return nullptr;
        }
        return declaration;
    }
    auto* const loaded = load_class_declaration(name->name);
    if (loaded != nullptr && loaded->check_passed != 0) {
        return loaded;
    }
    return nullptr;
}

TypeInfoResult Compiler::generate_class_name_from_reference_value_type(TypeInfo const& type) {
    TypeInfoResult result;
    auto const fail = [&] {
        add_error(CompilerMessageCode::internal_error, "invalid type in generateClassNameFromReferenceValueType", SourceLocation{});
        result.info.set_class_name(intern_name("???"));
    };
    if (type.type != TypeInfoType::descriptor) {
        fail();
        return result;
    }
    auto* const descriptor = type.descriptor.get();
    auto const& name = descriptor->name;
    if (name.empty()) {
        fail();
        return result;
    }
    if (name.size() == 1) {
        if (name[0] != 'L') {
            fail();
            return result;
        }
    } else {
        if (name[0] != 'L' && name[0] != '[') {
            fail();
            return result;
        }
        if (name.size() == 2 && name == "L;") {
            fail();
            return result;
        }
        if (name[0] == '[') {
            result.info.set_class_name(descriptor);
            return result;
        }
    }
    std::string stripped(name);
    if (stripped.size() < 3) {
        fail();
        return result;
    }
    stripped.erase(stripped.size() - 1, 1);
    stripped.erase(0, 1);
    result.info.set_class_name(intern_string(stripped));
    return result;
}

TypeInfoResult Compiler::generate_array_element_value_type_from_array_type(TypeInfo const& type, std::int32_t dimensions) {
    std::string element_descriptor;
    auto const names_array =
        (type.type == TypeInfoType::class_name || type.type == TypeInfoType::descriptor) && is_array_signature(type.descriptor->name);
    if (!names_array) {
        add_error(CompilerMessageCode::internal_error, "invalid type in generateArrayElementValueTypeFromArrayType", SourceLocation{});
        element_descriptor.assign("???");
    } else {
        auto const* cursor = type.descriptor->name.c_str();
        auto const* const rest = cursor + static_cast<std::uint64_t>(static_cast<std::uint32_t>(dimensions) - 1u) + 1;
        auto remaining = static_cast<std::uint32_t>(dimensions);
        auto dimensions_valid = true;
        do {
            if (*cursor != '[') {
                dimensions_valid = false;
                break;
            }
            ++cursor;
            --remaining;
        } while (remaining != 0);
        if (dimensions_valid) {
            element_descriptor.assign(rest);
        } else {
            add_error(CompilerMessageCode::internal_error, "invalid dimension in generateArrayElementValueTypeFromArrayType", SourceLocation{});
            element_descriptor.assign("???");
        }
    }
    TypeInfoResult result;
    result.info.set_descriptor(intern_string(element_descriptor));
    return result;
}

bool Compiler::check_type_definition(SourceLocation const& location, TypeInfo const& type) {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "checkTypeDefinition: empty class def", location);
        return false;
    }
    if (type.type == TypeInfoType::class_name) {
        if (is_array_signature(type.descriptor->name)) {
            auto const element = generate_array_element_value_type_from_array_type(type, 1);
            return check_type_definition(location, element.info);
        }
        return find_and_load_class_declaration(type) != nullptr;
    }
    if (type.type != TypeInfoType::descriptor) {
        return true;
    }
    auto const& name = type.descriptor->name;
    if (name.empty()) {
        return true;
    }
    if (is_array_signature(name)) {
        auto const element = generate_array_element_value_type_from_array_type(type, 1);
        return check_type_definition(location, element.info);
    }
    if (name[0] != 'L' || name == "L;") {
        return true;
    }
    auto const class_name = generate_class_name_from_reference_value_type(type);
    return check_type_definition(location, class_name.info);
}

bool Compiler::check_get_class_declaration(SourceLocation const& location, TypeInfo const& type, ClassDeclaration** declaration_out) {
    *declaration_out = nullptr;
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "checkGetClassDeclaration: empty class def", location);
        return false;
    }
    if (!check_type_definition(location, type)) {
        return false;
    }
    auto const report_unresolved = [&] {
        auto const description = type.to_string(true);
        add_error(CompilerMessageCode::unknown_symbol, description.c_str(), location);
        return false;
    };
    auto const accept = [&](ClassDeclaration* declaration) {
        *declaration_out = declaration;
        if (!declaration->check_class_hierarchy(this)) {
            *declaration_out = nullptr;
            return false;
        }
        if (*declaration_out != nullptr) {
            class_definition->add_referenced_class(*declaration_out);
        }
        return true;
    };
    if (type.type == TypeInfoType::class_name) {
        auto* const declaration = find_and_load_class_declaration(type);
        if (declaration == nullptr) {
            return report_unresolved();
        }
        return accept(declaration);
    }
    auto unknown_type = type.type != TypeInfoType::descriptor;
    if (!unknown_type) {
        auto const& name = type.descriptor->name;
        if (name == "L;") {
            add_error(CompilerMessageCode::cannot_be_dereferenced, "null", location);
            return false;
        }
        unknown_type = !is_class_signature(name);
    }
    if (unknown_type) {
        add_error(CompilerMessageCode::internal_error, "checkGetClassDeclaration: unknown type", location);
        return report_unresolved();
    }
    ClassDeclaration* declaration = nullptr;
    {
        auto const class_name = generate_class_name_from_reference_value_type(type);
        declaration = find_and_load_class_declaration(class_name.info);
    }
    if (declaration == nullptr) {
        return report_unresolved();
    }
    *declaration_out = declaration;
    return accept(declaration);
}

bool Compiler::is_static_context() {
    Declaration const* declaration = current_code_block;
    if (declaration == nullptr) {
        declaration = current_field;
        if (declaration == nullptr) {
            add_internal_error("isStaticContext: empty code block and field", SourceLocation{});
            return false;
        }
    }
    return ((declaration->modifiers >> 3) & 1) != 0;
}

TypeInfoResult Compiler::generate_reference_value_type_for_class_name(TypeInfo const& type) {
    TypeInfoResult result;
    if (type.type != TypeInfoType::class_name) {
        add_internal_error("invalid type in generateReferenceValueTypeForClassName", SourceLocation{});
        result.info.set_descriptor(intern_name("???"));
        return result;
    }
    std::string text("L");
    text.append(type.descriptor->name);
    text.push_back(';');
    result.info.set_descriptor(intern_string(text));
    return result;
}

bool Compiler::check_get_declaration(SourceLocation const* location, Symbol* name, Declaration** declaration_out, TypeInfo* type) {
    auto* const current_class = class_definition;
    if (current_class == nullptr) {
        add_internal_error("checkGetDeclarationAndTypeInCurrentClass: empty class def", *location);
        return false;
    }
    if (same_name(name, null_name)) {
        *declaration_out = nullptr;
        type->set_descriptor(null_descriptor_name);
        return true;
    }
    auto const assign_reference_type = [&](TypeInfo const& class_type) {
        type->assign(generate_reference_value_type_for_class_name(class_type).info);
        return true;
    };
    if (same_name(name, this_name)) {
        if (is_static_context()) {
            add_error(CompilerMessageCode::non_static_variable_from_static_context, name->name.c_str(), *location);
            return false;
        }
        return assign_reference_type(current_class->type_info);
    }
    if (same_name(name, super_name)) {
        if (is_static_context()) {
            add_error(CompilerMessageCode::non_static_variable_from_static_context, name->name.c_str(), *location);
            return false;
        }
        if (current_class->super_type.type == TypeInfoType::none) {
            add_error(CompilerMessageCode::super_in_object, "", *location);
            return false;
        }
        return assign_reference_type(current_class->super_type);
    }
    auto const assign_declaration = [&](Declaration* declaration) {
        *declaration_out = declaration;
        type->assign(declaration->type_info);
        return true;
    };
    for (auto iterator = current_class->scopes.end(); iterator != current_class->scopes.begin();) {
        --iterator;
        auto** const found = (*iterator)->find(name);
        if (found != nullptr) {
            return assign_declaration(*found);
        }
    }
    auto** const local = current_class->local_declarations.find(name);
    if (local != nullptr) {
        return assign_declaration(*local);
    }
    ClassDeclaration const* declared_in = nullptr;
    auto* const field = current_class->find_field(false, this, current_class, name, &declared_in, location);
    if (field != nullptr) {
        auto const field_index = static_cast<FieldVariableDeclaration const*>(field)->field_index;
        if (field_initializer_index != -1 && declared_in == current_class && field_index >= field_initializer_index) {
            add_error(CompilerMessageCode::invalid_forward_reference, field->name->name.c_str(), *location);
            return false;
        }
        return assign_declaration(field);
    }
    if (check_get_package_type(location, name, type)) {
        if (type->type != TypeInfoType::class_name) {
            return true;
        }
        auto* const found = find_and_load_class_declaration(*type);
        if (found != nullptr) {
            *declaration_out = found;
            return check_type_definition(*location, *type);
        }
    }
    std::string text(name->name);
    slashes_to_dots(text);
    add_error(CompilerMessageCode::unknown_symbol, text.c_str(), *location);
    return false;
}

bool Compiler::check_type_access(SourceLocation const& location, TypeInfo const& type, ClassDeclaration const* accessing_class) {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "checkTypeAccess: empty class def", location);
        return false;
    }
    TypeInfo work;
    auto const needs_resolution = [](TypeInfo const& candidate) {
        if (candidate.type == TypeInfoType::class_name) {
            return true;
        }
        if (candidate.type != TypeInfoType::descriptor) {
            return false;
        }
        auto const& name = candidate.descriptor->name;
        return is_class_signature(name) || is_array_signature(name);
    };
    auto const check_access = [&] {
        TypeInfo const* current = &type;
        auto const unwraps_array =
            (type.type == TypeInfoType::class_name || type.type == TypeInfoType::descriptor) && is_array_signature(type.descriptor->name);
        if (unwraps_array) {
            work.assign(generate_array_element_value_type_from_array_type(type, static_cast<std::int32_t>(type.array_dimensions())).info);
            current = &work;
        }
        if (!needs_resolution(*current)) {
            return true;
        }
        ClassDeclaration* declaration = nullptr;
        if (!check_get_class_declaration(location, *current, &declaration)) {
            return false;
        }
        if (declaration == nullptr || (declaration->modifiers & 1) != 0 ||
            same_name(declaration->package_name.get(), accessing_class->package_name.get())) {
            return true;
        }
        auto const description = current->to_string(true);
        add_error(CompilerMessageCode::non_public_class_access, description.c_str(), location);
        return false;
    };
    return check_access();
}

namespace {
constexpr std::int32_t MAXIMUM_DIMENSIONS = 0x100;

constexpr std::int32_t final_modifier = 0x10;

std::size_t first_search_index(std::vector<ASTObject*> const& objects, void const* variable) {
    for (std::size_t index = 0; index != objects.size(); ++index) {
        if (objects[index] == variable) {
            return index;
        }
    }
    return 0;
}
}

void Compiler::add_value_required_error(TypeInfo const* found, SourceLocation const& location) {
    if (found == nullptr) {
        add_error(CompilerMessageCode::incompatible_types, "required: value", location);
        return;
    }
    std::string text = "required: value, found: ";
    text.append(found->to_string(true));
    add_error(CompilerMessageCode::incompatible_types, text.c_str(), location);
}

bool Compiler::resolve_declared_type(SourceLocation const* location, TypeInfo const* type, std::int32_t dimensions, TypeInfo* result) {
    if (dimensions >= MAXIMUM_DIMENSIONS) {
        add_error(CompilerMessageCode::too_many_array_dimensions, nullptr, *location);
        return false;
    }
    auto const report_null_type = [&] {
        add_error(CompilerMessageCode::incompatible_types, "required: type, found: null", *location);
        return false;
    };
    auto const build_array_descriptor = [&](std::string const& element_name) {
        std::string text;
        for (auto count = dimensions; count != 0; --count) {
            text.push_back('[');
        }
        text.append(element_name);
        result->set_descriptor(intern_string(text));
        return true;
    };
    if (type->type == TypeInfoType::descriptor) {
        auto const& name = type->descriptor->name;
        if (name.size() == 2 && name[0] == 'L' && name[1] == ';') {
            return report_null_type();
        }
        if (name.size() == 1 && dimensions >= 1 && name[0] == 'V') {
            add_error(CompilerMessageCode::syntax_error_with_text, "void is not allowed as an array type", *location);
            return false;
        }
        if (dimensions >= 1) {
            return build_array_descriptor(name);
        }
        result->assign(*type);
        return true;
    }
    if (type->type != TypeInfoType::class_name) {
        std::string text = "required: type, found: ";
        text.append(type->to_string(true));
        add_error(CompilerMessageCode::incompatible_types, text.c_str(), *location);
        return false;
    }
    auto const reference_type = generate_reference_value_type_for_class_name(*type);
    if (dimensions >= 1) {
        std::string text;
        for (auto count = dimensions; count != 0; --count) {
            text.push_back('[');
        }
        text.append(reference_type.info.descriptor->name);
        result->set_descriptor(intern_string(text));
        return true;
    }
    result->assign(reference_type.info);
    return true;
}

bool Compiler::check_variable_use(SourceLocation const* location, VariableDeclaration* variable) {
    if (variable->query_field_variable_declaration() != nullptr) {
        return true;
    }
    auto const count = flow_objects.size();
    for (auto index = first_search_index(flow_objects, variable); index < count; ++index) {
        auto* const object = flow_objects[index];
        if (object == nullptr) {
            continue;
        }
        if (object->assigns_definitely(this, variable)) {
            return true;
        }
    }
    if (has_flag(variable->variable_flags, VariableFlag::use_error_reported)) {
        return false;
    }
    variable->variable_flags |= VariableFlag::use_error_reported;
    add_error(CompilerMessageCode::variable_might_not_be_initialized, variable->name->name.c_str(), *location);
    return false;
}

bool Compiler::check_variable_assignment(SourceLocation const* location, VariableDeclaration* variable) {
    auto const report_assignment_error = [&](CompilerMessageCode code) {
        if (has_flag(variable->variable_flags, VariableFlag::assignment_error_reported)) {
            return false;
        }
        variable->variable_flags |= VariableFlag::assignment_error_reported;
        add_error(code, variable->name->name.c_str(), *location);
        return false;
    };
    if (variable->initializer != nullptr) {
        if ((variable->modifiers & final_modifier) != 0) {
            add_error(CompilerMessageCode::final_variable_assignment, variable->name->name.c_str(), *location);
            return false;
        }
        return report_assignment_error(CompilerMessageCode::variable_might_already_be_initialized);
    }
    auto const count = registered_flow_objects.size();
    for (auto index = first_search_index(registered_flow_objects, variable); index < count; ++index) {
        auto* const object = registered_flow_objects[index];
        if (object == nullptr) {
            continue;
        }
        if (object->assigns_possibly(this, variable)) {
            return report_assignment_error(CompilerMessageCode::variable_might_already_be_initialized);
        }
    }
    if (loop_depth >= 1 && (variable->modifiers & final_modifier) != 0) {
        return report_assignment_error(CompilerMessageCode::variable_might_be_initialized_in_loop);
    }
    return true;
}

bool Compiler::register_field_declaration(SourceLocation const* location, FieldVariableDeclaration* field) {
    auto* const owner = current_class;
    if (owner == nullptr) {
        add_error(CompilerMessageCode::internal_error, "checkAndDeclareFiled: empty class decl", *location);
        return false;
    }
    auto* const name = field->name.get();
    if (owner->fields.find(name) != nullptr) {
        add_error(CompilerMessageCode::already_defined, name->name.c_str(), *location);
        return false;
    }
    auto const field_count = owner->fields.size();
    ASSERT(field_count < INT32_MAX);
    field->field_index = static_cast<std::int32_t>(field_count);
    owner->fields.insert(field->name.get(), field);
    if (owner->methods.find(field->name.get()) != nullptr) {
        add_warning(CompilerMessageCode::member_and_method_same_identifier, field->name->name.c_str(), *location);
    }
    return true;
}

bool Compiler::register_method_declaration(SourceLocation const* location, MethodDeclaration* method) {
    auto* const owner = current_class;
    if (owner == nullptr) {
        add_error(CompilerMessageCode::internal_error, "checkAndDeclareMethod: empty class decl", *location);
        return false;
    }
    auto& declaration = *method;
    std::string text = declaration.name->name;
    text.push_back('(');
    if (method->parameters != nullptr) {
        for (auto* const entry : method->parameters->parameters) {
            auto const* parameter = static_cast<FormalParameterDeclaration const*>(entry);
            text.append(parameter->type_info.descriptor->name);
        }
    }
    text.push_back(')');
    auto* const signature = intern_string(text);
    if (owner->methods.find(signature) != nullptr) {
        auto* const reported_name = !method->is_constructor ? declaration.name.get() : owner->name.get();
        auto const description = method_signature_text(nullptr, reported_name, method->parameters);
        add_error(CompilerMessageCode::already_defined, description.c_str(), *location);
        return false;
    }
    owner->methods.insert(signature, method);
    if (owner->fields.find(declaration.name.get()) != nullptr) {
        add_warning(CompilerMessageCode::member_and_method_same_identifier, declaration.name->name.c_str(), *location);
    }
    return true;
}

namespace {
CompilerMessageCode assembler_message_code(AssemblerMessageType type) {
    switch (type) {
    case AssemblerMessageType::class_too_large:
        return CompilerMessageCode::class_too_large;
    case AssemblerMessageType::method_too_large:
        return CompilerMessageCode::method_too_large;
    case AssemblerMessageType::code_too_large:
        return CompilerMessageCode::code_too_large;
    default:
        return CompilerMessageCode::internal_error;
    }
}

void report_missing_base(Compiler& compiler, ClassDeclaration* declaration, ClassDeclaration* base) {
    if (compiler.has_errors()) {
        return;
    }
    if (!base->compiling) {
        std::string text;
        format_text(text, "base class not compiled yet (cic=%d, cicwe=%d)", static_cast<std::int32_t>(base->selected_for_compilation), 0);
        compiler.add_error(CompilerMessageCode::internal_error, text.c_str(), SourceLocation{});
        return;
    }
    auto text = base->dotted_class_name();
    text.append(", cannot continue with compiling ");
    text.append(declaration->dotted_class_name());
    compiler.add_error(CompilerMessageCode::base_class_error, text.c_str(), SourceLocation{});
}
}

std::uint64_t Compiler::error_count() const {
    std::uint64_t count = 0;
    for (auto const& message : messages) {
        count += static_cast<std::uint64_t>(!message.is_warning);
    }
    return count;
}

ClassDeclaration* Compiler::next_ready_declaration() {
    auto const count = class_declarations.size();
    for (std::size_t index = 0; index != count; ++index) {
        auto* const declaration = class_declarations.at(index);
        auto* const base = declaration->super_class;
        if (base != nullptr) {
            if (!base->selected_for_compilation) {
                continue;
            }
            if (declaration->selected_for_compilation) {
                continue;
            }
            return declaration;
        }
        if (declaration->class_name != "nlvm/lang/Object") {
            if (!has_errors()) {
                add_error(CompilerMessageCode::internal_error, "Class has no base class, but it is not nlvm.lang.Object", SourceLocation{});
            }
            return nullptr;
        }
        if (declaration->selected_for_compilation) {
            continue;
        }
        return declaration;
    }
    return nullptr;
}

bool Compiler::generate_declaration(ClassFileCache* cache, ClassDeclaration* declaration) {
    auto* const base = declaration->super_class;
    declaration->selected_for_compilation = true;
    class_definition = declaration;
    auto* const lock = cache->lock.get();
    if (lock != nullptr) {
        lock->lock_for_reading();
    }
    std::int32_t base_words = 0;
    auto already_generated = false;
    auto base_missing = false;
    ClassFile* base_file = nullptr;
    if (base != nullptr) {
        base_file = cache->find(&base->first_path, &base->second_path);
        base_missing = base_file == nullptr;
    }
    if (base_missing) {
        report_missing_base(*this, declaration, base);
    } else {
        if (base_file != nullptr) {
            base_words = base_file->instance_words;
        }
        auto* const own = cache->find(&declaration->first_path, &declaration->second_path);
        if (own != nullptr) {
            std::vector<IntrusivePointer<ClassFile>> dependencies;
            already_generated = cache->find_with_dependencies(&declaration->first_path, &declaration->second_path, &import_roots,
                                                              &dependencies, nullptr);
        }
    }
    if (lock != nullptr) {
        lock->unlock_after_reading();
    }
    if (base_missing) {
        return false;
    }
    if (!already_generated) {
        file_stack.push_back(declaration->second_path.text);
        declaration->compiling = true;
        if (declaration->check_passed != 0) {
            declaration->resolve(this);
        }
        if (declaration->resolve_passed != 0 && generate_class(declaration, base_words)) {
            cache->store_generated_class(declaration);
        }
        file_stack.pop_back();
    }
    class_definition = nullptr;
    return true;
}

void Compiler::generate_pending_classes(ClassFileCache* cache) {
    while (true) {
        auto* const declaration = next_ready_declaration();
        if (declaration == nullptr) {
            return;
        }
        if (!generate_declaration(cache, declaration)) {
            return;
        }
        if (class_declarations.size() == 0) {
            return;
        }
    }
}

bool Compiler::generate_class(ClassDeclaration* declaration, std::int32_t target_version) {
    auto const errors_before = error_count();
    Assembler assembler{
        .class_file = declaration->query_class_file(),
        .target_version = target_version,
        .optimize = optimize,
    };
    if (declaration->generate_code(this, &assembler)) {
        return error_count() == errors_before;
    }
    for (auto const& message : assembler.messages) {
        add_error(assembler_message_code(message.type), message.text.c_str(), message.location);
    }
    return false;
}

bool Compiler::compile_class(std::string const& name, ClassFileCache* cache, std::vector<IntrusivePointer<ClassFile>>* generated) {
    FilePath source_path;
    std::string extension;
    FilePath class_path;
    ClassSourcePath source;
    generated->clear();
    while (auto* const unchecked = class_declarations.find_unchecked()) {
        class_declarations.erase_declaration(unchecked);
    }
    source_path.set_text(name.c_str());
    source_path.get_extension(extension);
    if (extension != ".nlvm") {
        add_error(CompilerMessageCode::invalid_file_extension, extension.c_str(), SourceLocation{});
        sort_messages();
        return false;
    }
    source_path.remove_extension();
    if (check_import_class(source_path.text, &class_path, &source)) {
        auto* const lock = cache->lock.get();
        if (lock != nullptr) {
            lock->lock_for_reading();
        }
        auto const found = cache->find_with_dependencies(&source, &class_path, &import_roots, generated, nullptr);
        if (lock != nullptr) {
            lock->unlock_after_reading();
        }
        if (found) {
            return true;
        }
    }
    auto* const declaration = load_class_declaration(source_path.text);
    if (declaration != nullptr && declaration->check_passed != 0) {
        while (auto* const unchecked = class_declarations.find_unchecked_hierarchy()) {
            unchecked->hierarchy_checked = true;
            class_definition = unchecked;
            unchecked->check_class_hierarchy(this);
            class_definition = nullptr;
        }
        if (!has_errors() && class_declarations.size() != 0) {
            generate_pending_classes(cache);
        }
        if (!has_errors()) {
            for (std::size_t index = 0; index != class_declarations.size(); ++index) {
                ASSERT(class_declarations.at(index)->selected_for_compilation);
            }
        }
    }
    sort_messages();
    if (has_errors()) {
        return false;
    }
    std::string error_text;
    auto* const lock = cache->lock.get();
    if (lock != nullptr) {
        lock->lock_for_reading();
    }
    auto const found = cache->find_with_dependencies(&source, &class_path, &import_roots, generated, &error_text);
    if (lock != nullptr) {
        lock->unlock_after_reading();
    }
    if (found) {
        return true;
    }
    if (error_text.empty()) {
        add_error(CompilerMessageCode::internal_error, "invalid class cache", SourceLocation{});
    } else {
        add_error(CompilerMessageCode::class_not_found, error_text.c_str(), SourceLocation{});
    }
    sort_messages();
    return false;
}

namespace {
constexpr std::size_t NO_MESSAGE = static_cast<std::size_t>(-1);

void swap_messages(CompilerMessage& first, CompilerMessage& second) {
    CompilerMessage const saved = first;
    first = second;
    second = saved;
}

void erase_message(std::vector<CompilerMessage>& messages, std::size_t index) {
    for (auto position = index; position + 1 != messages.size(); ++position) {
        messages[position] = messages[position + 1];
    }
    messages.pop_back();
}

std::size_t duplicate_to_erase(std::vector<CompilerMessage> const& messages, std::size_t current, std::size_t count) {
    auto const previous_index = current - 1;
    auto const& previous = messages[previous_index];
    for (auto candidate = current; candidate != count; ++candidate) {
        auto const& other = messages[candidate];
        if (previous.code != other.code) {
            continue;
        }
        if (previous.text != other.text) {
            continue;
        }
        if (previous.file != other.file) {
            continue;
        }
        if (previous.is_warning == other.is_warning) {
            return previous.location.line < other.location.line ? candidate : previous_index;
        }
        if (previous.is_warning && previous.location.line >= other.location.line) {
            return previous_index;
        }
        if (!other.is_warning) {
            continue;
        }
        if (other.location.line >= previous.location.line) {
            return candidate;
        }
    }
    return NO_MESSAGE;
}

bool erase_duplicates(std::vector<CompilerMessage>& messages) {
    auto changed = false;
    auto current = messages.size() - 1;
    while (true) {
        auto const next_current = current - 1;
        auto const count = messages.size();
        if (current < count) {
            auto const erased = duplicate_to_erase(messages, current, count);
            if (erased != NO_MESSAGE) {
                erase_message(messages, erased);
                changed = true;
            }
        }
        if (next_current == 0) {
            return changed;
        }
        current = next_current;
    }
}

bool erase_one_generic_syntax_error(std::vector<CompilerMessage>& messages) {
    for (std::size_t first = 0; first != messages.size(); ++first) {
        for (std::size_t second = 0; second != messages.size(); ++second) {
            if (first == second) {
                continue;
            }
            if (messages[first].file != messages[second].file) {
                continue;
            }
            if (messages[first].code != CompilerMessageCode::syntax_error || messages[second].code != CompilerMessageCode::syntax_error_with_text) {
                continue;
            }
            erase_message(messages, first);
            return true;
        }
    }
    return false;
}

void order_by_line(std::vector<CompilerMessage>& messages) {
    auto const count = messages.size();
    for (std::size_t index = 0; index != count - 1; ++index) {
        auto smallest = index;
        for (auto candidate = index + 1; candidate < count; ++candidate) {
            if (messages[candidate].file != messages[smallest].file) {
                continue;
            }
            if (messages[candidate].location.line < messages[smallest].location.line) {
                smallest = candidate;
            }
        }
        if (smallest != index) {
            swap_messages(messages[smallest], messages[index]);
        }
    }
}
}

void Compiler::sort_messages() {
    while (messages.size() > 1) {
        if (!erase_duplicates(messages)) {
            break;
        }
    }
    while (erase_one_generic_syntax_error(messages)) {
    }
    if (messages.size() > 1) {
        order_by_line(messages);
    }
}

namespace {
enum class MessageKind {
    argument,
    constant,
    formatted_constant,
    class_not_found,
    limit,
    resource_hint,
};

struct MessageFormat {
    MessageKind kind;
    char const* text;
};

constexpr std::array MESSAGE_FORMATS = {
    MessageFormat{MessageKind::argument, "Internal error: %s"},
    MessageFormat{MessageKind::argument, "Internal warning: %s"},
    MessageFormat{MessageKind::argument, "'%s' is a currently not implemented reserved keyword"},
    MessageFormat{MessageKind::argument, "Language feature not implemented yet: %s"},
    MessageFormat{MessageKind::argument, "Unsupported language feature: '%s'"},
    MessageFormat{MessageKind::argument, "File not found: %s"},
    MessageFormat{MessageKind::class_not_found, "Class not found: %s"},
    MessageFormat{MessageKind::argument, "Cannot open file: %s"},
    MessageFormat{MessageKind::constant, "Syntax error"},
    MessageFormat{MessageKind::argument, "Syntax error: %s"},
    MessageFormat{MessageKind::constant, "Multiple class definitions per file not allowed"},
    MessageFormat{MessageKind::argument, "Invalid File Extension '%s'"},
    MessageFormat{MessageKind::argument, "Invalid class name or package: %s"},
    MessageFormat{MessageKind::argument, "Type not allowed: %s"},
    MessageFormat{MessageKind::argument, "%s is already defined"},
    MessageFormat{MessageKind::argument, "Unknown symbol '%s'"},
    MessageFormat{MessageKind::argument, "Member and method with same identifier '%s'"},
    MessageFormat{MessageKind::argument, "Incompatible types: %s"},
    MessageFormat{MessageKind::argument, "Possible loss of precision: %s"},
    MessageFormat{MessageKind::constant, "Unknown error"},
    MessageFormat{MessageKind::argument, "Unknown type: %s"},
    MessageFormat{MessageKind::argument, "Constant too large: %s"},
    MessageFormat{MessageKind::argument, "Constant too small: %s"},
    MessageFormat{MessageKind::argument, "Missing return: %s"},
    MessageFormat{MessageKind::argument, "Not a valid method: %s"},
    MessageFormat{MessageKind::argument, "Cannot apply: %s"},
    MessageFormat{MessageKind::constant, "Break outside loop and switch"},
    MessageFormat{MessageKind::constant, "Continue outside of loop"},
    MessageFormat{MessageKind::constant, "Unreachable statement"},
    MessageFormat{MessageKind::constant, "Unreachable case or default label"},
    MessageFormat{MessageKind::constant, "default label not inside switch"},
    MessageFormat{MessageKind::constant, "case label not inside switch"},
    MessageFormat{MessageKind::constant, "Constant expression required"},
    MessageFormat{MessageKind::constant, "Multiple default labels"},
    MessageFormat{MessageKind::argument, "Multiple case constants with the same value: %s"},
    MessageFormat{MessageKind::constant, "Division by 0 in constant expression"},
    MessageFormat{MessageKind::argument, "Invalid unicode escape sequence: %s"},
    MessageFormat{MessageKind::argument, "Invalid escape sequence: %s"},
    MessageFormat{MessageKind::argument, "Ambigious call of a method: %s"},
    MessageFormat{MessageKind::argument, "Ambigious call of a constructor: %s"},
    MessageFormat{MessageKind::argument, "Variable %s might not be initialized"},
    MessageFormat{MessageKind::argument, "Variable %s might already be initialized"},
    MessageFormat{MessageKind::argument, "Variable %s might be initialized in loop"},
    MessageFormat{MessageKind::argument, "Repeated modifier: %s"},
    MessageFormat{MessageKind::argument, "Not allowed modifier: %s"},
    MessageFormat{MessageKind::argument, "Invalid combination of modifiers: %s"},
    MessageFormat{MessageKind::argument, "Invalid forward reference to %s"},
    MessageFormat{MessageKind::limit, "Class too large"},
    MessageFormat{MessageKind::limit, "Method too large"},
    MessageFormat{MessageKind::limit, "Code too large"},
    MessageFormat{MessageKind::constant, "Too many local variables"},
    MessageFormat{MessageKind::argument, "%s cannot be dereferenced"},
    MessageFormat{MessageKind::constant, "Not a statement"},
    MessageFormat{MessageKind::argument, "Trying to access a non static variable from a static context: %s"},
    MessageFormat{MessageKind::argument, "Trying to access a non static method from a static context: %s"},
    MessageFormat{MessageKind::argument, "Abstract method %s cannot be accessed directly"},
    MessageFormat{MessageKind::argument, "Not a class: %s"},
    MessageFormat{MessageKind::argument, "Not a package: %s"},
    MessageFormat{MessageKind::argument, "Method has name of constructor: %s"},
    MessageFormat{MessageKind::argument, "Method looks like constructor but has wrong name: %s"},
    MessageFormat{MessageKind::argument, "Unknown method: %s"},
    MessageFormat{MessageKind::argument, "Unknown constructor: %s"},
    MessageFormat{MessageKind::argument, "Cannot access private method from outside class: %s"},
    MessageFormat{MessageKind::argument, "Cannot access private constructor from outside class: %s"},
    MessageFormat{MessageKind::argument, "Cannot access private field from outside class: %s"},
    MessageFormat{MessageKind::constant, "Missing array dimension"},
    MessageFormat{MessageKind::argument, "Cannot change value of final variable: %s"},
    MessageFormat{MessageKind::constant, "Too many array dimensions"},
    MessageFormat{MessageKind::argument, "Cannot access non public class from outside package: %s"},
    MessageFormat{MessageKind::argument, "Cannot access non public constructor from outside package: %s"},
    MessageFormat{MessageKind::argument, "Cannot access non public method from outside package: %s"},
    MessageFormat{MessageKind::argument, "Cannot access non public field from outside package: %s"},
    MessageFormat{MessageKind::argument, "Cannot extend final class: %s"},
    MessageFormat{MessageKind::argument, "Cyclic class hierarchy: %s"},
    MessageFormat{MessageKind::argument, "No default constructor available: %s"},
    MessageFormat{MessageKind::argument, "Cannot access protected field from outside sub class: %s"},
    MessageFormat{MessageKind::argument, "Cannot access protected constructor from outside sub class: %s"},
    MessageFormat{MessageKind::argument, "Cannot access protected method from outside sub class: %s"},
    MessageFormat{MessageKind::argument, "Cannot override method because of incompatible return type: %s"},
    MessageFormat{MessageKind::argument, "Cannot override final method: %s"},
    MessageFormat{MessageKind::argument, "Cannot override method because of weaker access: %s"},
    MessageFormat{MessageKind::argument, "Cannot override non-static method with static access: %s"},
    MessageFormat{MessageKind::argument, "Cannot override static method with non-static access: %s"},
    MessageFormat{MessageKind::argument, "Method body not allowed in native method: %s"},
    MessageFormat{MessageKind::constant, "Native constructor not allowed"},
    MessageFormat{MessageKind::constant, "Constructor call 'this' only allowed in constructors"},
    MessageFormat{MessageKind::constant, "Constructor call 'this' must be first statement"},
    MessageFormat{MessageKind::constant, "Constructor call 'super' only allowed in constructors"},
    MessageFormat{MessageKind::constant, "Constructor call 'super' must be first statement"},
    MessageFormat{MessageKind::constant, "Cannot reference this before super constructor was called"},
    MessageFormat{MessageKind::constant, "'super' cannot be used within class nlvm.lang.Object, which has no base class"},
    MessageFormat{MessageKind::constant, "Cannot instantiate abstract class/interface"},
    MessageFormat{MessageKind::constant, "Missing method body at non abstract method"},
    MessageFormat{MessageKind::constant, "Abstract method has body"},
    MessageFormat{MessageKind::argument, "Class is not abstract because an abstract method was declared: %s"},
    MessageFormat{MessageKind::argument, "An abstract method from a base class or interface is not implemented: %s"},
    MessageFormat{MessageKind::constant, "Method without result type looks like constructor. Constructors are not allowed in interfaces"},
    MessageFormat{MessageKind::argument, "Interface after 'extends' expected: %s"},
    MessageFormat{MessageKind::argument, "Class expected: %s"},
    MessageFormat{MessageKind::formatted_constant, "'implements' is illegal in interface"},
    MessageFormat{MessageKind::argument, "Same interface specified twice: %s"},
    MessageFormat{MessageKind::argument, "Interface after 'implements' expected: %s"},
    MessageFormat{MessageKind::constant, "initializers not allowed in interfaces"},
    MessageFormat{MessageKind::constant, "return outside method"},
    MessageFormat{MessageKind::argument, "Deprecated method used: %s"},
    MessageFormat{MessageKind::argument, "Doc comment param %s is unknown"},
    MessageFormat{MessageKind::resource_hint, "Argument should be static final constant String in order for the package mananger to be able to detect required resource files"},
    MessageFormat{MessageKind::argument, "Error in base class %s"},
    MessageFormat{MessageKind::constant, "Nested too deeply"},
};
}

void Compiler::report_messages(JobState& job, FilePath const& base_directory) {
    FilePath relative_path;
    std::string text;
    std::string output;
    std::string location_text;
    std::string path_text;
    std::int32_t error_count = 0;
    std::int32_t warning_count = 0;
    auto class_not_found_warning = false;
    auto class_not_found_error = false;
    for (auto const& message : messages) {
        if (suppress_warnings && message.is_warning) {
            continue;
        }
        text.clear();
        auto const* const argument = message.text.c_str();
        auto const index = static_cast<std::uint32_t>(message.code) - 1;
        if (index >= MESSAGE_FORMATS.size()) {
            text.assign("Unknown error");
        } else {
            auto const& format = MESSAGE_FORMATS[index];
            switch (format.kind) {
            case MessageKind::argument:
                format_text(text, format.text, argument);
                break;
            case MessageKind::constant:
                text.assign(format.text);
                break;
            case MessageKind::formatted_constant:
                format_text(text, format.text);
                break;
            case MessageKind::class_not_found:
                format_text(text, format.text, argument);
                class_not_found_warning = message.is_warning || class_not_found_warning;
                class_not_found_error = !message.is_warning || class_not_found_error;
                break;
            case MessageKind::limit:
                text.assign(format.text);
                if (argument != nullptr && *argument != 0) {
                    text.append(": ");
                    text.append(argument);
                }
                break;
            case MessageKind::resource_hint:
                if (report_resource_hints) {
                    text.assign(format.text);
                }
                break;
            }
        }
        if (text.empty()) {
            continue;
        }
        output.clear();
        output.append(!message.is_warning ? "Error" : "Warning");
        if (message.file.empty()) {
            output.append(": ");
        } else {
            FilePath file;
            file.text = message.file;
            if (message.file[0] != '/' || !file.make_relative(base_directory, relative_path, true)) {
                relative_path.assign(file);
            }
            output.append(" in File '");
            path_text.clear();
            relative_path.get_text(path_text);
            output.append(path_text.data(), path_text.size());
            if (message.location.line == 0) {
                output.append("': ");
            } else {
                if (message.location.column == 0) {
                    format_text(location_text, "' in Line %d: ", message.location.line);
                } else {
                    format_text(location_text, "' in Line %d, Column %d: ", message.location.line, message.location.column);
                }
                output.append(location_text.data(), location_text.size());
            }
        }
        output.append(text.data(), text.size());
        if (message.is_warning) {
            add_job_warning_formatted(job, "%s", output.c_str());
            ++warning_count;
        } else {
            job.add_error(output.c_str());
            ++error_count;
        }
    }
    if (error_count != 0 || warning_count != 0) {
        format_text(output, "...%d error(s), %d warning(s)", error_count, warning_count);
        if (error_count != 0) {
            job.add_error(output.c_str());
        } else {
            add_job_warning_formatted(job, "%s", output.c_str());
        }
    }
    if (!class_not_found_warning && !class_not_found_error) {
        return;
    }
    output.clear();
    if (import_roots.size() > 1) {
        auto const listed = import_roots.size() - 1;
        output.append("Searched ClassPath");
        output.append(listed > 1 ? "s:\n" : ":\n");
        for (std::size_t root = 0; root < listed; ++root) {
            output.append("\t");
            path_text.clear();
            import_roots[root].path.get_text(path_text);
            output.append(path_text.data(), path_text.size());
            output.append("\n");
        }
    }
    if (output.empty()) {
        return;
    }
    if (class_not_found_error) {
        log_error("%s", output.c_str());
    } else {
        log_warning("%s", output.c_str());
    }
}

void Compiler::clear_messages() {
    messages.clear();
}

bool Compiler::has_errors() const {
    for (auto const& message : messages) {
        if (!message.is_warning) {
            return true;
        }
    }
    return false;
}

namespace {
struct PrimitiveTypeName {
    std::size_t name_index;
    NameView* Compiler::* type_name;
};

constexpr std::array PRIMITIVE_TYPE_NAMES = {
    PrimitiveTypeName{0, &Compiler::void_type_name},  PrimitiveTypeName{1, &Compiler::int_type_name},
    PrimitiveTypeName{2, &Compiler::boolean_type_name}, PrimitiveTypeName{5, &Compiler::float_type_name},
    PrimitiveTypeName{6, &Compiler::double_type_name}, PrimitiveTypeName{7, &Compiler::char_type_name},
    PrimitiveTypeName{3, &Compiler::byte_type_name},  PrimitiveTypeName{4, &Compiler::short_type_name},
    PrimitiveTypeName{8, &Compiler::long_type_name},
};

constexpr std::uint32_t LOCAL_SLOT_LIMIT = 0x10000;

constexpr std::int32_t static_modifier = 0x8;

constexpr std::int32_t warnings_suppressed_modifier = 0x10000;
}

void Compiler::add_warning(CompilerMessageCode code, char const* text, SourceLocation const& location) {
    if (current_class != nullptr && (current_class->modifiers & warnings_suppressed_modifier) != 0) {
        return;
    }
    if (class_definition != nullptr && (class_definition->modifiers & warnings_suppressed_modifier) != 0) {
        return;
    }
    auto& message = messages.emplace_back();
    if (!file_stack.empty()) {
        message.file = file_stack.back();
    }
    message.code = code;
    if (text != nullptr) {
        message.text.assign(text);
    }
    message.location = location;
    message.is_warning = true;
}

void Compiler::add_error_for_name(CompilerMessageCode code, Symbol const* name, SourceLocation const& location) {
    char const* text = nullptr;
    if (name != nullptr) {
        text = name->name.c_str();
    }
    add_error(code, text, location);
}

std::int32_t Compiler::allocate_local_slot(SourceLocation const* location, TypeInfo const* type) {
    auto const words = type->type == TypeInfoType::descriptor && type->descriptor->name.size() == 1 &&
                               (type->descriptor->name[0] == 'D' || type->descriptor->name[0] == 'J')
                           ? 2
                           : 1;
    auto const slot = next_local_index;
    auto total = slot + words;
    if (static_cast<std::uint32_t>(total) >= LOCAL_SLOT_LIMIT) {
        add_error(CompilerMessageCode::too_many_local_variables, nullptr, *location);
        total = next_local_index + words;
    }
    next_local_index = total;
    if (current_code_block != nullptr && static_cast<std::uint32_t>(total) > static_cast<std::uint32_t>(current_code_block->max_local_words)) {
        current_code_block->max_local_words = total;
    }
    return slot;
}

bool Compiler::check_and_define_formal_parameter(SourceLocation const* location, FormalParameterDeclaration* parameter) {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "checkAndDefineFormalParameter: empty class def", *location);
        return false;
    }
    auto& variable = *parameter;
    auto& declaration = variable;
    auto& locals = class_definition->local_declarations;
    if (locals.find(declaration.name.get()) != nullptr) {
        add_error_for_name(CompilerMessageCode::already_defined, declaration.name.get(), *location);
        return false;
    }
    variable.local_slot = allocate_local_slot(location, &declaration.type_info);
    Declaration* const defined = &declaration;
    locals.insert(declaration.name.get(), &defined);
    return true;
}

ClassDeclaration* Compiler::load_class_declaration(std::string const& name) {
    ClassDeclaration* declaration = nullptr;
    FilePath class_path;
    ClassSourcePath state;
    if (!check_import_class(name, &class_path, &state)) {
        std::string dotted(name);
        slashes_to_dots(dotted);
        add_error(CompilerMessageCode::class_not_found, dotted.c_str(), SourceLocation{});
        return nullptr;
    }
    auto const count_errors = [this] {
        std::size_t errors = 0;
        for (auto const& message : messages) {
            errors += message.is_warning ? 0 : 1;
        }
        return errors;
    };
    auto const errors_before = count_errors();
    file_stack.push_back(class_path.text);
    declaration = parse_class_file(&class_path, name, &state);
    if (declaration != nullptr) {
        if (current_class != nullptr) {
            add_internal_error("parseClassAndDeclare: recursive class decl", SourceLocation{});
            return nullptr;
        }
        current_class = declaration;
        auto* const symbol = intern_string(name);
        class_declarations.insert(symbol, &declaration);
        if (count_errors() == errors_before) {
            declaration->check(this);
        }
        current_class = nullptr;
    }
    file_stack.pop_back();
    return declaration;
}

bool Compiler::check_get_package_type(SourceLocation const* location, Symbol* name, TypeInfo* type) {
    auto* const declaration = current_class != nullptr ? current_class : class_definition;
    if (declaration == nullptr) {
        add_internal_error("checkAndGetTypeInfoForTypeSymbol: empty class decl/def", *location);
        return false;
    }
    auto* const imports = declaration->imports;
    auto* const package = declaration->package_name.get();
    for (auto const& primitive : PRIMITIVE_TYPE_NAMES) {
        if (same_name(name, primitive_names[primitive.name_index])) {
            type->set_descriptor(this->*primitive.type_name);
            return true;
        }
    }
    FilePath candidate;
    std::string package_text;
    auto* qualified = name;
    if (!package->name.empty()) {
        package_text = package->name;
        dots_to_slashes(package_text);
        package_text.push_back('/');
        package_text.append(name->name);
        qualified = intern_string(package_text);
    }
    NameView* slash_candidate = name;
    if (!package->name.empty() && name->name.find('/', 0) == std::string::npos) {
        slash_candidate = nullptr;
    }
    auto const resolve_known_class = [this, type](Symbol* symbol) {
        if (auto* const known = class_declarations.find(symbol)) {
            type->assign((*known)->type_info);
            return true;
        }
        if (auto* const known = class_types.find(symbol)) {
            type->assign(*known);
            return true;
        }
        return false;
    };
    if (resolve_known_class(qualified)) {
        return true;
    }
    {
        ClassSourcePath state;
        if (check_import_class(qualified->name, &candidate, &state)) {
            type->set_class_name(qualified);
            class_types.insert(qualified, type);
            return true;
        }
    }
    auto found = false;
    for (auto* statement = imports; statement != nullptr && !found; statement = statement->next_import) {
        if (!statement->qualify_class_name(name, &package_text)) {
            continue;
        }
        auto* const imported = intern_string(package_text);
        if (resolve_known_class(imported)) {
            return true;
        }
        ClassSourcePath state;
        if (check_import_class(imported->name, &candidate, &state)) {
            type->set_class_name(imported);
            class_types.insert(imported, type);
            found = true;
        }
    }
    if (slash_candidate != nullptr && !found && slash_candidate != qualified) {
        if (resolve_known_class(slash_candidate)) {
            return true;
        }
        for (auto const& root : import_roots) {
            candidate.assign(root.path);
            candidate.append_component(slash_candidate->name.c_str());
            candidate.append(".nlvm");
            if (File::path_exists(candidate) && !File::path_is_directory(candidate)) {
                type->set_class_name(slash_candidate);
                class_types.insert(slash_candidate, type);
                return true;
            }
        }
    }
    if (found) {
        return true;
    }
    if (auto* const known = package_types.find(qualified)) {
        type->assign(*known);
        return true;
    }
    auto const resolve_package = [this, type](Symbol* symbol) {
        auto& cache = import_caches[0];
        auto const cached = cache.find(symbol->name);
        auto exists = false;
        if (cached != cache.end()) {
            exists = cached->second;
        } else {
            FilePath package_path;
            package_path.text = symbol->name;
            for (auto const& root : import_roots) {
                if (find_import_package(&root, &package_path, ImportCheck::directory_exists)) {
                    exists = true;
                    break;
                }
            }
            cache.emplace(symbol->name, exists);
        }
        if (!exists) {
            return false;
        }
        type->set_package_name(symbol);
        package_types.insert(symbol, type);
        return true;
    };
    if (resolve_package(qualified)) {
        return true;
    }
    if (qualified != name) {
        if (auto* const known = package_types.find(name)) {
            type->assign(*known);
            return true;
        }
        if (resolve_package(name)) {
            return true;
        }
    }
    std::string dotted(name->name);
    slashes_to_dots(dotted);
    add_error(CompilerMessageCode::unknown_type, dotted.c_str(), *location);
    return false;
}

ClassDeclaration* Compiler::parse_class_file(FilePath const* class_path, std::string const& name, ClassSourcePath const* state) {
    ParserContext context;
    context.compiler = this;
    ClassDeclaration* declaration = nullptr;
    if (context.open_source(*class_path, name, *state, latin1_sources)) {
        context.parse_source();
        declaration = context.release_result();
        context.compiler = nullptr;
        if (declaration != nullptr) {
            declaration->set_type_from_class_name(this);
        }
    } else {
        context.compiler = nullptr;
    }
    return declaration;
}

bool Compiler::check_import_directory(FilePath* checked, FilePath* target, FilePath* component) {
    auto const cached = import_directories.find(target->text);
    if (cached != import_directories.end()) {
        return cached->second;
    }
    auto exists = false;
    auto found = find_files(*checked, "*", false);
    while (found.get() != nullptr) {
        if (found->type == FileFindType::directory && found->name == component->text) {
            exists = true;
            break;
        }
        found = found->get_next();
    }
    import_directories.emplace(target->text, exists);
    return exists;
}

bool Compiler::find_class_in_root(ClassSourcePath const* root, std::string const& class_name, FilePath* class_path) {
    FilePath checked;
    FilePath target;
    auto const reserved = class_name.size() + root->path.text.size() + 1;
    checked.text.reserve(reserved);
    target.text.reserve(reserved);
    checked.assign(root->path);
    target.assign(checked);
    FilePath component;
    FilePath class_file;
    class_file.text.reserve(class_name.size() + 5);
    class_file.assign_string(class_name);
    class_file.append(".nlvm");
    auto const count = class_file.component_count();
    for (std::int32_t index = 0; index < count; ++index) {
        class_file.get_components(index, 1, component.text);
        if (index == count - 1) {
            auto found = find_files(checked, "*.nlvm", false);
            for (;;) {
                if (found.get() == nullptr) {
                    return false;
                }
                if (found->type == FileFindType::file && found->name == component.text) {
                    break;
                }
                found = found->get_next();
            }
            checked.append_path(component);
            continue;
        }
        target.append_path(component);
        if (!check_import_directory(&checked, &target, &component)) {
            return false;
        }
        checked.append_path(component);
    }
    class_path->swap(checked);
    return true;
}

bool Compiler::find_import_package(ClassSourcePath const* root, FilePath const* package_path, ImportCheck kind) {
    FilePath checked;
    FilePath target;
    auto const reserved = package_path->text.size() + root->path.text.size() + 1;
    checked.text.reserve(reserved);
    target.text.reserve(reserved);
    checked.assign(root->path);
    target.assign(checked);
    FilePath component;
    FilePath const components(package_path->text);
    auto const count = components.component_count();
    for (std::int32_t index = 0; index < count; ++index) {
        components.get_components(index, 1, component.text);
        target.append_path(component);
        if (!check_import_directory(&checked, &target, &component)) {
            return false;
        }
        checked.append_path(component);
    }
    if (kind == ImportCheck::directory_exists) {
        return true;
    }
    auto found = find_files(checked, "*.nlvm", false);
    while (found.get() != nullptr) {
        if (found->type == FileFindType::file) {
            return true;
        }
        found = found->get_next();
    }
    return false;
}

bool Compiler::check_import_class(std::string const& class_name, FilePath* class_path, ClassSourcePath* state) {
    auto const cached = imported_classes.find(class_name);
    if (cached != imported_classes.end()) {
        if (!cached->second.found) {
            return false;
        }
        class_path->assign(cached->second.path);
        state->path.assign(cached->second.state.path);
        state->is_class_root = cached->second.state.is_class_root;
        return true;
    }
    FilePath found_path;
    for (auto const& root : import_roots) {
        if (!find_class_in_root(&root, class_name, &found_path)) {
            continue;
        }
        class_path->swap(found_path);
        state->path.assign(root.path);
        state->is_class_root = root.is_class_root;
        ImportedClassCacheEntry entry;
        entry.path = *class_path;
        entry.state = *state;
        entry.found = true;
        imported_classes.emplace(class_name, entry);
        return true;
    }
    ImportedClassCacheEntry entry;
    imported_classes.emplace(class_name, entry);
    return false;
}

bool Compiler::check_and_define_local_variable(SourceLocation const* location, LocalVariableDeclaration* variable) {
    if (class_definition == nullptr) {
        add_internal_error("checkAndDefineLocalVariable: empty class def", *location);
        return false;
    }
    auto& scopes = class_definition->scopes;
    if (scopes.empty()) {
        add_internal_error("no local frame", *location);
        return false;
    }
    if (current_code_block == nullptr) {
        add_internal_error("no current code block or method", *location);
        return false;
    }
    auto& declaration = *variable;
    if (class_definition->local_declarations.find(declaration.name.get()) != nullptr) {
        add_error_for_name(CompilerMessageCode::already_defined, declaration.name.get(), *location);
        return false;
    }
    for (auto scope = scopes.end(); scope != scopes.begin();) {
        --scope;
        if ((*scope)->find(declaration.name.get()) != nullptr) {
            add_error_for_name(CompilerMessageCode::already_defined, declaration.name.get(), *location);
            return false;
        }
    }
    auto* const innermost = scopes.back().get();
    variable->local_slot = allocate_local_slot(location, &declaration.type_info);
    Declaration* const defined = &declaration;
    innermost->insert(declaration.name.get(), &defined);
    return true;
}

ClassFile* Compiler::query_compiling_class() {
    if (class_definition == nullptr) {
        add_internal_error("queryCompilingClass: empty class def", SourceLocation{});
        return nullptr;
    }
    return class_definition->query_class_file();
}

bool Compiler::check_import_package(FilePath const* package_path, ImportCheck kind) {
    auto& cache = import_caches[static_cast<std::size_t>(kind)];
    auto const found = cache.find(package_path->text);
    if (found != cache.end()) {
        return found->second;
    }
    for (auto const& root : import_roots) {
        if (find_import_package(&root, package_path, kind)) {
            cache.emplace(package_path->text, true);
            return true;
        }
    }
    cache.emplace(package_path->text, false);
    return false;
}

void Compiler::enter_method_scope() {
    if (flow_objects.begin() != flow_objects.end() || registered_flow_objects.begin() != registered_flow_objects.end()) {
        add_error(CompilerMessageCode::internal_error, "flow stack not empty", SourceLocation{});
    }
    flow_objects.clear();
    registered_flow_objects.clear();
}

void Compiler::leave_method_scope() {
    flow_objects.clear();
    registered_flow_objects.clear();
}

void Compiler::push_flow_scope() {
    flow_objects.push_back(nullptr);
}

void Compiler::pop_flow_scope() {
    while (!flow_objects.empty()) {
        auto* const object = flow_objects.back();
        flow_objects.pop_back();
        if (object == nullptr) {
            return;
        }
    }
    add_internal_error("no flow marker", SourceLocation{});
}

void Compiler::push_registered_flow_scope() {
    registered_flow_objects.push_back(nullptr);
}

void Compiler::pop_registered_flow_scope() {
    while (!registered_flow_objects.empty()) {
        auto* const object = registered_flow_objects.back();
        registered_flow_objects.pop_back();
        if (object == nullptr) {
            return;
        }
    }
    add_internal_error("no flow marker", SourceLocation{});
}

bool Compiler::is_in_method() const {
    if (current_code_block == nullptr) {
        return false;
    }
    return dynamic_cast<MethodDeclaration const*>(current_code_block) != nullptr;
}

TypeInfo const* Compiler::return_type() const {
    return &current_code_block->return_type_info;
}

void Compiler::push_local_frame_definition() {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "pushLocalFrameDefinition: empty class def", SourceLocation{});
        return;
    }
    class_definition->scopes.push_back(std::make_unique<DeclarationScope>(next_local_index));
}

void Compiler::pop_local_frame_definition() {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "popLocalFrameDefinition: empty class def", SourceLocation{});
        return;
    }
    if (class_definition->scopes.empty()) {
        add_error(CompilerMessageCode::internal_error, "no local frame", SourceLocation{});
        return;
    }
    next_local_index = class_definition->scopes.back()->first_local_index;
    class_definition->scopes.pop_back();
}

void Compiler::declare_method_parameters(CodeBlockDeclaration* code_block) {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "initCodeBlockFrameDefinition: empty class def", SourceLocation{});
        return;
    }
    current_code_block = code_block;
    if ((code_block->modifiers & static_modifier) == 0) {
        next_local_index = 1;
        code_block->max_local_words = 1;
    }
    push_local_frame_definition();
}

void Compiler::leave_method_locals() {
    if (class_definition == nullptr) {
        add_error(CompilerMessageCode::internal_error, "deinitCodeBlockFrameDefinition: empty class def", SourceLocation{});
        return;
    }
    pop_local_frame_definition();
    class_definition->local_declarations.map.clear();
    next_local_index = 0;
    current_code_block = nullptr;
}

void Compiler::push_file(std::string const& path) {
    file_stack.push_back(path);
}

void Compiler::pop_file() {
    ASSERT(!file_stack.empty());
    file_stack.pop_back();
}

TypeInfoResult Compiler::generate_array_class_type() {
    TypeInfoResult result;
    result.info.set_class_name(array_class_name);
    return result;
}

namespace {
struct OperandPromotion {
    std::optional<NumericConversion> left;
    std::optional<NumericConversion> right;
};

constexpr std::array<std::array<OperandPromotion, 7>, 7> OPERAND_PROMOTIONS = {{
    {{{NumericConversion::byte_to_int, NumericConversion::byte_to_int}, {NumericConversion::byte_to_int, NumericConversion::char_to_int}, {NumericConversion::byte_to_double, std::nullopt}, {NumericConversion::byte_to_float, std::nullopt}, {NumericConversion::byte_to_int, std::nullopt}, {NumericConversion::byte_to_long, std::nullopt}, {NumericConversion::byte_to_int, NumericConversion::short_to_int}}},
    {{{NumericConversion::char_to_int, NumericConversion::byte_to_int}, {NumericConversion::char_to_int, NumericConversion::char_to_int}, {NumericConversion::char_to_double, std::nullopt}, {NumericConversion::char_to_float, std::nullopt}, {NumericConversion::char_to_int, std::nullopt}, {NumericConversion::char_to_long, std::nullopt}, {NumericConversion::char_to_int, NumericConversion::short_to_int}}},
    {{{std::nullopt, NumericConversion::byte_to_double}, {std::nullopt, NumericConversion::char_to_double}, {std::nullopt, std::nullopt}, {std::nullopt, NumericConversion::float_to_double}, {std::nullopt, NumericConversion::int_to_double}, {std::nullopt, NumericConversion::long_to_double}, {std::nullopt, NumericConversion::short_to_double}}},
    {{{std::nullopt, NumericConversion::byte_to_float}, {std::nullopt, NumericConversion::char_to_float}, {NumericConversion::float_to_double, std::nullopt}, {std::nullopt, std::nullopt}, {std::nullopt, NumericConversion::int_to_float}, {std::nullopt, NumericConversion::long_to_float}, {std::nullopt, NumericConversion::short_to_float}}},
    {{{std::nullopt, NumericConversion::byte_to_int}, {std::nullopt, NumericConversion::char_to_int}, {NumericConversion::int_to_double, std::nullopt}, {NumericConversion::int_to_float, std::nullopt}, {std::nullopt, std::nullopt}, {NumericConversion::int_to_long, std::nullopt}, {std::nullopt, NumericConversion::short_to_int}}},
    {{{std::nullopt, NumericConversion::byte_to_long}, {std::nullopt, NumericConversion::char_to_long}, {NumericConversion::long_to_double, std::nullopt}, {NumericConversion::long_to_float, std::nullopt}, {std::nullopt, NumericConversion::int_to_long}, {std::nullopt, std::nullopt}, {std::nullopt, NumericConversion::short_to_long}}},
    {{{NumericConversion::short_to_int, NumericConversion::byte_to_int}, {NumericConversion::short_to_int, NumericConversion::char_to_int}, {NumericConversion::short_to_double, std::nullopt}, {NumericConversion::short_to_float, std::nullopt}, {NumericConversion::short_to_int, std::nullopt}, {NumericConversion::short_to_long, std::nullopt}, {NumericConversion::short_to_int, NumericConversion::short_to_int}}},
}};
}

std::int32_t Compiler::promotion_index(TypeInfo const& type) {
    if (type.type != TypeInfoType::descriptor) {
        return -1;
    }
    auto const& descriptor = type.descriptor->name;
    if (descriptor.size() != 1) {
        return -1;
    }
    switch (descriptor[0]) {
    case 'B':
        return 0;
    case 'C':
        return 1;
    case 'D':
        return 2;
    case 'F':
        return 3;
    case 'I':
        return 4;
    case 'J':
        return 5;
    case 'S':
        return 6;
    default:
        return -1;
    }
}

InternalTypeCastExpressionView* Compiler::create_promotion_cast(SourceLocation const* location, ExpressionView* operand, NumericConversion conversion) {
    return create_object<InternalTypeCastExpressionView>(*location, operand, conversion);
}

ReferenceCastExpressionView* Compiler::create_reference_cast(SourceLocation const* location, ExpressionView* operand, TypeInfo const& type,
                                                             bool is_explicit_cast) {
    return create_object<ReferenceCastExpressionView>(*location, operand, type, is_explicit_cast);
}

bool Compiler::check_cast_expression(ExpressionView* cast, ExpressionView** slot) {
    *slot = cast;
    return cast->check_rvalue(this);
}

bool Compiler::promote_binary_operands(SourceLocation const* location, ExpressionView** left_slot, ExpressionView** right_slot) {
    auto* const left = *left_slot;
    auto* const right = *right_slot;
    auto const left_index = promotion_index(left->value_type);
    auto const right_index = left_index < 0 ? -1 : promotion_index(right->value_type);
    if (left_index < 0 || right_index < 0) {
        add_type_mismatch_error(left->value_type, right->value_type, *location);
        return false;
    }
    auto const promotion = OPERAND_PROMOTIONS[left_index][right_index];
    if (!promotion.left && !promotion.right) {
        return true;
    }
    if (!promotion.right) {
        return check_cast_expression(create_promotion_cast(location, left, *promotion.left), left_slot);
    }
    if (!promotion.left) {
        return check_cast_expression(create_promotion_cast(location, right, *promotion.right), right_slot);
    }
    check_cast_expression(create_promotion_cast(location, left, *promotion.left), left_slot);
    check_cast_expression(create_promotion_cast(location, right, *promotion.right), right_slot);
    return true;
}

Compiler::ConversionPlan Compiler::direct_conversion(NumericConversion conversion) {
    return {ConversionKind::direct, conversion};
}

Compiler::ConversionPlan Compiler::checked_conversion(NumericConversion conversion) {
    return {ConversionKind::checked_constant, conversion};
}

Compiler::ConversionPlan Compiler::cast_required_conversion() {
    return {ConversionKind::cast_required, NumericConversion::byte_to_int};
}

Compiler::ConversionPlan Compiler::plan_conversion(char target, char source) {
    switch (target) {
    case 'I':
        switch (source) {
        case 'B':
            return direct_conversion(NumericConversion::byte_to_int);
        case 'C':
            return direct_conversion(NumericConversion::char_to_int);
        case 'S':
            return direct_conversion(NumericConversion::short_to_int);
        case 'D':
        case 'F':
        case 'J':
            return cast_required_conversion();
        default:
            return {};
        }
    case 'S':
        switch (source) {
        case 'B':
            return direct_conversion(NumericConversion::byte_to_short);
        case 'C':
            return checked_conversion(NumericConversion::char_to_short);
        case 'I':
            return checked_conversion(NumericConversion::int_to_short);
        case 'D':
        case 'F':
        case 'J':
            return cast_required_conversion();
        default:
            return {};
        }
    case 'B':
        switch (source) {
        case 'C':
            return checked_conversion(NumericConversion::char_to_byte);
        case 'I':
            return checked_conversion(NumericConversion::int_to_byte);
        case 'S':
            return checked_conversion(NumericConversion::short_to_byte);
        case 'D':
        case 'F':
        case 'J':
            return cast_required_conversion();
        default:
            return {};
        }
    case 'C':
        switch (source) {
        case 'B':
            return checked_conversion(NumericConversion::byte_to_char);
        case 'I':
            return checked_conversion(NumericConversion::int_to_char);
        case 'S':
            return checked_conversion(NumericConversion::short_to_char);
        case 'D':
        case 'F':
        case 'J':
            return cast_required_conversion();
        default:
            return {};
        }
    case 'J':
        switch (source) {
        case 'B':
            return direct_conversion(NumericConversion::byte_to_long);
        case 'C':
            return direct_conversion(NumericConversion::char_to_long);
        case 'I':
            return direct_conversion(NumericConversion::int_to_long);
        case 'S':
            return direct_conversion(NumericConversion::short_to_long);
        case 'D':
        case 'F':
            return cast_required_conversion();
        default:
            return {};
        }
    case 'D':
        switch (source) {
        case 'B':
            return direct_conversion(NumericConversion::byte_to_double);
        case 'C':
            return direct_conversion(NumericConversion::char_to_double);
        case 'F':
            return direct_conversion(NumericConversion::float_to_double);
        case 'I':
            return direct_conversion(NumericConversion::int_to_double);
        case 'S':
            return direct_conversion(NumericConversion::short_to_double);
        case 'J':
            return direct_conversion(NumericConversion::long_to_double);
        default:
            return {};
        }
    case 'F':
        switch (source) {
        case 'B':
            return direct_conversion(NumericConversion::byte_to_float);
        case 'C':
            return direct_conversion(NumericConversion::char_to_float);
        case 'I':
            return direct_conversion(NumericConversion::int_to_float);
        case 'S':
            return direct_conversion(NumericConversion::short_to_float);
        case 'J':
            return direct_conversion(NumericConversion::long_to_float);
        case 'D':
            return cast_required_conversion();
        default:
            return {};
        }
    default:
        return {};
    }
}

bool Compiler::convert_for_assignment(SourceLocation const* location, ExpressionView** value, TypeInfo const* target_type) {
    if (class_definition == nullptr) {
        add_internal_error("Compiler::checkRValueCreateAutoConversion: empty class def", *location);
        return false;
    }
    auto* const expression = *value;
    auto const* const from = &expression->value_type;
    auto const mismatch = [&] {
        add_type_mismatch_error(*target_type, *from, *location);
        return false;
    };
    auto const cast_required = [&] {
        add_cast_required_error(*target_type, *from, *location);
        return false;
    };
    if (from->type != TypeInfoType::descriptor || target_type->type != TypeInfoType::descriptor) {
        return mismatch();
    }
    ConstantValue constant;
    auto const equal = from->equals(*target_type);
    bool from_is_descriptor = true;
    if (equal) {
        if (from->type != TypeInfoType::descriptor) {
            return true;
        }
        auto const& from_name = from->descriptor->name;
        if (from_name.size() != 1 || from_name[0] != 'V') {
            return true;
        }
    } else if (from->type != TypeInfoType::descriptor) {
        from_is_descriptor = false;
        if (target_type->type != TypeInfoType::descriptor) {
            return mismatch();
        }
    }
    if (from_is_descriptor && from->is_reference_type()) {
        if (target_type->type != TypeInfoType::descriptor) {
            return mismatch();
        }
        if (target_type->is_reference_type()) {
            auto* const cast = create_reference_cast(location, expression, *target_type, false);
            return check_cast_expression(cast, value);
        }
    }
    if (target_type->type != TypeInfoType::descriptor) {
        return mismatch();
    }
    auto const& target_name = target_type->descriptor->name;
    if (target_name.size() != 1) {
        return mismatch();
    }
    auto const target_character = target_name[0];
    auto const is_primitive_target = target_character == 'B' || target_character == 'C' || target_character == 'D' || target_character == 'F' ||
                                     target_character == 'I' || target_character == 'J' || target_character == 'S';
    if (!is_primitive_target || !from_is_descriptor) {
        return mismatch();
    }
    auto const& source_name = from->descriptor->name;
    if (source_name.size() != 1) {
        return mismatch();
    }
    auto const plan = plan_conversion(target_character, source_name[0]);
    if (plan.kind == ConversionKind::mismatch) {
        return mismatch();
    }
    if (plan.kind == ConversionKind::cast_required) {
        return cast_required();
    }
    if (plan.kind == ConversionKind::checked_constant) {
        if (!expression->checked) {
            return cast_required();
        }
        expression->compute_constant_value(this, &constant);
        if (!constant.number.fits(plan.conversion)) {
            return cast_required();
        }
    }
    auto* const cast = create_promotion_cast(location, expression, plan.conversion);
    return check_cast_expression(cast, value);
}

std::optional<Compiler::CastPlan> Compiler::cast_via_int(char source, NumericConversion last) {
    switch (source) {
    case 'D':
        return CastPlan{NumericConversion::double_to_int, last};
    case 'F':
        return CastPlan{NumericConversion::float_to_int, last};
    case 'J':
        return CastPlan{NumericConversion::long_to_int, last};
    default:
        return std::nullopt;
    }
}

std::optional<Compiler::CastPlan> Compiler::cast_directly(NumericConversion conversion) {
    return CastPlan{std::nullopt, conversion};
}

std::optional<Compiler::CastPlan> Compiler::plan_cast(char target, char source) {
    switch (target) {
    case 'I':
        switch (source) {
        case 'B':
            return cast_directly(NumericConversion::byte_to_int);
        case 'C':
            return cast_directly(NumericConversion::char_to_int);
        case 'D':
            return cast_directly(NumericConversion::double_to_int);
        case 'F':
            return cast_directly(NumericConversion::float_to_int);
        case 'J':
            return cast_directly(NumericConversion::long_to_int);
        case 'S':
            return cast_directly(NumericConversion::short_to_int);
        default:
            return std::nullopt;
        }
    case 'S':
        switch (source) {
        case 'B':
            return cast_directly(NumericConversion::byte_to_short);
        case 'C':
            return cast_directly(NumericConversion::char_to_short);
        case 'I':
            return cast_directly(NumericConversion::int_to_short);
        default:
            return cast_via_int(source, NumericConversion::int_to_short);
        }
    case 'B':
        switch (source) {
        case 'C':
            return cast_directly(NumericConversion::char_to_byte);
        case 'I':
            return cast_directly(NumericConversion::int_to_byte);
        case 'S':
            return cast_directly(NumericConversion::short_to_byte);
        default:
            return cast_via_int(source, NumericConversion::int_to_byte);
        }
    case 'C':
        switch (source) {
        case 'B':
            return cast_directly(NumericConversion::byte_to_char);
        case 'I':
            return cast_directly(NumericConversion::int_to_char);
        case 'S':
            return cast_directly(NumericConversion::short_to_char);
        default:
            return cast_via_int(source, NumericConversion::int_to_char);
        }
    case 'D':
        switch (source) {
        case 'B':
            return cast_directly(NumericConversion::byte_to_double);
        case 'C':
            return cast_directly(NumericConversion::char_to_double);
        case 'F':
            return cast_directly(NumericConversion::float_to_double);
        case 'I':
            return cast_directly(NumericConversion::int_to_double);
        case 'J':
            return cast_directly(NumericConversion::long_to_double);
        case 'S':
            return cast_directly(NumericConversion::short_to_double);
        default:
            return std::nullopt;
        }
    case 'F':
        switch (source) {
        case 'B':
            return cast_directly(NumericConversion::byte_to_float);
        case 'C':
            return cast_directly(NumericConversion::char_to_float);
        case 'D':
            return cast_directly(NumericConversion::double_to_float);
        case 'I':
            return cast_directly(NumericConversion::int_to_float);
        case 'J':
            return cast_directly(NumericConversion::long_to_float);
        case 'S':
            return cast_directly(NumericConversion::short_to_float);
        default:
            return std::nullopt;
        }
    case 'J':
        switch (source) {
        case 'B':
            return cast_directly(NumericConversion::byte_to_long);
        case 'C':
            return cast_directly(NumericConversion::char_to_long);
        case 'D':
            return cast_directly(NumericConversion::double_to_long);
        case 'F':
            return cast_directly(NumericConversion::float_to_long);
        case 'I':
            return cast_directly(NumericConversion::int_to_long);
        case 'S':
            return cast_directly(NumericConversion::short_to_long);
        default:
            return std::nullopt;
        }
    default:
        return std::nullopt;
    }
}

bool Compiler::convert_for_cast(SourceLocation const* location, ExpressionView** value, TypeInfo const* target_type) {
    auto* const expression = *value;
    auto const* const from = &expression->value_type;
    auto const mismatch = [&] {
        add_type_mismatch_error(*target_type, *from, *location);
        return false;
    };
    if (from->type != TypeInfoType::descriptor || target_type->type != TypeInfoType::descriptor) {
        return mismatch();
    }
    if (target_type->is_null_type()) {
        return mismatch();
    }
    auto const equal = from->equals(*target_type);
    bool from_is_descriptor = true;
    if (equal) {
        if (from->type != TypeInfoType::descriptor) {
            return true;
        }
        auto const& from_name = from->descriptor->name;
        if (from_name.size() != 1 || from_name[0] != 'V') {
            return true;
        }
    } else if (from->type != TypeInfoType::descriptor) {
        from_is_descriptor = false;
        if (target_type->type != TypeInfoType::descriptor) {
            return mismatch();
        }
    }
    if (from_is_descriptor && from->is_reference_type()) {
        if (target_type->type != TypeInfoType::descriptor) {
            return mismatch();
        }
        if (target_type->is_reference_type()) {
            auto* const cast = create_reference_cast(location, expression, *target_type, true);
            return check_cast_expression(cast, value);
        }
    }
    if (target_type->type != TypeInfoType::descriptor) {
        return mismatch();
    }
    auto const& target_name = target_type->descriptor->name;
    if (target_name.size() != 1 || !from_is_descriptor) {
        return mismatch();
    }
    auto const& source_name = from->descriptor->name;
    if (source_name.size() != 1) {
        return mismatch();
    }
    auto const plan = plan_cast(target_name[0], source_name[0]);
    if (!plan) {
        return mismatch();
    }
    auto* operand = expression;
    if (plan->via_int) {
        operand = create_promotion_cast(location, operand, *plan->via_int);
    }
    auto* const cast = create_promotion_cast(location, operand, plan->last);
    return check_cast_expression(cast, value);
}

bool Compiler::expand_binary_reference_operands(SourceLocation const* location, ExpressionView** left_slot, ExpressionView** right_slot) {
    if (class_definition == nullptr) {
        add_internal_error("Compiler::checkRValueBinaryReferenceTypeExpansion: empty class def", *location);
        return false;
    }
    auto* const left = *left_slot;
    auto* const right = *right_slot;
    auto* const left_type = &left->value_type;
    auto* const right_type = &right->value_type;
    auto const mismatch = [&] {
        add_type_mismatch_error(*left_type, *right_type, *location);
        return false;
    };
    if (left_type->type != TypeInfoType::descriptor || right_type->type != TypeInfoType::descriptor) {
        return mismatch();
    }
    if (!left_type->is_reference_type() || !right_type->is_reference_type()) {
        return mismatch();
    }
    if (left_type->is_null_type() || right_type->is_null_type()) {
        return true;
    }
    if (left_type->equals(*right_type)) {
        return true;
    }
    if (left_type->is_array_type() && same_name(right_type->descriptor.get(), object_descriptor_name)) {
        return true;
    }
    if (right_type->is_array_type() && same_name(left_type->descriptor.get(), object_descriptor_name)) {
        return true;
    }
    if (left_type->is_array_type() || right_type->is_array_type()) {
        return mismatch();
    }
    ClassDeclaration* right_declaration = nullptr;
    ClassDeclaration* left_declaration = nullptr;
    if (!check_get_class_declaration(*location, *left_type, &left_declaration)) {
        return mismatch();
    }
    if (!check_get_class_declaration(*location, *right_type, &right_declaration)) {
        return mismatch();
    }
    if (left_declaration->derives_from(right_declaration, nullptr)) {
        auto* const cast = create_reference_cast(location, left, *right_type, false);
        return check_cast_expression(cast, left_slot);
    }
    if (!right_declaration->derives_from(left_declaration, nullptr)) {
        return mismatch();
    }
    auto* const cast = create_reference_cast(location, right, *left_type, false);
    return check_cast_expression(cast, right_slot);
}

NameView* Compiler::conversion_result_name(NumericConversion conversion) const {
    if (conversion <= NumericConversion::long_to_int) {
        return int_type_name;
    }
    if (conversion <= NumericConversion::char_to_short) {
        return short_type_name;
    }
    if (conversion <= NumericConversion::char_to_byte) {
        return byte_type_name;
    }
    if (conversion <= NumericConversion::byte_to_char) {
        return char_type_name;
    }
    if (conversion <= NumericConversion::long_to_double) {
        return double_type_name;
    }
    if (conversion <= NumericConversion::long_to_float) {
        return float_type_name;
    }
    return long_type_name;
}

void Compiler::enter_declaration(Declaration* declaration) {
    current_field = declaration;
}

void Compiler::leave_declaration() {
    current_field = nullptr;
}

bool Compiler::promote_unary_operand(SourceLocation const* location, ExpressionView** operand) {
    auto* const value = *operand;
    if (value->value_type.has_descriptor_character('I') || value->value_type.has_descriptor_character('D') || value->value_type.has_descriptor_character('F') ||
        value->value_type.has_descriptor_character('J')) {
        return true;
    }
    auto conversion = NumericConversion::short_to_int;
    if (value->value_type.has_descriptor_character('S')) {
        conversion = NumericConversion::short_to_int;
    } else if (value->value_type.has_descriptor_character('B')) {
        conversion = NumericConversion::byte_to_int;
    } else if (value->value_type.has_descriptor_character('C')) {
        conversion = NumericConversion::char_to_int;
    } else {
        TypeInfo required;
        required.set_descriptor(int_type_name);
        add_type_mismatch_error(required, value->value_type, *location);
        return false;
    }
    auto* const cast = create_object<InternalTypeCastExpressionView>(*location, value, conversion);
    *operand = cast;
    return cast->check_rvalue(this);
}
}

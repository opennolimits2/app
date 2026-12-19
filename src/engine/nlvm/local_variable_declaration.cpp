#include "engine/nlvm/local_variable_declaration.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
namespace {
enum class LocalKind {
    integer,
    long_integer,
    single,
    wide,
    reference,
    unknown,
};

LocalKind local_kind(TypeInfo const& type) {
    if (type.type != TypeInfoType::descriptor) {
        return LocalKind::unknown;
    }
    auto const& name = type.descriptor->name;
    if (name.empty()) {
        return LocalKind::unknown;
    }
    if (name.size() == 1) {
        switch (name[0]) {
        case 'B':
        case 'C':
        case 'I':
        case 'S':
        case 'Z':
            return LocalKind::integer;
        case 'D':
            return LocalKind::wide;
        case 'F':
            return LocalKind::single;
        case 'J':
            return LocalKind::long_integer;
        case 'L':
            return LocalKind::reference;
        default:
            return LocalKind::unknown;
        }
    }
    if (name[0] == '[' || name[0] == 'L') {
        return LocalKind::reference;
    }
    return LocalKind::unknown;
}
}

bool LocalVariableDeclaration::check(Compiler* compiler) {
    auto& declaration = *this;
    declaration.check_passed = 0;
    auto* const type_node = static_cast<ExpressionView*>(type_expression);
    if (type_node->check_type(compiler)) {
        auto const& location = declaration.location;
        auto const* const declared_type = &type_node->value_type;
        if (compiler->resolve_declared_type(&location, declared_type, dimension_count, &declaration.type_info)) {
            if (declaration.type_info.is_void_descriptor()) {
                auto const text = declaration.type_info.to_string(true);
                compiler->add_error(CompilerMessageCode::type_not_allowed, text.c_str(), location);
            } else {
                declaration.check_passed = 1;
            }
        }
    }
    return declaration.check_passed != 0;
}

bool LocalVariableDeclaration::generate_push_value_code(Compiler* compiler, Assembler* assembler, std::int32_t, SourceLocation const* location) {
    auto const& declaration = *this;
    switch (local_kind(declaration.type_info)) {
    case LocalKind::integer:
        assembler->add_local_command(local_slot, IntermediateOpCode::load_int, nullptr, *location);
        return true;
    case LocalKind::long_integer:
        assembler->add_local_command(local_slot, IntermediateOpCode::load_long, nullptr, *location);
        return true;
    case LocalKind::single:
        assembler->add_local_command(local_slot, IntermediateOpCode::load_float, nullptr, *location);
        return true;
    case LocalKind::wide:
        assembler->add_local_command(local_slot, IntermediateOpCode::load_double, nullptr, *location);
        return true;
    case LocalKind::reference:
        assembler->add_local_command(local_slot, IntermediateOpCode::load_reference, nullptr, *location);
        return true;
    case LocalKind::unknown:
        break;
    }
    compiler->add_internal_error("Unknown type in LocalVariableDeclaration::generateLoadCode", *location);
    return false;
}

bool LocalVariableDeclaration::generate_pre_store_code(Compiler*, Assembler* assembler, std::int32_t, bool keep_value,
                                                       SourceLocation const* location) {
    if (!keep_value) {
        return true;
    }
    auto const opcode = type_info.is_wide_descriptor() ? IntermediateOpCode::duplicate_wide : IntermediateOpCode::duplicate;
    assembler->append_command(opcode, nullptr, *location);
    return true;
}

bool LocalVariableDeclaration::generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value,
                                                   SourceLocation const* location) {
    auto const& declaration = *this;
    auto const kind = local_kind(declaration.type_info);
    if (kind == LocalKind::unknown) {
        compiler->add_internal_error("Unknown type in LocalVariableDeclaration::generateStoreCode", declaration.location);
        return false;
    }
    auto const duplicate = kind == LocalKind::wide || kind == LocalKind::long_integer ? IntermediateOpCode::duplicate_wide
                                                                                     : IntermediateOpCode::duplicate;
    if (keep_value) {
        assembler->append_command(duplicate, nullptr, *location);
    }
    switch (kind) {
    case LocalKind::integer:
        assembler->add_local_command(local_slot, IntermediateOpCode::store_int, nullptr, *location);
        break;
    case LocalKind::long_integer:
        assembler->add_local_command(local_slot, IntermediateOpCode::store_long, nullptr, *location);
        break;
    case LocalKind::single:
        assembler->add_local_command(local_slot, IntermediateOpCode::store_float, nullptr, *location);
        break;
    case LocalKind::wide:
        assembler->add_local_command(local_slot, IntermediateOpCode::store_double, nullptr, *location);
        break;
    case LocalKind::reference:
        assembler->add_local_command(local_slot, IntermediateOpCode::store_reference, nullptr, *location);
        break;
    case LocalKind::unknown:
        break;
    }
    return true;
}

bool LocalVariableDeclaration::generate_code(Compiler* compiler, Assembler* assembler) {
    auto& declaration = *this;
    if (declaration.resolve_passed == 0) {
        return false;
    }
    if (initializer == nullptr) {
        return true;
    }
    auto const* const location = &declaration.location;
    auto const pre_stored = generate_pre_store_code(compiler, assembler, -1, false, location);
    auto const initialized = dimension_count > 0 ? initializer->generate_push_converted_value_code(compiler, assembler)
                                                 : initializer->generate_push_value_code(compiler, assembler);
    auto const stored = generate_store_code(compiler, assembler, false, location);
    return (stored & initialized & pre_stored) != 0;
}

bool LocalVariableDeclaration::resolve(Compiler* compiler) {
    auto& declaration = *this;
    declaration.resolve_passed = 0;
    if (declaration.check_passed == 0) {
        return false;
    }
    auto const* const location = &declaration.location;
    auto* const type = &declaration.type_info;
    if (!compiler->check_type_definition(*location, *type)) {
        return declaration.check_passed != 0;
    }
    if (!compiler->check_type_access(*location, *type, compiler->class_definition)) {
        return declaration.check_passed != 0;
    }
    declaration.resolve_passed = 1;
    if (initializer != nullptr) {
        if (dimension_count >= 1) {
            declaration.resolve_passed = initializer->resolve_with_type(compiler, type);
        } else if (initializer->check_rvalue(compiler)) {
            if (!compiler->convert_for_assignment(location, &initializer, type)) {
                declaration.resolve_passed = 0;
            }
        } else {
            declaration.resolve_passed = 0;
        }
    }
    if (compiler->check_and_define_local_variable(location, this)) {
        compiler->register_flow_object(static_cast<ASTObject*>(this));
    } else {
        declaration.resolve_passed = 0;
    }
    return declaration.check_passed != 0;
}

bool LocalVariableDeclaration::assigns_definitely(Compiler const*, Declaration const* declaration) const {
    return declaration == this && initializer != nullptr;
}

LocalVariableDeclaration::LocalVariableDeclaration(SourceLocation const& location, std::int32_t modifiers, ASTObject* type_expression_value,
                                                   std::int32_t dimensions, Symbol* variable_name, ASTObject* initial_value)
    : VariableDeclaration(location, modifiers, variable_name, static_cast<ExpressionView*>(initial_value), VariableFlag::local),
      type_expression(type_expression_value), dimension_count(dimensions) {
}

LocalVariableDeclaration::~LocalVariableDeclaration() = default;
}

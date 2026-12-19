#include "engine/nlvm/return_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
bool ReturnStmt::is_descriptor_character(TypeInfo const& type, char character) {
    if (type.type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = type.descriptor->name;
    return name.size() == 1 && name[0] == character;
}

ReturnStmt::ReturnStmt(SourceLocation const& location, ExpressionView* returned_expression) : Statement(location) {
    expression = returned_expression;
    completes_abruptly = true;
}

bool ReturnStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    auto const* const location = &this->location;
    if (!scope.within_limit(location)) {
        return false;
    }
    if (!compiler->is_in_method()) {
        compiler->add_error(CompilerMessageCode::return_outside_method, nullptr, *location);
        return false;
    }
    TypeInfo found;
    if (expression == nullptr) {
        resolve_passed = 1;
        found.set_descriptor(compiler->void_type_name);
    } else if (expression->check_rvalue(compiler)) {
        auto* const value_type = &expression->value_type;
        if (value_type->type != TypeInfoType::descriptor) {
            compiler->add_value_required_error(value_type, *location);
        } else {
            found.assign(*value_type);
            resolve_passed = 1;
        }
    }
    if (resolve_passed == 0) {
        return false;
    }
    auto const* const return_type = compiler->return_type();
    resolve_passed = 0;
    if (expression != nullptr) {
        if (is_descriptor_character(found, 'V')) {
            compiler->add_error(CompilerMessageCode::incompatible_types, "cannot return void", *location);
        } else if (is_descriptor_character(*return_type, 'V')) {
            compiler->add_error(CompilerMessageCode::incompatible_types, "cannot return a value from void method", *location);
        } else if (compiler->convert_for_assignment(location, &expression, return_type)) {
            resolve_passed = 1;
        } else {
            compiler->add_type_mismatch_error(*return_type, found, *location);
        }
    } else if (is_descriptor_character(*return_type, 'V')) {
        resolve_passed = 1;
    } else {
        compiler->add_error(CompilerMessageCode::incompatible_types, "missing return value", *location);
    }
    return resolve_passed != 0;
}

bool ReturnStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const location = this->location;
    if (expression == nullptr) {
        assembler->append_command(IntermediateOpCode::return_void, nullptr, location);
        return true;
    }
    auto const generated = expression->generate_push_value_code(compiler, assembler);
    auto const character = expression->value_type.single_descriptor_character();
    auto opcode = IntermediateOpCode::removed;
    if (character == 'B' || character == 'C' || character == 'I' || character == 'S' || character == 'Z') {
        opcode = IntermediateOpCode::return_int;
    } else if (character == 'F') {
        opcode = IntermediateOpCode::return_float;
    } else if (character == 'D') {
        opcode = IntermediateOpCode::return_double;
    } else if (character == 'J') {
        opcode = IntermediateOpCode::return_long;
    } else if (expression->value_type.is_reference_type()) {
        opcode = IntermediateOpCode::return_reference;
    } else {
        compiler->add_internal_error("ReturnStmt::generateCode: unknown type", location);
        return false;
    }
    assembler->append_command(opcode, nullptr, location);
    return generated;
}
}

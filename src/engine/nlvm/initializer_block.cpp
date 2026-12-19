#include "engine/nlvm/initializer_block.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"
#include "engine/nlvm/symbol.hpp"

namespace engine::nlvm {
InitializerBlock::~InitializerBlock() = default;

bool InitializerBlock::check(Compiler* compiler) {
    auto& declaration = *this;
    declaration.check_passed = 1;
    if (compiler->current_class->interface_flag) {
        compiler->add_error(CompilerMessageCode::initializer_in_interface, nullptr, declaration.location);
        declaration.check_passed = 0;
        return false;
    }
    return_type_info.set_descriptor(compiler->void_type_name);
    return declaration.check_passed != 0;
}

bool InitializerBlock::resolve(Compiler* compiler) {
    auto& declaration = *this;
    declaration.resolve_passed = 0;
    if (declaration.check_passed == 0) {
        return false;
    }
    declaration.resolve_passed = 1;
    if (body == nullptr) {
        return true;
    }
    compiler->enter_method_scope();
    compiler->declare_method_parameters(this);
    declaration.resolve_passed = static_cast<Statement*>(body)->resolve(compiler) ? (declaration.resolve_passed != 0 ? 1 : 0) : 0;
    compiler->leave_method_locals();
    compiler->leave_method_scope();
    return declaration.resolve_passed != 0;
}

InitializerBlock const* InitializerBlock::query_initializer_block() const {
    return this;
}
}

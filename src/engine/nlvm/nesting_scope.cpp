#include "engine/nlvm/nesting_scope.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
namespace {
constexpr std::int32_t NESTING_DEPTH_LIMIT = 0x1389;
}

NestingScope::NestingScope(Compiler* owner) : compiler(owner) {
    compiler->nesting_depth = compiler->nesting_depth + 1;
}

NestingScope::~NestingScope() {
    auto const remaining = compiler->nesting_depth - 1;
    if (remaining >= 0) {
        compiler->nesting_depth = remaining;
    }
}

bool NestingScope::within_limit(SourceLocation const* location) {
    auto* const owner = compiler;
    auto const depth = owner->nesting_depth;
    if (depth >= NESTING_DEPTH_LIMIT) {
        owner->add_error(CompilerMessageCode::nested_too_deeply, "", *location);
    }
    return depth < NESTING_DEPTH_LIMIT;
}
}

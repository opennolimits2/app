#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/constructor_call_count.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace engine::nlvm {



bool resolve_statements_body_calls(std::vector<Statement*> const& statements, Compiler* compiler, bool is_constructor, std::int32_t depth,
                                   ConstructorCallCount* call_count);

}

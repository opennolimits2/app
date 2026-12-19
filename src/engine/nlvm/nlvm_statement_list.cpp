#include "engine/nlvm/nlvm_statement_calls.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::nlvm {

bool resolve_statements_body_calls(std::vector<Statement*> const& statements, Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    *call_count = {};
    auto const count = statements.size();
    ASSERT(count < INT32_MAX);
    if (count == 0) {
        return true;
    }
    auto resolved = true;
    for (std::size_t index = 0; index != count; ++index) {
        ConstructorCallCount child_calls{};
        auto const child_resolved = statements[index]->resolve_body_calls(
            compiler, is_constructor, static_cast<std::int32_t>(static_cast<std::uint32_t>(depth) + static_cast<std::uint32_t>(index)), &child_calls);
        resolved = child_resolved && resolved;
        call_count->this_calls = static_cast<std::int32_t>(static_cast<std::uint32_t>(call_count->this_calls) +
                                                           static_cast<std::uint32_t>(child_calls.this_calls));
        call_count->super_calls = static_cast<std::int32_t>(static_cast<std::uint32_t>(call_count->super_calls) +
                                                            static_cast<std::uint32_t>(child_calls.super_calls));
    }
    return resolved;
}

}

#include "engine/nlvm/constructor_call_count.hpp"

#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
ConstructorCallCount ConstructorCallCount::add_calls(ConstructorCallCount const& second) const {
    return {.this_calls = static_cast<std::int32_t>(static_cast<std::uint32_t>(this_calls) + static_cast<std::uint32_t>(second.this_calls)),
            .super_calls =
                static_cast<std::int32_t>(static_cast<std::uint32_t>(super_calls) + static_cast<std::uint32_t>(second.super_calls))};
}
}

#include "engine/nlvm/store_use_visitor.hpp"

#include "engine/nlvm/nlvm_command_flow.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::nlvm {
namespace {
constexpr std::uint32_t STORE_OPCODE_COUNT = 6;

constexpr std::uint32_t narrow_store_bits = 0x15;

constexpr std::uint32_t wide_store_bits = 0xa;
}

FlowVerdict StoreUseVisitor::visit(std::size_t index, IntermediateCommand* command) {
    if (command->opcode == load_opcode) {
        if (command->operand.value != local) {
            return FlowVerdict::follow;
        }
        unused = false;
        return FlowVerdict::stop;
    }
    auto const store_slot = static_cast<std::uint32_t>(static_cast<std::int32_t>(command->opcode) - static_cast<std::int32_t>(IntermediateOpCode::store_int));
    if (store_slot >= STORE_OPCODE_COUNT) {
        return FlowVerdict::follow;
    }
    auto const bit = 1u << store_slot;
    auto const value = static_cast<std::uint32_t>(command->operand.value);
    auto const shifted_local_overwritten = [&] {
        if (wide == 0 || value < 1) {
            return FlowVerdict::follow;
        }
        if (value - 1 == static_cast<std::uint32_t>(local)) {
            return FlowVerdict::skip_successors;
        }
        return FlowVerdict::follow;
    };
    if ((bit & narrow_store_bits) != 0) {
        if (value == static_cast<std::uint32_t>(local)) {
            return FlowVerdict::skip_successors;
        }
        return shifted_local_overwritten();
    }
    if ((bit & wide_store_bits) != 0) {
        if (value == static_cast<std::uint32_t>(local)) {
            return FlowVerdict::skip_successors;
        }
        if (static_cast<std::uint32_t>(local) >= 1 && value == static_cast<std::uint32_t>(local) - 1) {
            return FlowVerdict::skip_successors;
        }
        return shifted_local_overwritten();
    }
    if (static_cast<std::int32_t>(command->operand.increment.local) != local) {
        return FlowVerdict::follow;
    }
    increments->push_back(index);
    return FlowVerdict::follow;
}
}

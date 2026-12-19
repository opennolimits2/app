#pragma once

#include "engine/nlvm/flow_visitor.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_command_flow.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::nlvm {
struct StoreUseVisitor : FlowVisitor {
    FlowVerdict visit(std::size_t index, IntermediateCommand* command) override;

    bool unused = false;
    std::vector<std::size_t>* increments = nullptr;
    std::int32_t local = 0;
    IntermediateOpCode load_opcode = IntermediateOpCode::removed;
    IntermediateOpCode store_opcode = IntermediateOpCode::removed;
    std::uint8_t wide = 0;
};
}

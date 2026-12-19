#pragma once

#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_command_flow.hpp"

#include <cstddef>

namespace engine::nlvm {
struct FlowVisitor {
    FlowVisitor() = default;
    FlowVisitor(FlowVisitor const&) = delete;
    FlowVisitor& operator=(FlowVisitor const&) = delete;
    virtual ~FlowVisitor() = default;
    virtual FlowVerdict visit(std::size_t index, IntermediateCommand* command) = 0;
};
}

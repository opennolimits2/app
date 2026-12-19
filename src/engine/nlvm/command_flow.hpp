#pragma once

#include "engine/nlvm/flow_visitor.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::nlvm {
struct CommandFlow {
    std::vector<IntermediateCommand>* commands;
    std::vector<bool> visited;
    std::vector<std::size_t> pending;

    explicit CommandFlow(std::vector<IntermediateCommand>* commands_to_walk);
    CommandFlow(CommandFlow const&) = delete;
    CommandFlow& operator=(CommandFlow const&) = delete;
    void push(std::int64_t index);
    void walk(std::size_t start, FlowVisitor* visitor);
    void push_label(std::int32_t label);
};
}

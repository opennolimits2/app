#include "engine/nlvm/command_flow.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/flow_visitor.hpp"
#include "engine/nlvm/nlvm_command_flow.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::nlvm {
namespace {
std::int64_t label_position(std::vector<IntermediateCommand> const& commands, std::int32_t label) {
    for (std::size_t position = 0; position != commands.size(); ++position) {
        auto const& command = commands[position];
        if (command.opcode == IntermediateOpCode::label && command.label == label) {
            return static_cast<std::int64_t>(position);
        }
    }
    ASSERT(false);
}
}

void CommandFlow::push_label(std::int32_t label) {
    if (label == 0) {
        push(-1);
        return;
    }
    push(label_position(*commands, label));
}

CommandFlow::CommandFlow(std::vector<IntermediateCommand>* commands_to_walk) : commands(commands_to_walk) {
    visited.resize(commands_to_walk->size(), false);
    pending.reserve(10);
}

void CommandFlow::push(std::int64_t index) {
    if (index == -1) {
        return;
    }
    auto const position = static_cast<std::size_t>(index);
    ASSERT(position < commands->size());
    if (visited[position]) {
        return;
    }
    if (std::find(pending.begin(), pending.end(), position) != pending.end()) {
        return;
    }
    pending.push_back(position);
}

void CommandFlow::walk(std::size_t start, FlowVisitor* visitor) {
    pending.push_back(start);
    do {
        auto const index = pending.back();
        pending.pop_back();
        if (visited[index]) {
            continue;
        }
        auto* const command = commands->data() + index;
        auto const verdict = visitor->visit(index, command);
        visited[index] = true;
        if (verdict == FlowVerdict::skip_successors) {
            continue;
        }
        if (verdict == FlowVerdict::stop) {
            return;
        }
        auto const opcode = command->opcode;
        if (opcode >= IntermediateOpCode::return_int && opcode <= IntermediateOpCode::return_void) {
            continue;
        }
        if ((opcode >= IntermediateOpCode::if_zero && opcode <= IntermediateOpCode::if_reference_not_equal) ||
            opcode == IntermediateOpCode::if_null || opcode == IntermediateOpCode::if_non_null) {
            push_label(command->label);
            push(static_cast<std::int64_t>(index + 1));
            continue;
        }
        if (opcode == IntermediateOpCode::jump) {
            push_label(command->label);
            continue;
        }
        if (opcode == IntermediateOpCode::lookup_switch) {
            push_label(command->label);
            auto const count = static_cast<std::uint32_t>(command->operand.value);
            for (std::uint64_t entry_index = 0; entry_index < count; ++entry_index) {
                auto const& entry = commands->data()[index + entry_index + 1];
                ASSERT(entry.opcode == IntermediateOpCode::lookup_switch_entry);
                push_label(entry.label);
            }
            continue;
        }
        if (opcode == IntermediateOpCode::table_switch) {
            push_label(command->label);
            auto const low = command->operand.range.low;
            auto const high = command->operand.range.high;
            if (static_cast<std::int64_t>(high) - static_cast<std::int64_t>(low) < 0) {
                continue;
            }
            auto const count = static_cast<std::uint32_t>(high - low) + 1u;
            std::uint64_t entry_index = 0;
            do {
                auto const& entry = commands->data()[index + entry_index + 1];
                ASSERT(entry.opcode == IntermediateOpCode::table_switch_entry);
                push_label(entry.label);
                ++entry_index;
            } while (entry_index != count);
            continue;
        }
        push(static_cast<std::int64_t>(index + 1));
    } while (!pending.empty());
}
}

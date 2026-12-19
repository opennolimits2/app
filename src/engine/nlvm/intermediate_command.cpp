#include "engine/nlvm/nlvm_assembler.hpp"

#include <cstdint>

namespace engine::nlvm {
bool IntermediateCommand::refers_to_label(std::int32_t target_label) const {
    return opcode != IntermediateOpCode::label && label != 0 && label == target_label;
}
}

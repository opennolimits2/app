#pragma once

#include "engine/nlvm/nlvm_assembler.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::nlvm {
enum class FlowVerdict {
    follow,
    stop,
    skip_successors,
};
}

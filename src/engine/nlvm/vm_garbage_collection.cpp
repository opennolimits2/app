#include "engine/nlvm/virtual_machine.hpp"

#include <atomic>
#include <cstdint>

namespace engine::nlvm {

std::atomic<std::uint64_t>& garbage_collection_microseconds() {
    static std::atomic<std::uint64_t> microseconds = 0;
    return microseconds;
}
}

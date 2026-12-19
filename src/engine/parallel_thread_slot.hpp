#pragma once

#include <cstdint>

namespace engine {

struct ParallelThreadSlot {
    std::int32_t index = 0;
    std::int32_t count = 0;

    template <typename Work>
    void run(Work const& work) const;
};

}

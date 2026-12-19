#include "engine/post_effect_passes.hpp"

#include <cstdint>

namespace engine {

void binomial_row(std::int32_t count, std::int32_t* row, std::int32_t* scratch) {
    if (count < 1) {
        return;
    }
    if (count == 1) {
        row[0] = 1;
        return;
    }
    if (count == 2) {
        row[0] = 1;
        row[1] = 1;
        return;
    }
    binomial_row(count - 1, scratch, row);
    row[0] = 1;
    for (std::int32_t index = 1; index < count - 1; ++index) {
        row[index] = scratch[index] + scratch[index - 1];
    }
    row[count - 1] = 1;
}

}

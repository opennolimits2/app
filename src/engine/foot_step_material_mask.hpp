#pragma once

#include <cstdint>

namespace engine {

struct FootStepMaterialMask {
    std::int32_t value = 0;

    FootStepMaterialMask() = default;
    FootStepMaterialMask(FootStepMaterialMask const& other) : value(other.value) {}
};

}
